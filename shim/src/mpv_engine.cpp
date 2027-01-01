#include "mpv_engine.hpp"

#include <vlc_common.h>
#include <vlc_input.h>
#include <vlc_input_item.h>
#include <vlc_playlist.h>
#include <vlc_aout.h>
#include <vlc_vout.h>
#include <vlc_vout_window.h>
#include <vlc_url.h>
#include <vlc_meta.h>

#include "qt.hpp"
#include "input_manager.hpp"
#include "main_interface.hpp"
#include "recents.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QUrl>
#include <QStringList>
#include <QMetaObject>
#include <QHash>
#include <QMutexLocker>
#include <QGuiApplication>
#include <QScreen>
#include <QDateTime>
#include <QStandardPaths>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>

#ifdef _WIN32
# include <dxgi.h>
# include <windows.h>
#endif

/* ==================== DXGI GPU detection (auto NVIDIA RTX VSR) ==================== */
namespace vlc_mpv {

GpuInfo detect_gpu_info()
{
    GpuInfo info;
#ifdef _WIN32
    IDXGIFactory1 *factory = nullptr;
    if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void **)&factory)) && factory) {
        IDXGIAdapter1 *adapter = nullptr;
        quint64 bestVram = 0;
        for (UINT i = 0; factory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i) {
            DXGI_ADAPTER_DESC1 desc{};
            if (SUCCEEDED(adapter->GetDesc1(&desc))) {
                if ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0) {
                    QString name = QString::fromWCharArray(desc.Description);
                    quint64 vramMB = (quint64)(desc.DedicatedVideoMemory / (1024 * 1024));
                    bool isNv = (desc.VendorId == 0x10DE);
                    /* Prefer discrete NVIDIA GPU if multiple adapters exist (e.g. laptop Optimus) */
                    if (info.name.isEmpty() || (isNv && !info.isNvidia) || (!info.isNvidia && vramMB > bestVram)) {
                        info.name = name;
                        info.vendorId = desc.VendorId;
                        info.deviceId = desc.DeviceId;
                        info.dedicatedVramMB = vramMB;
                        info.isNvidia = isNv;
                        info.isIntel = (desc.VendorId == 0x8086);
                        info.isAmd = (desc.VendorId == 0x1002);
                        QString upper = name.toUpper();
                        info.isNvidiaRtx = isNv && (upper.contains("RTX") || upper.contains("QUADRO RTX") || upper.contains("L40") || upper.contains("ADA"));
                        bestVram = vramMB;
                    }
                }
            }
            adapter->Release();
        }
        factory->Release();
    }
#endif
    return info;
}

} // namespace vlc_mpv

/* ==================== vlc_meta_t ==================== */
struct vlc_meta_t {
    QHash<int, QByteArray> values;
    QHash<QByteArray, QByteArray> extra;
    int status = 0;
};

struct EventSub {
    vlc_event_type_t type;
    vlc_event_callback_t cb;
    void *data;
};

struct EventMgrPriv {
    QMutex mutex;
    QVector<EventSub> subs;
};

extern "C" {

vlc_meta_t *vlc_meta_New(void) { return new vlc_meta_t(); }
void vlc_meta_Delete(vlc_meta_t *m) { delete m; }
void vlc_meta_Set(vlc_meta_t *m, vlc_meta_type_t t, const char *val)
{
    if (!m) return;
    if (val) m->values[t] = QByteArray(val);
    else m->values.remove(t);
}
const char *vlc_meta_Get(const vlc_meta_t *m, vlc_meta_type_t t)
{
    if (!m) return nullptr;
    auto it = m->values.find(t);
    return (it != m->values.end() && !it->isEmpty()) ? it->constData() : nullptr;
}
void vlc_meta_AddExtra(vlc_meta_t *m, const char *k, const char *v)
{
    if (!m || !k) return;
    if (v) m->extra[k] = QByteArray(v);
    else m->extra.remove(k);
}
const char *vlc_meta_GetExtra(const vlc_meta_t *m, const char *k)
{
    if (!m || !k) return nullptr;
    auto it = m->extra.find(k);
    return it != m->extra.end() ? it->constData() : nullptr;
}
char **vlc_meta_CopyExtraNames(const vlc_meta_t *m)
{
    if (!m) return (char **)calloc(1, sizeof(char *));
    char **arr = (char **)calloc(m->extra.size() + 1, sizeof(char *));
    int i = 0;
    for (auto it = m->extra.begin(); it != m->extra.end(); ++it)
        arr[i++] = strdup(it.key().constData());
    return arr;
}
const char *vlc_meta_TypeToLocalizedString(vlc_meta_type_t t)
{
    switch (t) {
        case vlc_meta_Title: return "Title";
        case vlc_meta_Artist: return "Artist";
        case vlc_meta_Genre: return "Genre";
        case vlc_meta_Copyright: return "Copyright";
        case vlc_meta_Album: return "Album";
        case vlc_meta_TrackNumber: return "Track number";
        case vlc_meta_Description: return "Description";
        case vlc_meta_Rating: return "Rating";
        case vlc_meta_Date: return "Date";
        case vlc_meta_Setting: return "Setting";
        case vlc_meta_URL: return "URL";
        case vlc_meta_Language: return "Language";
        case vlc_meta_NowPlaying: return "Now Playing";
        case vlc_meta_Publisher: return "Publisher";
        case vlc_meta_EncodedBy: return "Encoded by";
        case vlc_meta_ArtworkURL: return "Artwork URL";
        case vlc_meta_TrackID: return "Track ID";
        default: return "Meta";
    }
}
int vlc_meta_GetStatus(vlc_meta_t *m) { return m ? m->status : 0; }
void vlc_meta_SetStatus(vlc_meta_t *m, int s) { if (m) m->status = s; }
void vlc_meta_Merge(vlc_meta_t *dst, const vlc_meta_t *src)
{
    if (!dst || !src) return;
    for (auto it = src->values.begin(); it != src->values.end(); ++it)
        dst->values[it.key()] = it.value();
    for (auto it = src->extra.begin(); it != src->extra.end(); ++it)
        dst->extra[it.key()] = it.value();
}

/* ==================== vlc_event_manager_t ==================== */
void vlc_event_manager_init(vlc_event_manager_t *p_em, void *p_obj)
{
    p_em->p_obj = p_obj;
    p_em->p_priv = new EventMgrPriv();
}
void vlc_event_manager_fini(vlc_event_manager_t *p_em)
{
    delete static_cast<EventMgrPriv *>(p_em->p_priv);
    p_em->p_priv = nullptr;
}
int vlc_event_attach(vlc_event_manager_t *p_em, vlc_event_type_t type, vlc_event_callback_t cb, void *data)
{
    if (!p_em || !p_em->p_priv || !cb) return VLC_EGENERIC;
    auto *priv = static_cast<EventMgrPriv *>(p_em->p_priv);
    QMutexLocker lk(&priv->mutex);
    priv->subs.append({type, cb, data});
    return VLC_SUCCESS;
}
void vlc_event_detach(vlc_event_manager_t *p_em, vlc_event_type_t type, vlc_event_callback_t cb, void *data)
{
    if (!p_em || !p_em->p_priv) return;
    auto *priv = static_cast<EventMgrPriv *>(p_em->p_priv);
    QMutexLocker lk(&priv->mutex);
    for (int i = priv->subs.size() - 1; i >= 0; i--) {
        if (priv->subs[i].type == type && priv->subs[i].cb == cb && priv->subs[i].data == data)
            priv->subs.removeAt(i);
    }
}
void vlc_event_send(vlc_event_manager_t *p_em, vlc_event_t *p_event)
{
    if (!p_em || !p_em->p_priv || !p_event) return;
    auto *priv = static_cast<EventMgrPriv *>(p_em->p_priv);
    QVector<EventSub> copy;
    {
        QMutexLocker lk(&priv->mutex);
        copy = priv->subs;
    }
    p_event->p_obj = p_em->p_obj;
    for (const auto &s : copy) {
        if (s.type == p_event->type && s.cb)
            s.cb(p_event, s.data);
    }
}

/* ==================== input_item_t ==================== */
input_item_t *input_item_NewExt(const char *uri, const char *name, mtime_t duration, int type, enum input_item_net_type net)
{
    auto *it = (input_item_t *)calloc(1, sizeof(input_item_t));
    if (!it) return nullptr;
    it->psz_uri = uri ? strdup(uri) : strdup("");
    if (name && name[0]) {
        it->psz_name = strdup(name);
    } else if (uri && uri[0]) {
        QUrl u(QString::fromUtf8(uri));
        QString fn = u.isLocalFile() ? QFileInfo(u.toLocalFile()).fileName() : QFileInfo(QString::fromUtf8(uri)).fileName();
        it->psz_name = strdup((fn.isEmpty() ? QString::fromUtf8(uri) : fn).toUtf8().constData());
    } else {
        it->psz_name = strdup("");
    }
    it->i_duration = duration;

    /* Automatically classify file vs network so VLC's Continue Watching & RecentsMRL work! */
    if (type == ITEM_TYPE_UNKNOWN && uri && uri[0]) {
        QString s = QString::fromUtf8(uri);
        if (s.startsWith("http://") || s.startsWith("https://") || s.startsWith("rtsp://") || s.startsWith("rtmp://")) {
            it->i_type = ITEM_TYPE_STREAM;
            it->b_net = true;
        } else {
            it->i_type = ITEM_TYPE_FILE;
            it->b_net = false;
        }
    } else {
        it->i_type = (uint8_t)type;
        it->b_net = (net == ITEM_NET);
    }

    it->p_meta = vlc_meta_New();
    it->p_stats = (input_stats_t *)calloc(1, sizeof(input_stats_t));
    vlc_mutex_init(&it->p_stats->lock);
    vlc_mutex_init(&it->lock);
    vlc_event_manager_init(&it->event_manager, it);
    it->i_refcount = 1;
    return it;
}

input_item_t *input_item_Hold(input_item_t *it)
{
    if (!it) return nullptr;
    vlc_mutex_lock(&it->lock);
    it->i_refcount++;
    vlc_mutex_unlock(&it->lock);
    return it;
}

void input_item_Release(input_item_t *it)
{
    if (!it) return;
    vlc_mutex_lock(&it->lock);
    int r = --it->i_refcount;
    vlc_mutex_unlock(&it->lock);
    if (r > 0) return;
    vlc_event_manager_fini(&it->event_manager);
    free(it->psz_name);
    free(it->psz_uri);
    for (int i = 0; i < it->i_options; i++) free(it->ppsz_options[i]);
    free(it->ppsz_options);
    free(it->optflagv);
    for (int i = 0; i < it->i_categories; i++) {
        auto *cat = it->pp_categories[i];
        if (!cat) continue;
        free(cat->psz_name);
        for (int j = 0; j < cat->i_infos; j++) {
            free(cat->pp_infos[j]->psz_name);
            free(cat->pp_infos[j]->psz_value);
            free(cat->pp_infos[j]);
        }
        free(cat->pp_infos);
        free(cat);
    }
    free(it->pp_categories);
    for (int i = 0; i < it->i_es; i++) {
        if (!it->es[i]) continue;
        free(it->es[i]->psz_language);
        free(it->es[i]->psz_description);
        free(it->es[i]);
    }
    free(it->es);
    if (it->p_stats) {
        vlc_mutex_destroy(&it->p_stats->lock);
        free(it->p_stats);
    }
    vlc_meta_Delete(it->p_meta);
    vlc_mutex_destroy(&it->lock);
    free(it);
}

input_item_t *input_item_Copy(input_item_t *src)
{
    if (!src) return nullptr;
    input_item_t *dst = input_item_NewExt(src->psz_uri, src->psz_name, src->i_duration, src->i_type, src->b_net ? ITEM_NET : ITEM_LOCAL);
    vlc_meta_Merge(dst->p_meta, src->p_meta);
    return dst;
}

void input_item_CopyOptions(input_item_t *child, input_item_t *parent)
{
    if (!child || !parent) return;
    for (int i = 0; i < parent->i_options; i++)
        input_item_AddOption(child, parent->ppsz_options[i], parent->optflagv ? parent->optflagv[i] : 0);
}

int input_item_AddOption(input_item_t *it, const char *opt, unsigned flags)
{
    if (!it || !opt) return VLC_EGENERIC;
    vlc_mutex_lock(&it->lock);
    int n = it->i_options;
    it->ppsz_options = (char **)realloc(it->ppsz_options, (n + 1) * sizeof(char *));
    it->optflagv = (uint8_t *)realloc(it->optflagv, (n + 1) * sizeof(uint8_t));
    it->ppsz_options[n] = strdup(opt);
    it->optflagv[n] = (uint8_t)flags;
    it->i_options++;
    it->optflagc = it->i_options;
    vlc_mutex_unlock(&it->lock);
    return VLC_SUCCESS;
}

int input_item_AddOptions(input_item_t *it, int n, const char *const *opts, unsigned flags)
{
    for (int i = 0; i < n; i++) input_item_AddOption(it, opts[i], flags);
    return VLC_SUCCESS;
}

int input_item_AddInfo(input_item_t *it, const char *catName, const char *name, const char *fmt, ...)
{
    if (!it || !catName || !name) return VLC_EGENERIC;
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt ? fmt : "", args);
    va_end(args);

    vlc_mutex_lock(&it->lock);
    info_category_t *cat = nullptr;
    for (int i = 0; i < it->i_categories; i++) {
        if (strcmp(it->pp_categories[i]->psz_name, catName) == 0) {
            cat = it->pp_categories[i];
            break;
        }
    }
    if (!cat) {
        cat = (info_category_t *)calloc(1, sizeof(info_category_t));
        cat->psz_name = strdup(catName);
        TAB_APPEND(it->i_categories, it->pp_categories, cat);
    }
    info_t *info = nullptr;
    for (int i = 0; i < cat->i_infos; i++) {
        if (strcmp(cat->pp_infos[i]->psz_name, name) == 0) {
            info = cat->pp_infos[i];
            break;
        }
    }
    if (!info) {
        info = (info_t *)calloc(1, sizeof(info_t));
        info->psz_name = strdup(name);
        TAB_APPEND(cat->i_infos, cat->pp_infos, info);
    }
    free(info->psz_value);
    info->psz_value = strdup(buf);
    vlc_mutex_unlock(&it->lock);
    return VLC_SUCCESS;
}

char *input_item_GetInfo(input_item_t *it, const char *catName, const char *name)
{
    if (!it || !catName || !name) return strdup("");
    vlc_mutex_lock(&it->lock);
    for (int i = 0; i < it->i_categories; i++) {
        auto *cat = it->pp_categories[i];
        if (strcmp(cat->psz_name, catName) == 0) {
            for (int j = 0; j < cat->i_infos; j++) {
                if (strcmp(cat->pp_infos[j]->psz_name, name) == 0) {
                    char *res = strdup(cat->pp_infos[j]->psz_value ? cat->pp_infos[j]->psz_value : "");
                    vlc_mutex_unlock(&it->lock);
                    return res;
                }
            }
        }
    }
    vlc_mutex_unlock(&it->lock);
    return strdup("");
}

bool input_item_IsPreparsed(input_item_t *it) { return it && it->i_preparsed_status == ITEM_PREPARSED_STATUS_DONE; }
bool input_item_IsArtFetched(input_item_t *) { return false; }
bool input_item_HasErrorWhenReading(input_item_t *it) { return it && it->b_error_when_reading; }
mtime_t input_item_GetDuration(input_item_t *it) { return it ? it->i_duration : 0; }
void input_item_SetDuration(input_item_t *it, mtime_t d) { if (it) it->i_duration = d; }
char *input_item_GetName(input_item_t *it) { return (it && it->psz_name) ? strdup(it->psz_name) : strdup(""); }
void input_item_SetName(input_item_t *it, const char *n)
{
    if (!it) return;
    vlc_mutex_lock(&it->lock);
    free(it->psz_name);
    it->psz_name = n ? strdup(n) : strdup("");
    vlc_mutex_unlock(&it->lock);
}
char *input_item_GetURI(input_item_t *it) { return (it && it->psz_uri) ? strdup(it->psz_uri) : strdup(""); }
void input_item_SetURI(input_item_t *it, const char *u)
{
    if (!it) return;
    vlc_mutex_lock(&it->lock);
    free(it->psz_uri);
    it->psz_uri = u ? strdup(u) : strdup("");
    vlc_mutex_unlock(&it->lock);
}
char *input_item_GetMeta(input_item_t *it, vlc_meta_type_t t)
{
    if (!it || !it->p_meta) return nullptr;
    vlc_mutex_lock(&it->lock);
    const char *v = vlc_meta_Get(it->p_meta, t);
    char *r = v ? strdup(v) : nullptr;
    vlc_mutex_unlock(&it->lock);
    return r;
}
void input_item_SetMeta(input_item_t *it, vlc_meta_type_t t, const char *v)
{
    if (!it || !it->p_meta) return;
    vlc_mutex_lock(&it->lock);
    vlc_meta_Set(it->p_meta, t, v);
    vlc_mutex_unlock(&it->lock);
}
char *input_item_GetTitleFbName(input_item_t *it)
{
    char *t = input_item_GetMeta(it, vlc_meta_Title);
    if (t && t[0]) return t;
    free(t);
    return input_item_GetName(it);
}
char *input_item_GetNowPlayingFb(input_item_t *it) { return input_item_GetMeta(it, vlc_meta_NowPlaying); }
int input_item_WriteMeta(vlc_object_t *, input_item_t *) { return VLC_SUCCESS; }
int input_item_AddSlave(input_item_t *, void *, int) { return VLC_SUCCESS; }
int libvlc_MetaRequest(libvlc_int_t *, input_item_t *, input_item_meta_request_option_t, int, void *) { return VLC_SUCCESS; }
int libvlc_ArtRequest(libvlc_int_t *, input_item_t *, input_item_meta_request_option_t) { return VLC_SUCCESS; }
void input_stats_Compute(input_stats_t *src, input_stats_t *dst)
{
    if (!src || !dst) return;
    vlc_mutex_lock(&src->lock);
    vlc_mutex_t saved = dst->lock;
    *dst = *src;
    dst->lock = saved;
    vlc_mutex_unlock(&src->lock);
}

} // extern "C"

static QString uriToMpvTarget(const char *uri)
{
    if (!uri) return QString();
    QString s = QString::fromUtf8(uri);
    if (s.startsWith("file:///") || s.startsWith("file://")) {
        QUrl u(s);
        if (u.isLocalFile())
            return QDir::toNativeSeparators(u.toLocalFile());
    }
    return s;
}

static QString cfgStr(const char *key, const char *def = "")
{
    char *s = config_GetPsz(nullptr, key);
    QString res = s ? QString::fromUtf8(s) : QString::fromUtf8(def);
    free(s);
    return res;
}

static const char *kAspectRatios[] = { "", "16:9", "4:3", "1:1", "16:10", "2.21:1", "2.35:1", "2.39:1", "5:4", "21:9" };
static const char *kCrops[]        = { "", "16:9", "4:3", "1:1", "16:10", "2.21:1", "2.35:1", "2.39:1", "5:4" };

/* ==================== MpvEngine ==================== */
MpvEngine::MpvEngine(intf_thread_t *intf, playlist_t *pl)
    : m_intf(intf), m_playlist(pl)
{
    m_gpu = vlc_mpv::detect_gpu_info();
    m_vout = (vout_thread_t *)vlc_object_create(VLC_OBJECT(pl), sizeof(vout_thread_t));
    m_vout->psz_object_type = "vout";
    m_aout = (audio_output_t *)vlc_object_create(VLC_OBJECT(pl), sizeof(audio_output_t));
    m_aout->psz_object_type = "aout";
    m_voutWindow = (vout_window_t *)vlc_object_create(VLC_OBJECT(m_vout), sizeof(vout_window_t));
    m_voutWindow->psz_object_type = "vout_window";
    m_voutWindow->type = VOUT_WINDOW_TYPE_HWND;
    vlc_mpv::var_set_internal_int(VLC_OBJECT(m_vout), "mouse-hide-timeout", 2500);
    populateChoices();
}

MpvEngine::~MpvEngine()
{
    shutdown();
    if (m_currentItem) { input_item_Release(m_currentItem); m_currentItem = nullptr; }
    if (m_input) { vlc_object_release(m_input); m_input = nullptr; }
    if (m_voutWindow) { vlc_object_release(m_voutWindow); m_voutWindow = nullptr; }
    if (m_aout) { vlc_object_release(m_aout); m_aout = nullptr; }
    if (m_vout) { vlc_object_release(m_vout); m_vout = nullptr; }
}

void MpvEngine::populateChoices()
{
    vlc_object_t *v = VLC_OBJECT(m_vout);
    vlc_mpv::var_clear_choices_internal(v, "aspect-ratio");
    for (const char *a : kAspectRatios)
        vlc_mpv::var_add_choice_str_internal(v, "aspect-ratio", a, a[0] ? a : "Default");

    vlc_mpv::var_clear_choices_internal(v, "crop");
    for (const char *c : kCrops)
        vlc_mpv::var_add_choice_str_internal(v, "crop", c, c[0] ? c : "Default");

    vlc_mpv::var_clear_choices_internal(v, "deinterlace");
    vlc_mpv::var_add_choice_int_internal(v, "deinterlace", 0, "Off");
    vlc_mpv::var_add_choice_int_internal(v, "deinterlace", -1, "Automatic");
    vlc_mpv::var_add_choice_int_internal(v, "deinterlace", 1, "On");

    vlc_mpv::var_clear_choices_internal(v, "deinterlace-mode");
    const char *dmodes[][2] = {
        {"auto", "Automatic"}, {"blend", "Blend"}, {"bob", "Bob"},
        {"yadif", "Yadif"}, {"yadif2x", "Yadif (2x)"}
    };
    for (auto &d : dmodes) vlc_mpv::var_add_choice_str_internal(v, "deinterlace-mode", d[0], d[1]);
}

QString MpvEngine::userMpvConfPath() const
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (dir.isEmpty()) dir = QDir::homePath() + "/.config/vlc-mpv";
    QDir().mkpath(dir);
    return QDir::toNativeSeparators(dir + "/mpv.conf");
}

void MpvEngine::loadUserMpvConf()
{
    if (!m_mpv) return;
    QString path = userMpvConfPath();
    if (!QFileInfo::exists(path)) return;
    int rc = mpv_load_config_file(m_mpv, path.toUtf8().constData());
    if (rc == 0)
        msg_Info(m_intf, "Loaded user mpv.conf: %s", path.toUtf8().constData());
}

bool MpvEngine::init()
{
    m_mpv = mpv_create();
    if (!m_mpv) {
        msg_Err(m_intf, "mpv_create() failed");
        return false;
    }

    mpv_set_option_string(m_mpv, "terminal", "no");
    mpv_set_option_string(m_mpv, "msg-level", "all=info");
    mpv_set_option_string(m_mpv, "idle", "yes");
    mpv_set_option_string(m_mpv, "force-window", "no");
    mpv_set_option_string(m_mpv, "osc", "no");
    mpv_set_option_string(m_mpv, "input-default-bindings", "no");
    mpv_set_option_string(m_mpv, "input-vo-keyboard", "no");
    mpv_set_option_string(m_mpv, "ytdl", "yes");
    mpv_set_option_string(m_mpv, "load-scripts", "yes");

    /* Optimal renderer defaults for NVIDIA RTX VSR / D3D11VA hardware acceleration */
    QString vo = cfgStr("mpv-vo", m_gpu.isNvidiaRtx ? "gpu-next" : "gpu");
    QString api = cfgStr("mpv-gpu-api", "d3d11");
    QString hwdec = cfgStr("mpv-hwdec", m_gpu.isNvidiaRtx ? "d3d11va" : "auto-safe");
    mpv_set_option_string(m_mpv, "vo", vo.toUtf8().constData());
    mpv_set_option_string(m_mpv, "gpu-api", api.toUtf8().constData());
    mpv_set_option_string(m_mpv, "hwdec", hwdec.toUtf8().constData());
    mpv_set_option_string(m_mpv, "hwdec-codecs", "all");

    /* Load optional user mpv.conf before initialize */
    loadUserMpvConf();

    if (mpv_initialize(m_mpv) < 0) {
        msg_Warn(m_intf, "mpv_initialize() failed with vo=%s, retrying with vo=gpu", vo.toUtf8().constData());
        mpv_set_option_string(m_mpv, "vo", "gpu");
        mpv_set_option_string(m_mpv, "gpu-api", "auto");
        mpv_set_option_string(m_mpv, "hwdec", "auto-safe");
        if (mpv_initialize(m_mpv) < 0) {
            msg_Err(m_intf, "mpv_initialize() failed");
            mpv_destroy(m_mpv);
            m_mpv = nullptr;
            return false;
        }
    }

    /* Observe properties for real-time VLC UI sync */
    mpv_observe_property(m_mpv, 1, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 2, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 3, "pause", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 4, "eof-reached", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 5, "speed", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 6, "volume", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 7, "mute", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 8, "media-title", MPV_FORMAT_STRING);
    mpv_observe_property(m_mpv, 9, "track-list", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv, 10, "chapter-list", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv, 11, "chapter", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, 12, "metadata", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv, 13, "core-idle", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 14, "video-params/w", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, 15, "video-params/h", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, 16, "audio-device-list", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv, 17, "aid", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, 18, "vid", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, 19, "sid", MPV_FORMAT_INT64);

    mpv_request_log_messages(m_mpv, "info");

    /* Apply persisted settings (scalers, HDR, audio, subs, cache, NVIDIA VSR, saved volume) */
    applyAllSettings();

    if (config_GetInt(nullptr, "volume-save")) {
        float savedVol = config_GetFloat(nullptr, "vlc-mpv-saved-volume");
        if (savedVol >= 0.0f && savedVol <= 3.0f) setVolume(savedVol);
    }

    m_running = true;
    m_eventThread = QThread::create([this]() { eventLoop(); });
    m_eventThread->start();

    refreshAudioDevices();
    msg_Info(m_intf, "libmpv %lu ready | GPU: %s (NVIDIA RTX: %s)",
             mpv_client_api_version(),
             m_gpu.name.toUtf8().constData(),
             m_gpu.isNvidiaRtx ? "YES - Auto VSR enabled" : "NO");
    return true;
}

void MpvEngine::applyAllSettings()
{
    if (!m_mpv) return;

    /* Rendering & GPU quality */
    QString profile = cfgStr("mpv-profile", "high-quality");
    if (!profile.isEmpty() && profile != "default") {
        const char *cmd[] = { "apply-profile", profile.toUtf8().constData(), nullptr };
        mpv_command_async(m_mpv, 0, cmd);
    }

    mpv_set_property_string(m_mpv, "scale", cfgStr("mpv-scale", "spline36").toUtf8().constData());
    mpv_set_property_string(m_mpv, "cscale", cfgStr("mpv-cscale", "spline36").toUtf8().constData());
    mpv_set_property_string(m_mpv, "dscale", cfgStr("mpv-dscale", "mitchell").toUtf8().constData());
    mpv_set_property_string(m_mpv, "tscale", cfgStr("mpv-tscale", "oversample").toUtf8().constData());
    mpv_set_property_string(m_mpv, "tone-mapping", cfgStr("mpv-tone-mapping", "auto").toUtf8().constData());
    mpv_set_property_string(m_mpv, "video-sync", cfgStr("mpv-video-sync", "audio").toUtf8().constData());
    mpv_set_property_string(m_mpv, "framedrop", cfgStr("mpv-framedrop", "vo").toUtf8().constData());
    mpv_set_property_string(m_mpv, "dither-depth", cfgStr("mpv-dither-depth", "auto").toUtf8().constData());
    mpv_set_property_string(m_mpv, "deband", config_GetInt(nullptr, "mpv-deband") ? "yes" : "no");
    mpv_set_property_string(m_mpv, "interpolation", config_GetInt(nullptr, "mpv-interpolation") ? "yes" : "no");
    mpv_set_property_string(m_mpv, "hdr-compute-peak", config_GetInt(nullptr, "mpv-hdr-compute-peak") ? "yes" : "no");
    mpv_set_property_string(m_mpv, "target-colorspace-hint", config_GetInt(nullptr, "mpv-target-colorspace-hint") ? "yes" : "no");
    mpv_set_property_string(m_mpv, "icc-profile-auto", config_GetInt(nullptr, "mpv-icc-profile-auto") ? "yes" : "no");
    mpv_set_property_string(m_mpv, "keep-open", config_GetInt(nullptr, "mpv-keep-open") ? "yes" : "no");

    /* Color / Geometry */
    setPropertyDouble("sharpen", (double)config_GetFloat(nullptr, "mpv-sharpen"));
    setPropertyDouble("panscan", (double)config_GetFloat(nullptr, "mpv-panscan"));
    setPropertyInt("video-rotate", config_GetInt(nullptr, "mpv-rotate"));
    m_flipH = config_GetInt(nullptr, "mpv-flip-h") != 0;
    m_flipV = config_GetInt(nullptr, "mpv-flip-v") != 0;
    m_customVf = cfgStr("mpv-custom-vf");

    /* NVIDIA RTX VSR */
    m_vsrUserEnabled = config_GetInt(nullptr, "mpv-nvidia-vsr-auto") != 0 && m_gpu.isNvidia;
    m_vsrAutoOnlyUpscale = config_GetInt(nullptr, "mpv-nvidia-vsr-upscale-only") != 0;
    m_vsrScale = std::clamp((double)config_GetFloat(nullptr, "mpv-nvidia-vsr-scale"), 1.0, 4.0);
    m_vsrMode = cfgStr("mpv-nvidia-vsr-mode", "nvidia");
    m_trueHdrEnabled = config_GetInt(nullptr, "mpv-nvidia-true-hdr") != 0 && m_gpu.isNvidiaRtx;
    applyVideoFilters();

    /* Audio */
    QString audioDev = cfgStr("mpv-audio-device", "auto");
    if (!audioDev.isEmpty())
        mpv_set_property_string(m_mpv, "audio-device", audioDev.toUtf8().constData());
    mpv_set_property_string(m_mpv, "audio-channels", cfgStr("mpv-audio-channels", "auto").toUtf8().constData());
    mpv_set_property_string(m_mpv, "audio-pitch-correction", config_GetInt(nullptr, "mpv-audio-pitch-correction") ? "yes" : "no");
    mpv_set_property_string(m_mpv, "audio-exclusive", config_GetInt(nullptr, "mpv-audio-exclusive") ? "yes" : "no");
    int64_t volMax = std::clamp((int64_t)config_GetInt(nullptr, "qt-max-volume"), (int64_t)100, (int64_t)300);
    setPropertyInt("volume-max", volMax);
    m_loudnormEnabled = config_GetInt(nullptr, "mpv-loudnorm") != 0;
    m_customAf = cfgStr("mpv-custom-af");
    m_eqEnabled = config_GetInt(nullptr, "equalizer-enable") != 0;
    m_eqPreamp = (double)config_GetFloat(nullptr, "equalizer-preamp");
    m_eqBands = cfgStr("equalizer-bands", "0 0 0 0 0 0 0 0 0 0");
    applyAudioFilters();

    /* Subtitles */
    mpv_set_property_string(m_mpv, "sub-visibility", config_GetInt(nullptr, "mpv-sub-visibility") ? "yes" : "no");
    setPropertyDouble("sub-scale", std::clamp((double)config_GetFloat(nullptr, "mpv-sub-scale"), 0.2, 4.0));
    setPropertyInt("sub-pos", std::clamp((int64_t)config_GetInt(nullptr, "mpv-sub-pos"), (int64_t)0, (int64_t)150));
    mpv_set_property_string(m_mpv, "sub-auto", cfgStr("mpv-sub-auto", "fuzzy").toUtf8().constData());
    mpv_set_property_string(m_mpv, "sub-ass-override", cfgStr("mpv-sub-ass-override", "no").toUtf8().constData());
    mpv_set_property_string(m_mpv, "sub-font", cfgStr("mpv-sub-font", "Segoe UI").toUtf8().constData());
    mpv_set_property_string(m_mpv, "sub-bold", config_GetInt(nullptr, "mpv-sub-bold") ? "yes" : "no");
    setPropertyDouble("sub-border-size", (double)config_GetFloat(nullptr, "mpv-sub-border-size"));
    setPropertyDouble("sub-shadow-offset", (double)config_GetFloat(nullptr, "mpv-sub-shadow-offset"));

    /* OSD & Screenshots */
    setPropertyInt("osd-level", std::clamp((int64_t)config_GetInt(nullptr, "mpv-osd-level"), (int64_t)0, (int64_t)3));
    mpv_set_property_string(m_mpv, "osd-bar", "yes");
    mpv_set_property_string(m_mpv, "osd-on-seek", "msg-bar");
    setPropertyInt("osd-bar-w", 60);
    setPropertyInt("osd-bar-h", 3);
    setPropertyInt("osd-duration", 1600);
    setPropertyInt("osd-font-size", 36);
    mpv_set_property_string(m_mpv, "screenshot-format", cfgStr("mpv-screenshot-format", "png").toUtf8().constData());
    QString shotDir = cfgStr("mpv-screenshot-dir");
    if (!shotDir.isEmpty())
        mpv_set_property_string(m_mpv, "screenshot-dir", shotDir.toUtf8().constData());
    mpv_set_property_string(m_mpv, "screenshot-template", cfgStr("mpv-screenshot-template", "vlc-mpv-%F-%P").toUtf8().constData());

    /* Cache & yt-dlp */
    int64_t cacheMb = std::clamp((int64_t)config_GetInt(nullptr, "mpv-cache-mb"), (int64_t)10, (int64_t)4096);
    QByteArray maxBytes = QByteArray::number((qlonglong)(cacheMb * 1024 * 1024));
    mpv_set_property_string(m_mpv, "demuxer-max-bytes", maxBytes.constData());
    setPropertyInt("demuxer-readahead-secs", std::clamp((int64_t)config_GetInt(nullptr, "mpv-cache-secs"), (int64_t)0, (int64_t)3600));
    QString ytdlFmt = cfgStr("mpv-ytdl-format", "bestvideo[height<=?1080]+bestaudio/best");
    mpv_set_property_string(m_mpv, "ytdl-format", ytdlFmt.toUtf8().constData());

    /* GLSL Shaders */
    applyGlslShaders();
}

QString MpvEngine::shadersDir() const
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dir.isEmpty())
        dir = QDir::homePath() + "/.config/vlc-mpv";
    QString sdir = QDir::toNativeSeparators(QDir(dir).filePath("shaders"));
    QDir().mkpath(sdir);
    return sdir;
}

QStringList MpvEngine::activeGlslShaders() const
{
    QString raw = cfgStr("mpv-glsl-shaders");
    if (raw.trimmed().isEmpty()) return {};
    QStringList out;
    for (const QString &p : raw.split(';', Qt::SkipEmptyParts)) {
        QString t = p.trimmed();
        if (!t.isEmpty()) out << QDir::toNativeSeparators(t);
    }
    return out;
}

void MpvEngine::setGlslShaders(const QStringList &paths)
{
    QStringList cleaned;
    for (const QString &p : paths) {
        QString t = p.trimmed();
        if (!t.isEmpty() && QFileInfo::exists(t))
            cleaned << QDir::toNativeSeparators(t);
    }
    config_PutPsz(nullptr, "mpv-glsl-shaders", cleaned.join(';').toUtf8().constData());
    config_SaveConfigFile(nullptr);
    applyGlslShaders();
}

void MpvEngine::applyGlslShaders()
{
    if (!m_mpv) return;
    QStringList shaders = activeGlslShaders();
    const char *clr[] = { "change-list", "glsl-shaders", "clr", "", nullptr };
    mpv_command(m_mpv, clr);
    for (const QString &path : shaders) {
        if (!QFileInfo::exists(path)) continue;
        QByteArray pb = QDir::fromNativeSeparators(path).toUtf8();
        const char *app[] = { "change-list", "glsl-shaders", "append", pb.constData(), nullptr };
        mpv_command(m_mpv, app);
    }
}

void MpvEngine::updateAutoVsrForVideoSize(int w, int h)
{
    if (w <= 0 || h <= 0) return;
    m_videoW = w;
    m_videoH = h;
    applyVideoFilters();
}

void MpvEngine::applyVideoFilters()
{
    if (!m_mpv) return;
    QStringList filters;

    /* Determine whether NVIDIA RTX VSR should engage & smart-fit scale to display */
    bool shouldVsr = m_vsrUserEnabled && m_gpu.isNvidia;
    double effectiveScale = m_vsrScale;
    if (shouldVsr && m_vsrAutoOnlyUpscale && m_videoW > 0 && m_videoH > 0) {
        QSize screenSz(1920, 1080);
        if (QScreen *scr = QGuiApplication::primaryScreen())
            screenSz = scr->size() * scr->devicePixelRatio();
        if (m_videoW >= screenSz.width() || m_videoH >= screenSz.height()) {
            /* Video is already native display width/height (e.g. 1920x800 on 1080p) */
            shouldVsr = false;
        } else {
            double fitW = (double)screenSz.width() / (double)m_videoW;
            double fitH = (double)screenSz.height() / (double)m_videoH;
            double fitScale = std::max(1.0, std::min(fitW, fitH));
            effectiveScale = std::min(m_vsrScale, fitScale);
        }
    }

    bool wantHdr = m_trueHdrEnabled && m_gpu.isNvidiaRtx;
    if (shouldVsr || wantHdr) {
        QString mode = shouldVsr ? m_vsrMode : QStringLiteral("standard");
        QString hdrFlag = wantHdr ? QStringLiteral("yes") : QStringLiteral("no");
        double sc = shouldVsr ? effectiveScale : 1.0;
        /* Ensure D3D11VA hardware decode is active for d3d11vpp */
        mpv_set_property_string(m_mpv, "hwdec", "d3d11va");
        filters << QString("d3d11vpp=scale=%1:scaling-mode=%2:nvidia-true-hdr=%3")
                   .arg(sc, 0, 'f', 2).arg(mode).arg(hdrFlag);
    }

    m_vsrActive = shouldVsr;
    m_trueHdrActive = wantHdr;

    /* VLC Tools -> Effects -> Video Effects -> Crop pixel cropping */
    if ((m_cropTop > 0 || m_cropBottom > 0 || m_cropLeft > 0 || m_cropRight > 0) && m_videoW > 0 && m_videoH > 0) {
        int cw = std::max(16, m_videoW.load() - m_cropLeft - m_cropRight);
        int ch = std::max(16, m_videoH.load() - m_cropTop - m_cropBottom);
        filters << QString("crop=%1:%2:%3:%4").arg(cw).arg(ch).arg(m_cropLeft).arg(m_cropTop);
    }

    if (m_flipH) filters << "hflip";
    if (m_flipV) filters << "vflip";
    if (!m_customVf.trimmed().isEmpty()) filters << m_customVf.trimmed();

    QByteArray vfStr = filters.join(",").toUtf8();
    mpv_set_property_string(m_mpv, "vf", vfStr.constData());
}

void MpvEngine::setNvidiaVsr(bool enabled, double scale, const QString &mode, bool trueHdr)
{
    m_vsrUserEnabled = enabled && m_gpu.isNvidia;
    m_vsrScale = std::clamp(scale, 1.0, 4.0);
    m_vsrMode = mode.isEmpty() ? QStringLiteral("nvidia") : mode;
    m_trueHdrEnabled = trueHdr && m_gpu.isNvidiaRtx;
    config_PutInt(nullptr, "mpv-nvidia-vsr-auto", enabled ? 1 : 0);
    config_PutFloat(nullptr, "mpv-nvidia-vsr-scale", (float)m_vsrScale);
    config_PutPsz(nullptr, "mpv-nvidia-vsr-mode", m_vsrMode.toUtf8().constData());
    config_PutInt(nullptr, "mpv-nvidia-true-hdr", trueHdr ? 1 : 0);
    config_SaveConfigFile(nullptr);
    applyVideoFilters();
    showOsdText(m_vsrActive ? QString("NVIDIA RTX VSR: ON (%1x, %2)").arg(m_vsrScale, 0, 'f', 1).arg(m_vsrMode)
                            : QString("NVIDIA RTX VSR: OFF"));
}

void MpvEngine::stopPlaybackForQuit()
{
    m_shuttingDown = true;
    m_running = false;
    if (m_mpv) {
        const char *cmd[] = { "quit", nullptr };
        mpv_command_async(m_mpv, 0, cmd);
        mpv_wakeup(m_mpv);
    }
}

void MpvEngine::shutdown()
{
    m_shuttingDown = true;
    saveCurrentResumeTime(true);
    if (config_GetInt(nullptr, "volume-save")) {
        config_PutFloat(nullptr, "vlc-mpv-saved-volume", m_volume.load());
        config_SaveConfigFile(nullptr);
    }

    bool wasRunning = m_running.exchange(false);
    mpv_handle *mpv = m_mpv;
    m_mpv = nullptr;
    m_videoAttached = false;

    if (mpv) {
        const char *cmd[] = { "quit", nullptr };
        mpv_command_async(mpv, 0, cmd);
        mpv_wakeup(mpv);
    }

    if (wasRunning && m_eventThread) {
        if (!m_eventThread->wait(1200)) {
            m_shutdownTimedOut = true;
            m_eventThread->terminate();
            m_eventThread->wait(200);
        }
        delete m_eventThread;
        m_eventThread = nullptr;
    }

    if (mpv) {
        /* Tear down libmpv with a strict deadline so a wedged D3D11/DXGI/WASAPI thread
           can never leave an orphaned vlc-mpv.exe process behind in Task Manager. */
        auto done = std::make_shared<std::atomic<bool>>(false);
        auto mtx = std::make_shared<std::mutex>();
        auto cv = std::make_shared<std::condition_variable>();
        std::thread([mpv, done, mtx, cv]() {
            mpv_terminate_destroy(mpv);
            {
                std::lock_guard<std::mutex> lk(*mtx);
                done->store(true);
            }
            cv->notify_all();
        }).detach();

        std::unique_lock<std::mutex> lk(*mtx);
        if (!cv->wait_for(lk, std::chrono::milliseconds(1500), [&]() { return done->load(); })) {
            m_shutdownTimedOut = true;
            msg_Warn(m_intf, "mpv_terminate_destroy timed out after 1500ms; exiting cleanly");
        }
    }
}

void MpvEngine::saveCurrentResumeTime(bool force)
{
    if (!m_intf || !m_currentItem || m_currentItem->i_type != ITEM_TYPE_FILE) return;
    int64_t nowMs = QDateTime::currentMSecsSinceEpoch();
    if (!force && (nowMs - m_lastResumeSaveMs.load() < 2000)) return;
    m_lastResumeSaveMs = nowMs;

    int64_t lenUs = m_lengthUs.load();
    int64_t curUs = m_timeUs.load();
    if (lenUs < 10 * CLOCK_FREQ) return; /* only track files >= 10 seconds */

    QString uri = QString::fromUtf8(m_currentItem->psz_uri ? m_currentItem->psz_uri : "");
    if (uri.isEmpty()) return;

    double pos = (double)curUs / (double)lenUs;
    int64_t saveUs = (pos >= 0.02 && pos <= 0.95) ? curUs : -1;
    if (saveUs > 0) {
        QMutexLocker lk(&m_mutex);
        m_lastResumeUri = uri;
        m_lastResumeTimeUs = saveUs;
    }

    if (m_shuttingDown && !force) return;

    if (QCoreApplication *app = QCoreApplication::instance()) {
        if (force && QThread::currentThread() == app->thread()) {
            if (RecentsMRL *rec = RecentsMRL::getInstance(m_intf)) {
                rec->addRecent(uri);
                rec->setTime(uri, saveUs);
            }
            return;
        }
        /* Coalesce async saves so eventLoop never floods the GUI thread */
        if (!force && m_resumeSavePending.exchange(true))
            return;
        intf_thread_t *intf = m_intf;
        QMetaObject::invokeMethod(app, [this, intf, uri, saveUs, force]() {
            if (!force) m_resumeSavePending = false;
            if (RecentsMRL *rec = RecentsMRL::getInstance(intf)) {
                rec->addRecent(uri);
                rec->setTime(uri, saveUs);
            }
        }, Qt::QueuedConnection);
    }
}

void MpvEngine::checkAndPromptResume()
{
    if (m_resumeChecked.exchange(true)) return;
    if (!m_intf || !m_currentItem || m_currentItem->i_type != ITEM_TYPE_FILE) return;
    if (config_GetInt(nullptr, "qt-continue") == 0) return; /* Never */

    int64_t lenUs = m_lengthUs.load();
    if (lenUs < 10 * CLOCK_FREQ) return;

    QString uri = QString::fromUtf8(m_currentItem->psz_uri ? m_currentItem->psz_uri : "");
    if (uri.isEmpty()) return;

    RecentsMRL *rec = RecentsMRL::getInstance(m_intf);
    if (!rec) return;
    int savedMs = rec->time(uri);
    if (savedMs <= 2000) return;
    if ((int64_t)savedMs * 1000 >= (int64_t)(lenUs * 0.96)) return;

    MainInputManager *mim = MainInputManager::getInstance(m_intf);
    if (!mim || !mim->getIM()) return;
    int64_t resumeArg = (int64_t)savedMs * 1000;
    QMetaObject::invokeMethod(mim->getIM(), [mim, resumeArg]() {
        if (mim->getIM()) emit mim->getIM()->resumePlayback(resumeArg);
    }, Qt::QueuedConnection);
}

void MpvEngine::attachVideoWindow(void *hwnd)
{
    if (!m_mpv || !hwnd) return;
    int64_t wid = reinterpret_cast<int64_t>(hwnd);
    int rc = mpv_set_property(m_mpv, "wid", MPV_FORMAT_INT64, &wid);
    if (rc < 0)
        msg_Warn(m_intf, "mpv_set_property(wid) returned %d: %s", rc, mpv_error_string(rc));
    else
        msg_Info(m_intf, "Attached libmpv video output to VLC VideoWidget HWND=0x%llx", (unsigned long long)wid);
    m_videoAttached = (rc >= 0);
}

void MpvEngine::detachVideoWindow()
{
    if (m_videoAttached.exchange(false)) {
        if (m_mpv && !m_shuttingDown) {
            int64_t zero = 0;
            mpv_set_property_async(m_mpv, 0, "wid", MPV_FORMAT_INT64, &zero);
        }
        if (m_intf && m_intf->p_sys && m_intf->p_sys->p_mi && !m_shuttingDown) {
            auto *mi = m_intf->p_sys->p_mi;
            /* Never call mi->releaseVideo() on the GUI thread — askReleaseVideo uses BlockingQueuedConnection! */
            if (QThread::currentThread() == mi->thread())
                mi->releaseVideoSlot(true);
            else
                QMetaObject::invokeMethod(mi, "releaseVideoSlot", Qt::QueuedConnection, Q_ARG(bool, true));
        }
    }
}

void MpvEngine::ensureInputCreated()
{
    if (!m_input) {
        m_input = (input_thread_t *)vlc_object_create(VLC_OBJECT(m_playlist), sizeof(input_thread_t));
        m_input->psz_object_type = "input";
        vlc_mpv::var_set_internal_int(VLC_OBJECT(m_input), "state", INIT_S);
        vlc_mpv::var_set_internal_float(VLC_OBJECT(m_input), "rate", 1.0f);
        vlc_mpv::var_set_internal_int(VLC_OBJECT(m_input), "can-seek", 1);
        vlc_mpv::var_set_internal_int(VLC_OBJECT(m_input), "can-pause", 1);
        vlc_mpv::var_set_internal_int(VLC_OBJECT(m_input), "can-rate", 1);
        vlc_mpv::var_set_internal_int(VLC_OBJECT(m_input), "audio-es", -1);
        vlc_mpv::var_set_internal_int(VLC_OBJECT(m_input), "video-es", -1);
        vlc_mpv::var_set_internal_int(VLC_OBJECT(m_input), "spu-es", -1);
        vlc_mpv::var_set_internal_int(VLC_OBJECT(m_input), "chapter", 0);
        vlc_mpv::var_set_internal_int(VLC_OBJECT(m_input), "title", 0);
        vlc_mpv::var_set_internal_int(VLC_OBJECT(m_input), "audio-delay", 0);
        vlc_mpv::var_set_internal_int(VLC_OBJECT(m_input), "spu-delay", 0);
    }
}

void MpvEngine::setCurrentItem(input_item_t *item)
{
    QMutexLocker lk(&m_mutex);
    if (m_currentItem == item) return;
    if (m_currentItem) input_item_Release(m_currentItem);
    m_currentItem = item ? input_item_Hold(item) : nullptr;
}

void MpvEngine::loadFile(const char *uri, bool append, bool playNow)
{
    if (!m_mpv || !uri || !uri[0]) return;
    QString target = uriToMpvTarget(uri);
    QByteArray utf8 = target.toUtf8();

    if (playNow) {
        saveCurrentResumeTime(true);
        m_resumeChecked = false;
        ensureInputCreated();
        if (m_intf && m_intf->p_sys && m_intf->p_sys->p_mi && !m_videoAttached) {
            auto *mi = m_intf->p_sys->p_mi;
            bool ok = false;
            Qt::ConnectionType ct = (QThread::currentThread() == mi->thread())
                                        ? Qt::DirectConnection
                                        : Qt::BlockingQueuedConnection;
            QMetaObject::invokeMethod(mi, "getVideoSlot", ct,
                Q_ARG(struct vout_window_t *, m_voutWindow),
                Q_ARG(unsigned int, 640),
                Q_ARG(unsigned int, 360),
                Q_ARG(bool, false),
                Q_ARG(bool *, &ok));
            if (ok && m_voutWindow->handle.hwnd)
                attachVideoWindow(m_voutWindow->handle.hwnd);
        }

        if (m_intf) {
            if (RecentsMRL *rec = RecentsMRL::getInstance(m_intf))
                rec->addRecent(QString::fromUtf8(uri));
        }

        const char *cmd[] = { "loadfile", utf8.constData(), "replace", nullptr };
        mpv_command_async(m_mpv, 0, cmd);
        int flag = 0;
        mpv_set_property_async(m_mpv, 0, "pause", MPV_FORMAT_FLAG, &flag);
        m_state = OPENING_S;
        m_eof = false;
        syncInputStateVars();
    } else if (append) {
        const char *cmd[] = { "loadfile", utf8.constData(), "append", nullptr };
        mpv_command_async(m_mpv, 0, cmd);
    }
}

QString MpvEngine::runCommandString(const QString &cmd)
{
    if (!m_mpv) return "mpv not initialized";
    int rc = mpv_command_string(m_mpv, cmd.toUtf8().constData());
    if (rc < 0) return QString("Error %1: %2").arg(rc).arg(mpv_error_string(rc));
    return "OK";
}

void MpvEngine::showOsdText(const QString &text, int durationMs)
{
    if (!m_mpv) return;
    QByteArray msg = text.toUtf8();
    QByteArray dur = QByteArray::number(durationMs);
    const char *cmd[] = { "show-text", msg.constData(), dur.constData(), nullptr };
    mpv_command_async(m_mpv, 0, cmd);
}

void MpvEngine::toggleStatsOverlay()
{
    if (!m_mpv) return;
    const char *cmd[] = { "script-binding", "stats/display-stats-toggle", nullptr };
    mpv_command_async(m_mpv, 0, cmd);
}

QString MpvEngine::getPropertyString(const char *name) const
{
    if (!m_mpv || !name) return QString();
    char *val = mpv_get_property_string(m_mpv, name);
    if (!val) return QString();
    QString s = QString::fromUtf8(val);
    mpv_free(val);
    return s;
}

double MpvEngine::getPropertyDouble(const char *name, double def) const
{
    if (!m_mpv || !name) return def;
    double v = def;
    if (mpv_get_property(m_mpv, name, MPV_FORMAT_DOUBLE, &v) < 0) return def;
    return v;
}

int64_t MpvEngine::getPropertyInt(const char *name, int64_t def) const
{
    if (!m_mpv || !name) return def;
    int64_t v = def;
    if (mpv_get_property(m_mpv, name, MPV_FORMAT_INT64, &v) < 0) return def;
    return v;
}

bool MpvEngine::getPropertyBool(const char *name, bool def) const
{
    if (!m_mpv || !name) return def;
    int v = def ? 1 : 0;
    if (mpv_get_property(m_mpv, name, MPV_FORMAT_FLAG, &v) < 0) return def;
    return v != 0;
}

MpvLiveStats MpvEngine::queryLiveStats() const
{
    MpvLiveStats s;
    s.videoCodec = getPropertyString("video-codec");
    s.audioCodec = getPropertyString("audio-codec");
    s.hwdecCurrent = getPropertyString("hwdec-current");
    s.voCurrent = getPropertyString("current-vo");
    s.mediaTitle = getPropertyString("media-title");
    s.fileFormat = getPropertyString("file-format");
    s.pixelFormat = getPropertyString("video-params/pixelformat");
    s.colorspace = getPropertyString("video-params/primaries");
    s.width = (int)getPropertyInt("video-params/w");
    s.height = (int)getPropertyInt("video-params/h");
    s.displayW = (int)getPropertyInt("video-out-params/dw");
    s.displayH = (int)getPropertyInt("video-out-params/dh");
    s.fps = getPropertyDouble("estimated-vf-fps");
    s.videoBitrateKbps = getPropertyDouble("video-bitrate") / 1000.0;
    s.audioBitrateKbps = getPropertyDouble("audio-bitrate") / 1000.0;
    s.avSync = getPropertyDouble("avsync");
    s.cacheDuration = getPropertyDouble("demuxer-cache-duration");
    s.droppedFrames = getPropertyInt("frame-drop-count");
    s.decoderDropped = getPropertyInt("decoder-frame-drop-count");
    s.audioChannels = getPropertyInt("audio-params/channel-count");
    s.audioSampleRate = getPropertyInt("audio-params/samplerate");
    s.audioFormat = getPropertyString("audio-params/format");
    s.vsrActive = m_vsrActive.load();
    s.trueHdrActive = m_trueHdrActive.load();
    return s;
}

void MpvEngine::play()
{
    if (!m_mpv) return;
    if (m_state == END_S && m_playlist->p_playing && m_playlist->p_playing->i_children > 0) {
        int idx = m_playlist->i_current_index;
        if (idx < 0 || idx >= m_playlist->p_playing->i_children) idx = 0;
        playlist_item_t *it = m_playlist->p_playing->pp_children[idx];
        if (it && it->p_input) {
            setCurrentItem(it->p_input);
            loadFile(it->p_input->psz_uri, false, true);
            return;
        }
    }
    int flag = 0;
    mpv_set_property_async(m_mpv, 0, "pause", MPV_FORMAT_FLAG, &flag);
}

void MpvEngine::pause()
{
    if (!m_mpv) return;
    int flag = 1;
    mpv_set_property_async(m_mpv, 0, "pause", MPV_FORMAT_FLAG, &flag);
}

void MpvEngine::togglePause()
{
    if (!m_mpv) return;
    if (m_state == END_S) { play(); return; }
    /* Strictly non-blocking on GUI thread: never run QSettings::sync() inside a Space keypress */
    const char *cmd[] = { "cycle", "pause", nullptr };
    mpv_command_async(m_mpv, 0, cmd);
}

void MpvEngine::setPaused(bool p)
{
    if (!m_mpv) return;
    int flag = p ? 1 : 0;
    mpv_set_property_async(m_mpv, 0, "pause", MPV_FORMAT_FLAG, &flag);
}

void MpvEngine::stop()
{
    if (!m_mpv) return;
    saveCurrentResumeTime(true);
    const char *cmd[] = { "stop", nullptr };
    mpv_command_async(m_mpv, 0, cmd);
    m_state = END_S;
    m_timeUs = 0;
    m_position = 0.0;
    m_hasVideo = false;
    detachVideoWindow();
    syncInputStateVars();
    vlc_mpv::var_set_internal_addr(VLC_OBJECT(m_playlist), "input-current", nullptr);
    postIMEvent(IMEvent::ItemChanged, nullptr);
    postIMEvent(IMEvent::ItemStateChanged, m_currentItem);
    postIMEvent(IMEvent::PositionUpdate);
    postIMEvent(IMEvent::InterfaceVoutUpdate);
}

void MpvEngine::next()
{
    if (!m_playlist || !m_playlist->p_playing || m_playlist->p_playing->i_children <= 0) return;
    saveCurrentResumeTime(true);
    int count = m_playlist->p_playing->i_children;
    int nextIdx = m_random ? (rand() % count) : (m_playlist->i_current_index + 1);
    if (nextIdx >= count) {
        if (m_loopMode == 2) nextIdx = 0;
        else { stop(); return; }
    }
    m_playlist->i_current_index = nextIdx;
    playlist_item_t *it = m_playlist->p_playing->pp_children[nextIdx];
    if (it && it->p_input) {
        setCurrentItem(it->p_input);
        loadFile(it->p_input->psz_uri, false, true);
    }
}

void MpvEngine::prev()
{
    if (!m_playlist || !m_playlist->p_playing || m_playlist->p_playing->i_children <= 0) return;
    saveCurrentResumeTime(true);
    int count = m_playlist->p_playing->i_children;
    int prevIdx = m_playlist->i_current_index - 1;
    if (prevIdx < 0) prevIdx = (m_loopMode == 2) ? (count - 1) : 0;
    m_playlist->i_current_index = prevIdx;
    playlist_item_t *it = m_playlist->p_playing->pp_children[prevIdx];
    if (it && it->p_input) {
        setCurrentItem(it->p_input);
        loadFile(it->p_input->psz_uri, false, true);
    }
}

void MpvEngine::seekPercent(double pos01)
{
    if (!m_mpv) return;
    double pct = std::clamp(pos01, 0.0, 1.0) * 100.0;
    QByteArray val = QByteArray::number(pct, 'f', 4);
    const char *cmd[] = { "osd-msg-bar", "seek", val.constData(), "absolute-percent", nullptr };
    mpv_command_async(m_mpv, 0, cmd);
}

void MpvEngine::seekTimeUs(int64_t us)
{
    if (!m_mpv) return;
    double sec = std::max(0.0, (double)us / 1000000.0);
    QByteArray val = QByteArray::number(sec, 'f', 3);
    const char *cmd[] = { "osd-msg-bar", "seek", val.constData(), "absolute", nullptr };
    mpv_command_async(m_mpv, 0, cmd);
}

void MpvEngine::seekRelativeSec(double sec)
{
    if (!m_mpv) return;
    QByteArray val = QByteArray::number(sec, 'f', 2);
    const char *cmd[] = { "osd-msg-bar", "seek", val.constData(), "relative", nullptr };
    mpv_command_async(m_mpv, 0, cmd);
}

void MpvEngine::frameStep()
{
    if (!m_mpv) return;
    const char *cmd[] = { "frame-step", nullptr };
    mpv_command_async(m_mpv, 0, cmd);
    showOsdText("Frame +1", 800);
}

void MpvEngine::frameBackStep()
{
    if (!m_mpv) return;
    const char *cmd[] = { "frame-back-step", nullptr };
    mpv_command_async(m_mpv, 0, cmd);
    showOsdText("Frame -1", 800);
}

void MpvEngine::cycleABLoop()
{
    if (!m_mpv) return;
    const char *cmd[] = { "ab-loop", nullptr };
    mpv_command_async(m_mpv, 0, cmd);
    m_abLoopState = (m_abLoopState + 1) % 3;
    if (m_abLoopState == 1) showOsdText("A-B Loop: Point A set");
    else if (m_abLoopState == 2) showOsdText("A-B Loop: Active");
    else showOsdText("A-B Loop: Cleared");
}

void MpvEngine::clearABLoop()
{
    if (!m_mpv) return;
    mpv_set_property_string(m_mpv, "ab-loop-a", "no");
    mpv_set_property_string(m_mpv, "ab-loop-b", "no");
    m_abLoopState = 0;
    showOsdText("A-B Loop: Cleared");
}

void MpvEngine::cycleAudioTrack()
{
    if (!m_mpv) return;
    const char *cmd[] = { "osd-msg", "cycle", "audio", nullptr };
    mpv_command_async(m_mpv, 0, cmd);
}

void MpvEngine::cycleAudioDevice()
{
    if (!m_mpv) return;
    auto devs = listAudioDevices();
    if (devs.isEmpty()) return;
    QString cur = getPropertyString("audio-device");
    int idx = 0;
    for (int i = 0; i < devs.size(); i++) {
        if (devs[i].first == cur) { idx = (i + 1) % devs.size(); break; }
    }
    setAudioDevice(devs[idx].first.toUtf8().constData());
    showOsdText(QString("Audio Device: %1").arg(devs[idx].second), 1600);
}

void MpvEngine::cycleVideoTrack()
{
    if (!m_mpv) return;
    const char *cmd[] = { "osd-msg", "cycle", "video", nullptr };
    mpv_command_async(m_mpv, 0, cmd);
}

void MpvEngine::cycleSubtitleTrack()
{
    if (!m_mpv) return;
    const char *cmd[] = { "osd-msg", "cycle", "sub", nullptr };
    mpv_command_async(m_mpv, 0, cmd);
}

void MpvEngine::reverseSubtitleTrack()
{
    if (!m_mpv) return;
    const char *cmd[] = { "osd-msg", "cycle", "sub", "down", nullptr };
    mpv_command_async(m_mpv, 0, cmd);
}

void MpvEngine::toggleSubtitleVisibility()
{
    if (!m_mpv) return;
    bool cur = getPropertyBool("sub-visibility", true);
    setPropertyBool("sub-visibility", !cur);
    config_PutInt(nullptr, "mpv-sub-visibility", !cur ? 1 : 0);
    showOsdText(!cur ? "Subtitles: ON" : "Subtitles: OFF");
}

void MpvEngine::cycleAspectRatio()
{
    m_arIdx = (m_arIdx + 1) % (int)ARRAY_SIZE(kAspectRatios);
    setAspectRatio(kAspectRatios[m_arIdx]);
    showOsdText(QString("Aspect Ratio: %1").arg(kAspectRatios[m_arIdx][0] ? kAspectRatios[m_arIdx] : "Default"));
}

void MpvEngine::cycleCrop()
{
    m_cropIdx = (m_cropIdx + 1) % (int)ARRAY_SIZE(kCrops);
    setCrop(kCrops[m_cropIdx]);
    showOsdText(QString("Crop: %1").arg(kCrops[m_cropIdx][0] ? kCrops[m_cropIdx] : "Default"));
}

void MpvEngine::cycleZoom()
{
    static const double zooms[] = { 1.0, 1.25, 1.5, 2.0, 0.5, 0.25 };
    m_zoomIdx = (m_zoomIdx + 1) % (int)ARRAY_SIZE(zooms);
    setZoom(zooms[m_zoomIdx]);
    showOsdText(QString("Zoom: %1x").arg(zooms[m_zoomIdx], 0, 'f', 2));
}

void MpvEngine::toggleAutoscale()
{
    m_autoscale = !m_autoscale;
    mpv_set_property_string(m_mpv, "video-unscaled", m_autoscale ? "no" : "yes");
    showOsdText(m_autoscale ? "Autoscale: ON" : "Autoscale: OFF");
}

void MpvEngine::cycleDeinterlace()
{
    m_deintState = (m_deintState + 1) % 3;
    int val = (m_deintState == 0) ? 0 : (m_deintState == 1 ? -1 : 1);
    setDeinterlace(val, nullptr);
    showOsdText(QString("Deinterlace: %1").arg(val == 0 ? "Off" : (val < 0 ? "Auto" : "On")));
}

void MpvEngine::cycleDeinterlaceMode()
{
    cycleDeinterlace();
}

void MpvEngine::adjustPixelCrop(int top, int bottom, int left, int right)
{
    m_cropTop = std::max(0, m_cropTop + top);
    m_cropBottom = std::max(0, m_cropBottom + bottom);
    m_cropLeft = std::max(0, m_cropLeft + left);
    m_cropRight = std::max(0, m_cropRight + right);
    applyVideoFilters();
    showOsdText(QString("Crop px T:%1 B:%2 L:%3 R:%4").arg(m_cropTop).arg(m_cropBottom).arg(m_cropLeft).arg(m_cropRight));
}

void MpvEngine::setPixelCrop(int top, int bottom, int left, int right)
{
    m_cropTop = std::max(0, top);
    m_cropBottom = std::max(0, bottom);
    m_cropLeft = std::max(0, left);
    m_cropRight = std::max(0, right);
    applyVideoFilters();
}

void MpvEngine::showProgressOsd()
{
    if (!m_mpv) return;
    const char *cmd[] = { "show-progress", nullptr };
    mpv_command_async(m_mpv, 0, cmd);
}

void MpvEngine::cycleLoopMode()
{
    int nextMode = (m_loopMode.load() + 1) % 3;
    setLoopMode(nextMode);
    vlc_mpv::var_set_internal_bool(VLC_OBJECT(m_playlist), "loop", nextMode == 2);
    vlc_mpv::var_set_internal_bool(VLC_OBJECT(m_playlist), "repeat", nextMode == 1);
    showOsdText(QString("Loop: %1").arg(nextMode == 0 ? "Off" : (nextMode == 1 ? "Repeat One" : "Repeat All")));
}

void MpvEngine::nextChapter()
{
    if (!m_mpv) return;
    const char *cmd[] = { "add", "chapter", "1", nullptr };
    mpv_command_async(m_mpv, 0, cmd);
}

void MpvEngine::prevChapter()
{
    if (!m_mpv) return;
    const char *cmd[] = { "add", "chapter", "-1", nullptr };
    mpv_command_async(m_mpv, 0, cmd);
}

void MpvEngine::setSpeed(double rate)
{
    if (!m_mpv) return;
    rate = std::clamp(rate, 0.1, 16.0);
    m_speed = rate;
    mpv_set_property_async(m_mpv, 0, "speed", MPV_FORMAT_DOUBLE, &rate);
    showOsdText(QString("Speed: %1x").arg(rate, 0, 'f', 2), 1200);
}

double MpvEngine::getSpeed() const { return m_speed.load(); }

void MpvEngine::setVolume(float vol01)
{
    if (!m_mpv) return;
    float maxVol = std::clamp((float)config_GetInt(nullptr, "qt-max-volume") / 100.0f, 1.0f, 3.0f);
    vol01 = std::clamp(vol01, 0.0f, maxVol);
    bool changed = std::abs(vol01 - m_volume.load()) > 0.004f;
    m_volume = vol01;
    double mpvVol = vol01 * 100.0;
    QByteArray vstr = QByteArray::number(mpvVol, 'f', 0);
    if (changed) {
        const char *cmd[] = { "osd-msg-bar", "set", "volume", vstr.constData(), nullptr };
        mpv_command_async(m_mpv, 0, cmd);
    } else {
        mpv_set_property_async(m_mpv, 0, "volume", MPV_FORMAT_DOUBLE, &mpvVol);
    }
    vlc_mpv::var_set_internal_float(VLC_OBJECT(m_playlist), "volume", vol01);
}

float MpvEngine::getVolume() const { return m_volume.load(); }

void MpvEngine::setMute(bool mute)
{
    if (!m_mpv) return;
    m_mute = mute;
    int flag = mute ? 1 : 0;
    mpv_set_property_async(m_mpv, 0, "mute", MPV_FORMAT_FLAG, &flag);
    vlc_mpv::var_set_internal_bool(VLC_OBJECT(m_playlist), "mute", mute);
    showOsdText(mute ? "Muted" : QString("Volume: %1%").arg((int)std::round(m_volume.load() * 100.0f)), 1000);
}

bool MpvEngine::getMute() const { return m_mute.load(); }

void MpvEngine::setAudioTrack(int64_t id)
{
    if (!m_mpv) return;
    if (id <= 0) mpv_set_property_string(m_mpv, "aid", "no");
    else mpv_set_property_async(m_mpv, 0, "aid", MPV_FORMAT_INT64, &id);
}

void MpvEngine::setVideoTrack(int64_t id)
{
    if (!m_mpv) return;
    if (id <= 0) mpv_set_property_string(m_mpv, "vid", "no");
    else mpv_set_property_async(m_mpv, 0, "vid", MPV_FORMAT_INT64, &id);
}

void MpvEngine::setSubtitleTrack(int64_t id)
{
    if (!m_mpv) return;
    if (id <= 0) mpv_set_property_string(m_mpv, "sid", "no");
    else mpv_set_property_async(m_mpv, 0, "sid", MPV_FORMAT_INT64, &id);
}

void MpvEngine::addSubtitleFile(const char *path)
{
    if (!m_mpv || !path) return;
    QString target = uriToMpvTarget(path);
    QByteArray utf8 = target.toUtf8();
    const char *cmd[] = { "sub-add", utf8.constData(), "select", nullptr };
    mpv_command_async(m_mpv, 0, cmd);
    showOsdText("Subtitle loaded");
}

void MpvEngine::setAspectRatio(const char *ar)
{
    if (!m_mpv) return;
    mpv_set_property_string(m_mpv, "video-aspect-override", (ar && ar[0]) ? ar : "-1");
}

void MpvEngine::setCrop(const char *crop)
{
    if (!m_mpv) return;
    mpv_set_property_string(m_mpv, "video-crop", (crop && crop[0]) ? crop : "");
}

void MpvEngine::setZoom(double z)
{
    if (!m_mpv) return;
    double log2z = (z > 0.0) ? std::log2(z) : 0.0;
    mpv_set_property_async(m_mpv, 0, "video-zoom", MPV_FORMAT_DOUBLE, &log2z);
}

void MpvEngine::setDeinterlace(int enable, const char *)
{
    if (!m_mpv) return;
    mpv_set_property_string(m_mpv, "deinterlace", enable == 0 ? "no" : (enable < 0 ? "auto" : "yes"));
}

void MpvEngine::setRotation(int degrees)
{
    degrees = ((degrees % 360) + 360) % 360;
    setPropertyInt("video-rotate", degrees);
    config_PutInt(nullptr, "mpv-rotate", degrees);
    showOsdText(QString("Rotation: %1°").arg(degrees));
}

void MpvEngine::setFlipH(bool flip)
{
    m_flipH = flip;
    config_PutInt(nullptr, "mpv-flip-h", flip ? 1 : 0);
    applyVideoFilters();
    showOsdText(flip ? "Flip Horizontal: ON" : "Flip Horizontal: OFF");
}

void MpvEngine::setFlipV(bool flip)
{
    m_flipV = flip;
    config_PutInt(nullptr, "mpv-flip-v", flip ? 1 : 0);
    applyVideoFilters();
    showOsdText(flip ? "Flip Vertical: ON" : "Flip Vertical: OFF");
}

void MpvEngine::setPropertyString(const char *name, const char *val)
{
    if (!m_mpv || !name) return;
    mpv_set_property_string(m_mpv, name, val ? val : "");
}

void MpvEngine::setPropertyDouble(const char *name, double val)
{
    if (!m_mpv || !name) return;
    mpv_set_property_async(m_mpv, 0, name, MPV_FORMAT_DOUBLE, &val);
}

void MpvEngine::setPropertyBool(const char *name, bool val)
{
    if (!m_mpv || !name) return;
    int f = val ? 1 : 0;
    mpv_set_property_async(m_mpv, 0, name, MPV_FORMAT_FLAG, &f);
}

void MpvEngine::setPropertyInt(const char *name, int64_t val)
{
    if (!m_mpv || !name) return;
    mpv_set_property_async(m_mpv, 0, name, MPV_FORMAT_INT64, &val);
}

void MpvEngine::setEqualizer(bool enabled, double preamp, const QString &bandsStr)
{
    m_eqEnabled = enabled;
    m_eqPreamp = preamp;
    m_eqBands = bandsStr;
    applyAudioFilters();
}

void MpvEngine::setLoudnorm(bool enabled)
{
    m_loudnormEnabled = enabled;
    config_PutInt(nullptr, "mpv-loudnorm", enabled ? 1 : 0);
    applyAudioFilters();
    showOsdText(enabled ? "Loudness Norm: ON" : "Loudness Norm: OFF");
}

void MpvEngine::applyAudioFilters()
{
    if (!m_mpv) return;
    QStringList lavfi;
    if (m_eqEnabled) {
        static const int freqs[10] = { 60, 170, 310, 600, 1000, 3000, 6000, 12000, 14000, 16000 };
        QStringList parts = m_eqBands.split(' ', Qt::SkipEmptyParts);
        if (std::abs(m_eqPreamp) > 0.01)
            lavfi << QString("volume=volume=%1dB").arg(m_eqPreamp, 0, 'f', 1);
        for (int i = 0; i < 10 && i < parts.size(); i++) {
            double g = parts[i].toDouble();
            if (std::abs(g) > 0.05)
                lavfi << QString("equalizer=f=%1:t=q:w=1.4:g=%2").arg(freqs[i]).arg(g, 0, 'f', 1);
        }
    }
    if (m_loudnormEnabled)
        lavfi << "loudnorm=I=-16:TP=-1.5:LRA=11";
    if (m_compressorEnabled)
        lavfi << "acompressor=threshold=-21dB:ratio=4:attack=20:release=250";
    if (m_spatializerEnabled)
        lavfi << "extrastereo=m=2.0";

    QStringList all;
    if (!lavfi.isEmpty())
        all << QString("lavfi=[%1]").arg(lavfi.join(","));
    if (!m_customAf.trimmed().isEmpty())
        all << m_customAf.trimmed();

    mpv_set_property_string(m_mpv, "af", all.join(",").toUtf8().constData());
}

void MpvEngine::setLoopMode(int mode)
{
    m_loopMode = mode;
    if (!m_mpv) return;
    mpv_set_property_string(m_mpv, "loop-file", mode == 1 ? "inf" : "no");
    mpv_set_property_string(m_mpv, "loop-playlist", mode == 2 ? "inf" : "no");
}

void MpvEngine::setRandom(bool enabled) { m_random = enabled; }

void MpvEngine::setAudioDelayUs(int64_t us)
{
    if (!m_mpv) return;
    double sec = (double)us / 1000000.0;
    mpv_set_property_async(m_mpv, 0, "audio-delay", MPV_FORMAT_DOUBLE, &sec);
}

void MpvEngine::setSubDelayUs(int64_t us)
{
    if (!m_mpv) return;
    double sec = (double)us / 1000000.0;
    mpv_set_property_async(m_mpv, 0, "sub-delay", MPV_FORMAT_DOUBLE, &sec);
}

void MpvEngine::adjustAudioDelayMs(int deltaMs)
{
    double cur = getPropertyDouble("audio-delay", 0.0);
    double next = cur + (double)deltaMs / 1000.0;
    setPropertyDouble("audio-delay", next);
    showOsdText(QString("Audio delay: %1 ms").arg((int)std::round(next * 1000.0)), 1200);
}

void MpvEngine::adjustSubDelayMs(int deltaMs)
{
    double cur = getPropertyDouble("sub-delay", 0.0);
    double next = cur + (double)deltaMs / 1000.0;
    setPropertyDouble("sub-delay", next);
    showOsdText(QString("Sub delay: %1 ms").arg((int)std::round(next * 1000.0)), 1200);
}

void MpvEngine::adjustSubScale(double delta)
{
    double next = std::clamp(getPropertyDouble("sub-scale", 1.0) + delta, 0.2, 4.0);
    setPropertyDouble("sub-scale", next);
    config_PutFloat(nullptr, "mpv-sub-scale", (float)next);
    showOsdText(QString("Sub scale: %1%").arg((int)std::round(next * 100.0)), 1200);
}

void MpvEngine::adjustSubPos(int delta)
{
    int64_t next = std::clamp(getPropertyInt("sub-pos", 100) + delta, (int64_t)0, (int64_t)150);
    setPropertyInt("sub-pos", next);
    config_PutInt(nullptr, "mpv-sub-pos", next);
    showOsdText(QString("Sub pos: %1").arg(next), 1200);
}

void MpvEngine::setSubFscOffset(bool fscVisible, int fscHeightPx, int screenHeightPx)
{
    if (!m_mpv || m_shuttingDown) return;
    /* Compute DPI-independent lift so subtitles sit cleanly above VLC's floating fullscreen bar.
       Never mutates the user's saved mpv-sub-pos config, and uses strictly async mpv calls (0ms GUI block). */
    int64_t basePos = std::clamp((int64_t)config_GetInt(nullptr, "mpv-sub-pos"), (int64_t)0, (int64_t)150);
    int64_t targetPos = basePos;
    int64_t targetMarginY = 22;

    if (fscVisible && fscHeightPx > 0 && screenHeightPx > 0) {
        double ratio = std::clamp((double)(fscHeightPx + 18) / (double)screenHeightPx, 0.05, 0.25);
        int64_t liftPct = (int64_t)std::ceil(ratio * 100.0);
        targetPos = std::clamp(basePos - liftPct, (int64_t)0, (int64_t)100);
        /* Also bump sub-margin-y for SRT/libass bottom-aligned subtitles when sitting inside black bars */
        targetMarginY = 22 + (int64_t)std::ceil(ratio * 720.0);
    }

    mpv_set_property_async(m_mpv, 0, "sub-margin-y", MPV_FORMAT_INT64, &targetMarginY);
    mpv_set_property_async(m_mpv, 0, "sub-pos", MPV_FORMAT_INT64, &targetPos);
}

void MpvEngine::setAudioDevice(const char *dev)
{
    if (!m_mpv) return;
    mpv_set_property_string(m_mpv, "audio-device", dev ? dev : "auto");
}

QVector<QPair<QString, QString>> MpvEngine::listAudioDevices() const
{
    QVector<QPair<QString, QString>> out;
    if (!m_mpv) return out;
    mpv_node node{};
    if (mpv_get_property(m_mpv, "audio-device-list", MPV_FORMAT_NODE, &node) < 0)
        return out;
    if (node.format == MPV_FORMAT_NODE_ARRAY && node.u.list) {
        for (int i = 0; i < node.u.list->num; i++) {
            const mpv_node &el = node.u.list->values[i];
            if (el.format != MPV_FORMAT_NODE_MAP || !el.u.list) continue;
            QString name, desc;
            for (int j = 0; j < el.u.list->num; j++) {
                const char *k = el.u.list->keys[j];
                const mpv_node &v = el.u.list->values[j];
                if (v.format == MPV_FORMAT_STRING && v.u.string) {
                    if (strcmp(k, "name") == 0) name = QString::fromUtf8(v.u.string);
                    else if (strcmp(k, "description") == 0) desc = QString::fromUtf8(v.u.string);
                }
            }
            if (!name.isEmpty()) out.append({name, desc.isEmpty() ? name : desc});
        }
    }
    mpv_free_node_contents(&node);
    return out;
}

void MpvEngine::takeSnapshot()
{
    if (!m_mpv) return;
    const char *cmd[] = { "screenshot", "subtitles", nullptr };
    mpv_command_async(m_mpv, 0, cmd);
    showOsdText("Screenshot saved");
}

void MpvEngine::setOntop(bool ontop)
{
    if (!m_mpv) return;
    int f = ontop ? 1 : 0;
    mpv_set_property_async(m_mpv, 0, "ontop", MPV_FORMAT_FLAG, &f);
}

input_thread_t *MpvEngine::currentInput()
{
    if (m_state == END_S && !m_currentItem) return nullptr;
    ensureInputCreated();
    return m_input;
}

input_item_t *MpvEngine::currentItem()
{
    QMutexLocker lk(&m_mutex);
    return m_currentItem;
}

playlist_status_t MpvEngine::status() const
{
    switch (m_state.load()) {
        case PLAYING_S:
        case OPENING_S:
            return PLAYLIST_RUNNING;
        case PAUSE_S:
            return PLAYLIST_PAUSED;
        default:
            return PLAYLIST_STOPPED;
    }
}

void MpvEngine::syncInputStateVars()
{
    if (!m_input) return;
    vlc_object_t *in = VLC_OBJECT(m_input);
    vlc_mpv::var_set_internal_int(in, "state", m_state.load());
    vlc_mpv::var_set_internal_int(in, "time", m_timeUs.load());
    vlc_mpv::var_set_internal_int(in, "length", m_lengthUs.load());
    vlc_mpv::var_set_internal_float(in, "position", (float)m_position.load());
    vlc_mpv::var_set_internal_float(in, "rate", (float)m_speed.load());
}

void MpvEngine::postIMEvent(int eventType, input_item_t *item)
{
    if (!m_intf || !QApplication::instance()) return;
    MainInputManager *mim = MainInputManager::getInstance(m_intf);
    if (!mim) return;
    if (eventType == IMEvent::ItemChanged) {
        QApplication::postEvent(mim, new IMEvent((IMEvent::event_types)eventType, item));
        if (mim->getIM())
            QApplication::postEvent(mim->getIM(), new IMEvent((IMEvent::event_types)eventType, item));
    } else if (mim->getIM()) {
        QApplication::postEvent(mim->getIM(), new IMEvent((IMEvent::event_types)eventType, item));
    }
}

void MpvEngine::postPLEvent(int eventType, int itemId, int parentId)
{
    if (!m_intf || !QApplication::instance()) return;
    MainInputManager *mim = MainInputManager::getInstance(m_intf);
    if (mim)
        QApplication::postEvent(mim, new PLEvent((PLEvent::PLEventTypes)eventType, itemId, parentId));
}

static void clear_item_categories(input_item_t *it)
{
    if (!it) return;
    vlc_mutex_lock(&it->lock);
    for (int i = 0; i < it->i_categories; i++) {
        auto *cat = it->pp_categories[i];
        if (cat) {
            for (int j = 0; j < cat->i_infos; j++) {
                if (cat->pp_infos[j]) {
                    free(cat->pp_infos[j]->psz_name);
                    free(cat->pp_infos[j]->psz_value);
                    free(cat->pp_infos[j]);
                }
            }
            free(cat->pp_infos);
            free(cat->psz_name);
            free(cat);
        }
    }
    free(it->pp_categories);
    it->pp_categories = nullptr;
    it->i_categories = 0;
    vlc_mutex_unlock(&it->lock);
}

void MpvEngine::refreshTracks()
{
    if (!m_mpv || !m_input) return;
    mpv_node node{};
    if (mpv_get_property(m_mpv, "track-list", MPV_FORMAT_NODE, &node) < 0)
        return;

    vlc_object_t *in = VLC_OBJECT(m_input);
    vlc_mpv::var_clear_choices_internal(in, "video-es");
    vlc_mpv::var_clear_choices_internal(in, "audio-es");
    vlc_mpv::var_clear_choices_internal(in, "spu-es");

    vlc_mpv::var_add_choice_int_internal(in, "video-es", -1, "Disable");
    vlc_mpv::var_add_choice_int_internal(in, "audio-es", -1, "Disable");
    vlc_mpv::var_add_choice_int_internal(in, "spu-es", -1, "Disable");

    if (m_currentItem)
        clear_item_categories(m_currentItem);

    bool hasVid = false;
    int streamIdx = 0;
    if (node.format == MPV_FORMAT_NODE_ARRAY && node.u.list) {
        for (int i = 0; i < node.u.list->num; i++) {
            const mpv_node &el = node.u.list->values[i];
            if (el.format != MPV_FORMAT_NODE_MAP || !el.u.list) continue;
            QString type, title, lang, codec, decoderDesc, chanLayout;
            int64_t id = -1, demuxW = 0, demuxH = 0, demuxCh = 0, demuxSr = 0;
            double demuxFps = 0.0, demuxBitrate = 0.0;
            bool selected = false, isDefault = false, isForced = false;
            for (int j = 0; j < el.u.list->num; j++) {
                const char *k = el.u.list->keys[j];
                const mpv_node &v = el.u.list->values[j];
                if (strcmp(k, "type") == 0 && v.format == MPV_FORMAT_STRING) type = QString::fromUtf8(v.u.string);
                else if (strcmp(k, "title") == 0 && v.format == MPV_FORMAT_STRING) title = QString::fromUtf8(v.u.string);
                else if (strcmp(k, "lang") == 0 && v.format == MPV_FORMAT_STRING) lang = QString::fromUtf8(v.u.string);
                else if (strcmp(k, "codec") == 0 && v.format == MPV_FORMAT_STRING) codec = QString::fromUtf8(v.u.string);
                else if (strcmp(k, "decoder-desc") == 0 && v.format == MPV_FORMAT_STRING) decoderDesc = QString::fromUtf8(v.u.string);
                else if (strcmp(k, "demux-channels") == 0 && v.format == MPV_FORMAT_STRING) chanLayout = QString::fromUtf8(v.u.string);
                else if (strcmp(k, "id") == 0 && v.format == MPV_FORMAT_INT64) id = v.u.int64;
                else if (strcmp(k, "demux-w") == 0 && v.format == MPV_FORMAT_INT64) demuxW = v.u.int64;
                else if (strcmp(k, "demux-h") == 0 && v.format == MPV_FORMAT_INT64) demuxH = v.u.int64;
                else if (strcmp(k, "demux-channel-count") == 0 && v.format == MPV_FORMAT_INT64) demuxCh = v.u.int64;
                else if (strcmp(k, "demux-samplerate") == 0 && v.format == MPV_FORMAT_INT64) demuxSr = v.u.int64;
                else if (strcmp(k, "demux-fps") == 0 && v.format == MPV_FORMAT_DOUBLE) demuxFps = v.u.double_;
                else if (strcmp(k, "demux-bitrate") == 0 && v.format == MPV_FORMAT_DOUBLE) demuxBitrate = v.u.double_;
                else if (strcmp(k, "selected") == 0 && v.format == MPV_FORMAT_FLAG) selected = (v.u.flag != 0);
                else if (strcmp(k, "default") == 0 && v.format == MPV_FORMAT_FLAG) isDefault = (v.u.flag != 0);
                else if (strcmp(k, "forced") == 0 && v.format == MPV_FORMAT_FLAG) isForced = (v.u.flag != 0);
            }
            if (id < 0) continue;
            QString label = QString("Track %1").arg(id);
            if (!title.isEmpty()) label += " - " + title;
            if (!lang.isEmpty()) label += " [" + lang + "]";
            if (!codec.isEmpty()) label += " (" + codec + ")";
            QByteArray lb = label.toUtf8();
            if (type == "video") {
                hasVid = true;
                vlc_mpv::var_add_choice_int_internal(in, "video-es", id, lb.constData());
                if (selected) vlc_mpv::var_set_internal_int(in, "video-es", id);
            } else if (type == "audio") {
                vlc_mpv::var_add_choice_int_internal(in, "audio-es", id, lb.constData());
                if (selected) vlc_mpv::var_set_internal_int(in, "audio-es", id);
            } else if (type == "sub") {
                vlc_mpv::var_add_choice_int_internal(in, "spu-es", id, lb.constData());
                if (selected) vlc_mpv::var_set_internal_int(in, "spu-es", id);
            }

            if (m_currentItem) {
                QByteArray cat = QString("Stream %1").arg(streamIdx++).toUtf8();
                QString niceType = (type == "video") ? "Video" : (type == "audio") ? "Audio" : (type == "sub") ? "Subtitle" : type;
                input_item_AddInfo(m_currentItem, cat.constData(), "Type", "%s", niceType.toUtf8().constData());
                if (!codec.isEmpty())
                    input_item_AddInfo(m_currentItem, cat.constData(), "Codec", "%s", codec.toUtf8().constData());
                if (!decoderDesc.isEmpty())
                    input_item_AddInfo(m_currentItem, cat.constData(), "Decoder", "%s", decoderDesc.toUtf8().constData());
                if (!title.isEmpty())
                    input_item_AddInfo(m_currentItem, cat.constData(), "Title", "%s", title.toUtf8().constData());
                if (!lang.isEmpty())
                    input_item_AddInfo(m_currentItem, cat.constData(), "Language", "%s", lang.toUtf8().constData());
                if (demuxW > 0 && demuxH > 0)
                    input_item_AddInfo(m_currentItem, cat.constData(), "Video resolution", "%lldx%lld", (long long)demuxW, (long long)demuxH);
                if (demuxFps > 0.0)
                    input_item_AddInfo(m_currentItem, cat.constData(), "Frame rate", "%.3f", demuxFps);
                if (!chanLayout.isEmpty())
                    input_item_AddInfo(m_currentItem, cat.constData(), "Channels", "%s", chanLayout.toUtf8().constData());
                else if (demuxCh > 0)
                    input_item_AddInfo(m_currentItem, cat.constData(), "Channels", "%lld", (long long)demuxCh);
                if (demuxSr > 0)
                    input_item_AddInfo(m_currentItem, cat.constData(), "Sample rate", "%lld Hz", (long long)demuxSr);
                if (demuxBitrate > 0.0)
                    input_item_AddInfo(m_currentItem, cat.constData(), "Bitrate", "%.0f kb/s", demuxBitrate / 1000.0);
                if (isDefault) input_item_AddInfo(m_currentItem, cat.constData(), "Default", "Yes");
                if (isForced) input_item_AddInfo(m_currentItem, cat.constData(), "Forced", "Yes");
                if (selected) input_item_AddInfo(m_currentItem, cat.constData(), "Selected", "Yes");
            }
        }
    }
    mpv_free_node_contents(&node);

    /* Populate live mpv Engine / Playback / Renderer info category */
    if (m_currentItem) {
        MpvLiveStats s = queryLiveStats();
        const char *engCat = "mpv Engine";
        if (!s.fileFormat.isEmpty())
            input_item_AddInfo(m_currentItem, engCat, "Container format", "%s", s.fileFormat.toUtf8().constData());
        int64_t fsz = getPropertyInt("file-size", 0);
        if (fsz > 0)
            input_item_AddInfo(m_currentItem, engCat, "File size", "%.2f MiB", (double)fsz / (1024.0 * 1024.0));
        if (!s.voCurrent.isEmpty())
            input_item_AddInfo(m_currentItem, engCat, "Video output", "%s", s.voCurrent.toUtf8().constData());
        input_item_AddInfo(m_currentItem, engCat, "Hardware decoder", "%s",
                           s.hwdecCurrent.isEmpty() ? "software" : s.hwdecCurrent.toUtf8().constData());
        if (!m_gpu.name.isEmpty())
            input_item_AddInfo(m_currentItem, engCat, "GPU adapter", "%s", m_gpu.name.toUtf8().constData());
        input_item_AddInfo(m_currentItem, engCat, "NVIDIA RTX VSR", "%s", s.vsrActive ? "Active" : "Off");
        input_item_AddInfo(m_currentItem, engCat, "NVIDIA RTX Video HDR", "%s", s.trueHdrActive ? "Active" : "Off");
        if (!s.pixelFormat.isEmpty())
            input_item_AddInfo(m_currentItem, engCat, "Decoded pixel format", "%s", s.pixelFormat.toUtf8().constData());
        if (!s.colorspace.isEmpty())
            input_item_AddInfo(m_currentItem, engCat, "Color space", "%s", s.colorspace.toUtf8().constData());
        if (s.width > 0 && s.height > 0)
            input_item_AddInfo(m_currentItem, engCat, "Video buffer dimensions", "%dx%d", s.width, s.height);
        if (s.displayW > 0 && s.displayH > 0)
            input_item_AddInfo(m_currentItem, engCat, "Display dimensions", "%dx%d", s.displayW, s.displayH);
        if (s.fps > 0.0)
            input_item_AddInfo(m_currentItem, engCat, "Estimated FPS", "%.3f", s.fps);
        if (!s.audioFormat.isEmpty())
            input_item_AddInfo(m_currentItem, engCat, "Audio format", "%s", s.audioFormat.toUtf8().constData());
        QStringList sh = activeGlslShaders();
        input_item_AddInfo(m_currentItem, engCat, "Active GLSL shaders", "%s",
                           sh.isEmpty() ? "None" : sh.join(", ").toUtf8().constData());
    }

    m_hasVideo = hasVid;
    postIMEvent(IMEvent::ItemEsChanged, m_currentItem);
    postIMEvent(IMEvent::InfoChanged, m_currentItem);
    postIMEvent(IMEvent::InterfaceVoutUpdate);
}

void MpvEngine::refreshChapters()
{
    if (!m_mpv || !m_input) return;
    mpv_node node{};
    if (mpv_get_property(m_mpv, "chapter-list", MPV_FORMAT_NODE, &node) < 0)
        return;
    vlc_object_t *in = VLC_OBJECT(m_input);
    vlc_mpv::var_clear_choices_internal(in, "chapter");
    m_chapterCount = 0;
    if (node.format == MPV_FORMAT_NODE_ARRAY && node.u.list) {
        m_chapterCount = node.u.list->num;
        for (int i = 0; i < node.u.list->num; i++) {
            const mpv_node &el = node.u.list->values[i];
            QString title = QString("Chapter %1").arg(i + 1);
            if (el.format == MPV_FORMAT_NODE_MAP && el.u.list) {
                for (int j = 0; j < el.u.list->num; j++) {
                    if (strcmp(el.u.list->keys[j], "title") == 0 &&
                        el.u.list->values[j].format == MPV_FORMAT_STRING &&
                        el.u.list->values[j].u.string &&
                        el.u.list->values[j].u.string[0]) {
                        title = QString::fromUtf8(el.u.list->values[j].u.string);
                    }
                }
            }
            vlc_mpv::var_add_choice_int_internal(in, "chapter", i, title.toUtf8().constData());
        }
    }
    mpv_free_node_contents(&node);
    postIMEvent(IMEvent::ItemTitleChanged, m_currentItem);
}

void MpvEngine::refreshMetadata()
{
    if (!m_mpv || !m_currentItem) return;
    QString mediaTitle = getPropertyString("media-title");
    if (!mediaTitle.isEmpty())
        input_item_SetMeta(m_currentItem, vlc_meta_Title, mediaTitle.toUtf8().constData());

    mpv_node node{};
    if (mpv_get_property(m_mpv, "metadata", MPV_FORMAT_NODE, &node) == 0 &&
        node.format == MPV_FORMAT_NODE_MAP && node.u.list) {
        for (int i = 0; i < node.u.list->num; i++) {
            QString rawKey = QString::fromUtf8(node.u.list->keys[i]);
            QString k = rawKey.toLower();
            const mpv_node &v = node.u.list->values[i];
            if (v.format != MPV_FORMAT_STRING || !v.u.string) continue;
            if (k == "title") input_item_SetTitle(m_currentItem, v.u.string);
            else if (k == "artist" || k == "album_artist") input_item_SetArtist(m_currentItem, v.u.string);
            else if (k == "album") input_item_SetAlbum(m_currentItem, v.u.string);
            else if (k == "genre") input_item_SetGenre(m_currentItem, v.u.string);
            else if (k == "date" || k == "year") input_item_SetDate(m_currentItem, v.u.string);
            else if (k == "comment" || k == "description" || k == "synopsis") input_item_SetDescription(m_currentItem, v.u.string);
            else if (k == "track") input_item_SetTrackNum(m_currentItem, v.u.string);
            else if (k == "tracktotal" || k == "track_total") input_item_SetMeta(m_currentItem, vlc_meta_TrackTotal, v.u.string);
            else if (k == "copyright") input_item_SetCopyright(m_currentItem, v.u.string);
            else if (k == "publisher") input_item_SetMeta(m_currentItem, vlc_meta_Publisher, v.u.string);
            else if (k == "encoder" || k == "encoded_by" || k == "writing_library") input_item_SetMeta(m_currentItem, vlc_meta_EncodedBy, v.u.string);
            else if (k == "language") input_item_SetMeta(m_currentItem, vlc_meta_Language, v.u.string);
            else if (k == "icy-title") input_item_SetMeta(m_currentItem, vlc_meta_NowPlaying, v.u.string);
            else if (k == "disc") input_item_SetMeta(m_currentItem, vlc_meta_DiscNumber, v.u.string);
            else if (m_currentItem->p_meta) {
                vlc_mutex_lock(&m_currentItem->lock);
                vlc_meta_AddExtra(m_currentItem->p_meta, rawKey.toUtf8().constData(), v.u.string);
                vlc_mutex_unlock(&m_currentItem->lock);
            }
        }
        mpv_free_node_contents(&node);
    }
    postIMEvent(IMEvent::MetaChanged, m_currentItem);
}

void MpvEngine::refreshAudioDevices()
{
    auto devs = listAudioDevices();
    vlc_object_t *ao = VLC_OBJECT(m_aout);
    vlc_mpv::var_clear_choices_internal(ao, "audio-device");
    for (const auto &d : devs)
        vlc_mpv::var_add_choice_str_internal(ao, "audio-device", d.first.toUtf8().constData(), d.second.toUtf8().constData());
}

void MpvEngine::updateStats()
{
    if (!m_mpv || !m_currentItem || !m_currentItem->p_stats) return;
    double vbr = 0, abr = 0, fps = 0, pos = 0;
    int64_t dropped = 0, decDropped = 0, fileSize = 0, cacheBytes = 0;
    mpv_get_property(m_mpv, "video-bitrate", MPV_FORMAT_DOUBLE, &vbr);
    mpv_get_property(m_mpv, "audio-bitrate", MPV_FORMAT_DOUBLE, &abr);
    mpv_get_property(m_mpv, "estimated-vf-fps", MPV_FORMAT_DOUBLE, &fps);
    mpv_get_property(m_mpv, "time-pos", MPV_FORMAT_DOUBLE, &pos);
    mpv_get_property(m_mpv, "frame-drop-count", MPV_FORMAT_INT64, &dropped);
    mpv_get_property(m_mpv, "decoder-frame-drop-count", MPV_FORMAT_INT64, &decDropped);
    mpv_get_property(m_mpv, "file-size", MPV_FORMAT_INT64, &fileSize);
    mpv_get_property(m_mpv, "demuxer-cache-state/fw-bytes", MPV_FORMAT_INT64, &cacheBytes);

    int64_t totalRead = fileSize > 0 && m_position.load() > 0.0
        ? (int64_t)((double)fileSize * std::clamp(m_position.load(), 0.0, 1.0))
        : cacheBytes;
    int64_t estFrames = (fps > 0.0 && pos > 0.0) ? (int64_t)(fps * pos) : 0;
    int64_t estAudioBlocks = pos > 0.0 ? (int64_t)(pos * 43.0) : 0;

    auto *st = m_currentItem->p_stats;
    vlc_mutex_lock(&st->lock);
    st->i_read_bytes = totalRead;
    st->i_demux_read_bytes = totalRead + cacheBytes;
    /* InfoPanels multiplies by 8000 to display kb/s */
    st->f_input_bitrate = (float)((vbr + abr) / 8000000.0);
    st->f_demux_bitrate = (float)((vbr + abr) / 8000000.0);
    st->i_demux_corrupted = 0;
    st->i_demux_discontinuity = decDropped;
    st->i_decoded_video = estFrames;
    st->i_displayed_pictures = std::max((int64_t)0, estFrames - dropped);
    st->i_lost_pictures = dropped;
    st->i_decoded_audio = estAudioBlocks;
    st->i_played_abuffers = estAudioBlocks;
    st->i_lost_abuffers = 0;
    vlc_mutex_unlock(&st->lock);
    postIMEvent(IMEvent::StatisticsUpdate, m_currentItem);
}

void MpvEngine::handleEvent(const mpv_event *ev)
{
    switch (ev->event_id) {
        case MPV_EVENT_START_FILE:
            m_state = OPENING_S;
            m_eof = false;
            ensureInputCreated();
            syncInputStateVars();
            vlc_mpv::var_set_internal_addr(VLC_OBJECT(m_playlist), "input-current", m_input);
            postIMEvent(IMEvent::ItemChanged, m_currentItem);
            postIMEvent(IMEvent::ItemStateChanged, m_currentItem);
            break;

        case MPV_EVENT_FILE_LOADED:
            m_state = PLAYING_S;
            syncInputStateVars();
            refreshTracks();
            refreshChapters();
            refreshMetadata();
            vlc_mpv::var_set_internal_addr(VLC_OBJECT(m_playlist), "input-current", m_input);
            postIMEvent(IMEvent::ItemChanged, m_currentItem);
            postIMEvent(IMEvent::ItemStateChanged, m_currentItem);
            postIMEvent(IMEvent::InterfaceVoutUpdate);
            break;

        case MPV_EVENT_END_FILE: {
            saveCurrentResumeTime(true);
            auto *ef = static_cast<const mpv_event_end_file *>(ev->data);
            if (ef && ef->reason == MPV_END_FILE_REASON_ERROR) {
                m_state = ERROR_S;
                syncInputStateVars();
                postIMEvent(IMEvent::ItemStateChanged, m_currentItem);
            } else if (ef && ef->reason == MPV_END_FILE_REASON_EOF) {
                next();
            } else {
                m_state = END_S;
                syncInputStateVars();
                postIMEvent(IMEvent::ItemStateChanged, m_currentItem);
            }
            break;
        }

        case MPV_EVENT_LOG_MESSAGE: {
            auto *msg = static_cast<const mpv_event_log_message *>(ev->data);
            if (msg && msg->text) {
                int lvl = VLC_MSG_DBG;
                if (msg->log_level <= MPV_LOG_LEVEL_ERROR) lvl = VLC_MSG_ERR;
                else if (msg->log_level <= MPV_LOG_LEVEL_WARN) lvl = VLC_MSG_WARN;
                else if (msg->log_level <= MPV_LOG_LEVEL_INFO) lvl = VLC_MSG_INFO;
                vlc_Log(VLC_OBJECT(m_intf), lvl, msg->prefix ? msg->prefix : "mpv", "%s", msg->text);
            }
            break;
        }

        case MPV_EVENT_PROPERTY_CHANGE: {
            auto *prop = static_cast<const mpv_event_property *>(ev->data);
            if (!prop || !prop->name) break;
            if (strcmp(prop->name, "time-pos") == 0 && prop->format == MPV_FORMAT_DOUBLE) {
                double sec = *(double *)prop->data;
                m_timeUs = (int64_t)(sec * 1000000.0);
                int64_t len = m_lengthUs.load();
                m_position = (len > 0) ? std::clamp((double)m_timeUs.load() / (double)len, 0.0, 1.0) : 0.0;
                syncInputStateVars();
                postIMEvent(IMEvent::PositionUpdate);
                {
                    int64_t nowMs = QDateTime::currentMSecsSinceEpoch();
                    static std::atomic<int64_t> s_lastStatsMs{0};
                    if (nowMs - s_lastStatsMs.load() >= 1000) {
                        s_lastStatsMs.store(nowMs);
                        updateStats();
                    }
                }
                if (len > 0) {
                    checkAndPromptResume();
                    saveCurrentResumeTime(false);
                }
            } else if (strcmp(prop->name, "duration") == 0 && prop->format == MPV_FORMAT_DOUBLE) {
                double sec = *(double *)prop->data;
                m_lengthUs = (int64_t)(sec * 1000000.0);
                if (m_currentItem) input_item_SetDuration(m_currentItem, m_lengthUs.load());
                syncInputStateVars();
                postIMEvent(IMEvent::PositionUpdate);
                checkAndPromptResume();
            } else if (strcmp(prop->name, "pause") == 0 && prop->format == MPV_FORMAT_FLAG) {
                bool p = (*(int *)prop->data) != 0;
                if (m_state != END_S) {
                    m_state = p ? PAUSE_S : PLAYING_S;
                    syncInputStateVars();
                    postIMEvent(IMEvent::ItemStateChanged, m_currentItem);
                }
            } else if (strcmp(prop->name, "eof-reached") == 0 && prop->format == MPV_FORMAT_FLAG) {
                bool eof = (*(int *)prop->data) != 0;
                if (eof && !m_eof.exchange(true)) {
                    saveCurrentResumeTime(true);
                    if (m_loopMode == 1) seekTimeUs(0);
                    else next();
                } else if (!eof) {
                    m_eof = false;
                }
            } else if (strcmp(prop->name, "speed") == 0 && prop->format == MPV_FORMAT_DOUBLE) {
                m_speed = *(double *)prop->data;
                syncInputStateVars();
                postIMEvent(IMEvent::ItemRateChanged, m_currentItem);
            } else if (strcmp(prop->name, "volume") == 0 && prop->format == MPV_FORMAT_DOUBLE) {
                float v = (float)(*(double *)prop->data / 100.0);
                m_volume = v;
                vlc_mpv::var_set_internal_float(VLC_OBJECT(m_playlist), "volume", v);
            } else if (strcmp(prop->name, "mute") == 0 && prop->format == MPV_FORMAT_FLAG) {
                bool m = (*(int *)prop->data) != 0;
                m_mute = m;
                vlc_mpv::var_set_internal_bool(VLC_OBJECT(m_playlist), "mute", m);
            } else if (strcmp(prop->name, "media-title") == 0 && prop->format == MPV_FORMAT_STRING) {
                const char *t = *(const char **)prop->data;
                if (t && t[0] && m_currentItem) {
                    input_item_SetName(m_currentItem, t);
                    postIMEvent(IMEvent::MetaChanged, m_currentItem);
                }
            } else if (strcmp(prop->name, "video-params/w") == 0 && prop->format == MPV_FORMAT_INT64) {
                updateAutoVsrForVideoSize((int)(*(int64_t *)prop->data), m_videoH.load());
            } else if (strcmp(prop->name, "video-params/h") == 0 && prop->format == MPV_FORMAT_INT64) {
                updateAutoVsrForVideoSize(m_videoW.load(), (int)(*(int64_t *)prop->data));
            } else if (strcmp(prop->name, "track-list") == 0) {
                refreshTracks();
            } else if (strcmp(prop->name, "chapter-list") == 0) {
                refreshChapters();
            } else if (strcmp(prop->name, "chapter") == 0 && prop->format == MPV_FORMAT_INT64) {
                m_currentChapter = (int)(*(int64_t *)prop->data);
                if (m_input) vlc_mpv::var_set_internal_int(VLC_OBJECT(m_input), "chapter", m_currentChapter);
            } else if (strcmp(prop->name, "metadata") == 0) {
                refreshMetadata();
            } else if (strcmp(prop->name, "audio-device-list") == 0) {
                refreshAudioDevices();
            } else if (strcmp(prop->name, "aid") == 0 && prop->format == MPV_FORMAT_INT64 && m_input) {
                vlc_mpv::var_set_internal_int(VLC_OBJECT(m_input), "audio-es", *(int64_t *)prop->data);
            } else if (strcmp(prop->name, "vid") == 0 && prop->format == MPV_FORMAT_INT64 && m_input) {
                vlc_mpv::var_set_internal_int(VLC_OBJECT(m_input), "video-es", *(int64_t *)prop->data);
            } else if (strcmp(prop->name, "sid") == 0 && prop->format == MPV_FORMAT_INT64 && m_input) {
                vlc_mpv::var_set_internal_int(VLC_OBJECT(m_input), "spu-es", *(int64_t *)prop->data);
            }
            break;
        }

        default:
            break;
    }
}

void MpvEngine::eventLoop()
{
    while (m_running) {
        mpv_handle *mpv = m_mpv;
        if (!mpv) break;
        mpv_event *ev = mpv_wait_event(mpv, 0.25);
        if (!m_running || !m_mpv) break;
        if (!ev || ev->event_id == MPV_EVENT_NONE) continue;
        if (ev->event_id == MPV_EVENT_SHUTDOWN) break;
        handleEvent(ev);
    }
}

/* ==================== Playlist tree helpers ==================== */
static playlist_item_t *findInNodeById(playlist_item_t *node, int id)
{
    if (!node) return nullptr;
    if (node->i_id == id) return node;
    for (int i = 0; i < node->i_children; i++) {
        if (auto *r = findInNodeById(node->pp_children[i], id)) return r;
    }
    return nullptr;
}

static playlist_item_t *findInNodeByInput(playlist_item_t *node, const input_item_t *it)
{
    if (!node || !it) return nullptr;
    if (node->p_input == it) return node;
    for (int i = 0; i < node->i_children; i++) {
        if (auto *r = findInNodeByInput(node->pp_children[i], it)) return r;
    }
    return nullptr;
}

playlist_item_t *MpvEngine::findItemById(int id) { return m_playlist ? findInNodeById(m_playlist->p_root, id) : nullptr; }
playlist_item_t *MpvEngine::findItemByInput(const input_item_t *it) { return m_playlist ? findInNodeByInput(m_playlist->p_root, it) : nullptr; }

playlist_item_t *MpvEngine::addItemNode(input_item_t *item, playlist_item_t *parent, int pos)
{
    if (!parent) parent = m_playlist->p_playing;
    if (!parent) return nullptr;
    auto *node = (playlist_item_t *)calloc(1, sizeof(playlist_item_t));
    node->i_id = nextItemId();
    node->p_input = input_item_Hold(item);
    node->p_parent = parent;
    node->i_children = -1;
    if (parent->i_children < 0) parent->i_children = 0;
    int insertPos = (pos < 0 || pos == PLAYLIST_END || pos > parent->i_children) ? parent->i_children : pos;
    parent->pp_children = (playlist_item_t **)realloc(parent->pp_children, (parent->i_children + 1) * sizeof(playlist_item_t *));
    if (insertPos < parent->i_children) {
        memmove(&parent->pp_children[insertPos + 1], &parent->pp_children[insertPos],
                (parent->i_children - insertPos) * sizeof(playlist_item_t *));
    }
    parent->pp_children[insertPos] = node;
    parent->i_children++;
    if (parent == m_playlist->p_playing) {
        ARRAY_APPEND(m_playlist->items, node);
        ARRAY_APPEND(m_playlist->current, node);
    }
    vlc_mpv::var_set_internal_addr(VLC_OBJECT(m_playlist), "playlist-item-append", node);
    postPLEvent(PLEvent::PLItemAppended, node->i_id, parent->i_id);
    return node;
}

void MpvEngine::removeItemNode(playlist_item_t *item)
{
    if (!item || !item->p_parent) return;
    playlist_item_t *p = item->p_parent;
    int id = item->i_id;
    for (int i = 0; i < p->i_children; i++) {
        if (p->pp_children[i] == item) {
            memmove(&p->pp_children[i], &p->pp_children[i + 1], (p->i_children - i - 1) * sizeof(playlist_item_t *));
            p->i_children--;
            break;
        }
    }
    vlc_mpv::var_set_internal_addr(VLC_OBJECT(m_playlist), "playlist-item-deleted", item);
    postPLEvent(PLEvent::PLItemRemoved, id, p->i_id);
    if (item->p_input) input_item_Release(item->p_input);
    free(item->pp_children);
    free(item);
}

void MpvEngine::syncCurrentIndexFromItem(playlist_item_t *item)
{
    if (!item || !m_playlist || !m_playlist->p_playing) return;
    playlist_item_t *pl = m_playlist->p_playing;
    for (int i = 0; i < pl->i_children; i++) {
        if (pl->pp_children[i] == item) {
            m_playlist->i_current_index = i;
            break;
        }
    }
}

/* ==================== Variable hooks into libmpv ==================== */
namespace vlc_mpv {

bool intercept_var_set(vlc_object_t *obj, const char *name, int type, const vlc_value_t &val)
{
    (void)type;
    MpvEngine *e = engine();
    if (!e || !obj || !name) return false;

    if (strcmp(name, "fullscreen") == 0) {
        if (auto *mi = get_main_intf() ? get_main_intf()->p_sys->p_mi : nullptr) {
            bool fs = val.b_bool;
            QMetaObject::invokeMethod(mi, "setVideoFullScreen", Qt::QueuedConnection, Q_ARG(bool, fs));
        }
        return true;
    }
    if (strcmp(name, "position") == 0) { e->seekPercent((double)val.f_float); return true; }
    if (strcmp(name, "time") == 0)     { e->seekTimeUs(val.i_int); return true; }
    if (strcmp(name, "rate") == 0)     { e->setSpeed((double)val.f_float); return true; }
    if (strcmp(name, "rate-faster") == 0) { e->setSpeed(e->getSpeed() * 1.25); return true; }
    if (strcmp(name, "rate-slower") == 0) { e->setSpeed(e->getSpeed() / 1.25); return true; }
    if (strcmp(name, "rate-normal") == 0) { e->setSpeed(1.0); return true; }
    if (strcmp(name, "rate-faster-fine") == 0) { e->setSpeed(e->getSpeed() + 0.1); return true; }
    if (strcmp(name, "rate-slower-fine") == 0) { e->setSpeed(e->getSpeed() - 0.1); return true; }
    if (strcmp(name, "state") == 0) {
        if (val.i_int == PAUSE_S) e->pause();
        else if (val.i_int == PLAYING_S) e->play();
        return true;
    }
    if (strcmp(name, "video-es") == 0) { e->setVideoTrack(val.i_int); return true; }
    if (strcmp(name, "audio-es") == 0) { e->setAudioTrack(val.i_int); return true; }
    if (strcmp(name, "spu-es") == 0)   { e->setSubtitleTrack(val.i_int); return true; }
    if (strcmp(name, "chapter") == 0)  { e->setPropertyInt("chapter", val.i_int); return true; }
    if (strcmp(name, "next-chapter") == 0) { e->nextChapter(); return true; }
    if (strcmp(name, "prev-chapter") == 0) { e->prevChapter(); return true; }
    if (strcmp(name, "audio-delay") == 0) { e->setAudioDelayUs(val.i_int); return true; }
    if (strcmp(name, "spu-delay") == 0)   { e->setSubDelayUs(val.i_int); return true; }
    if (strcmp(name, "sub-fps") == 0)     { e->setPropertyDouble("sub-speed", val.f_float > 0 ? (25.0 / val.f_float) : 1.0); return true; }
    if (strcmp(name, "aspect-ratio") == 0) { e->setAspectRatio(val.psz_string); return true; }
    if (strcmp(name, "crop") == 0)         { e->setCrop(val.psz_string); return true; }
    if (strcmp(name, "crop-top") == 0)     { e->setPixelCrop((int)val.i_int, (int)var_GetInteger(obj, "crop-bottom"), (int)var_GetInteger(obj, "crop-left"), (int)var_GetInteger(obj, "crop-right")); return true; }
    if (strcmp(name, "crop-bottom") == 0)  { e->setPixelCrop((int)var_GetInteger(obj, "crop-top"), (int)val.i_int, (int)var_GetInteger(obj, "crop-left"), (int)var_GetInteger(obj, "crop-right")); return true; }
    if (strcmp(name, "crop-left") == 0)    { e->setPixelCrop((int)var_GetInteger(obj, "crop-top"), (int)var_GetInteger(obj, "crop-bottom"), (int)val.i_int, (int)var_GetInteger(obj, "crop-right")); return true; }
    if (strcmp(name, "crop-right") == 0)   { e->setPixelCrop((int)var_GetInteger(obj, "crop-top"), (int)var_GetInteger(obj, "crop-bottom"), (int)var_GetInteger(obj, "crop-left"), (int)val.i_int); return true; }
    if (strcmp(name, "zoom") == 0)         { e->setZoom((double)val.f_float); return true; }
    if (strcmp(name, "autoscale") == 0)    { e->setPropertyString("video-unscaled", val.b_bool ? "no" : "yes"); return true; }
    if (strcmp(name, "deinterlace") == 0)  { e->setDeinterlace((int)val.i_int, nullptr); return true; }
    if (strcmp(name, "video-on-top") == 0) { e->setOntop(val.b_bool); return true; }
    if (strcmp(name, "brightness") == 0)   { e->setPropertyDouble("brightness", (val.f_float - 1.0) * 100.0); return true; }
    if (strcmp(name, "contrast") == 0)     { e->setPropertyDouble("contrast", (val.f_float - 1.0) * 100.0); return true; }
    if (strcmp(name, "hue") == 0)          { e->setPropertyDouble("hue", val.f_float / 1.8); return true; }
    if (strcmp(name, "saturation") == 0)   { e->setPropertyDouble("saturation", (val.f_float - 1.0) * 100.0); return true; }
    if (strcmp(name, "gamma") == 0)        { e->setPropertyDouble("gamma", (val.f_float - 1.0) * 50.0); return true; }
    if (strcmp(name, "sharpen-sigma") == 0){ e->setPropertyDouble("sharpen", (double)val.f_float); return true; }
    if (strcmp(name, "transform-type") == 0 && val.psz_string) {
        QString t = QString::fromUtf8(val.psz_string);
        if (t == "90" || t == "180" || t == "270") e->setRotation(t.toInt());
        else if (t == "hflip") e->setFlipH(true);
        else if (t == "vflip") e->setFlipV(true);
        return true;
    }
    if (strcmp(name, "loop") == 0)         { e->setLoopMode(val.b_bool ? 2 : 0); return true; }
    if (strcmp(name, "repeat") == 0)       { e->setLoopMode(val.b_bool ? 1 : 0); return true; }
    if (strcmp(name, "random") == 0)       { e->setRandom(val.b_bool); return true; }
    if (strcmp(name, "audio-device") == 0) { e->setAudioDevice(val.psz_string); return true; }
    if (strcmp(name, "stereo-mode") == 0) {
        if (val.i_int == AOUT_VAR_CHAN_STEREO) e->setPropertyString("audio-channels", "stereo");
        else e->setPropertyString("audio-channels", "auto");
        return true;
    }
    if (strcmp(name, "frame-next") == 0)   { e->frameStep(); return true; }
    if (strcmp(name, "video-snapshot") == 0) { e->takeSnapshot(); return true; }
    if (strcmp(name, "audio-filter") == 0 && val.psz_string) {
        QString af = QString::fromUtf8(val.psz_string);
        bool eqOn = af.contains("equalizer");
        double preamp = (double)config_GetFloat(obj, "equalizer-preamp");
        char *bands = config_GetPsz(obj, "equalizer-bands");
        e->setEqualizer(eqOn, preamp, QString::fromUtf8(bands ? bands : "0 0 0 0 0 0 0 0 0 0"));
        e->setLoudnorm(af.contains("normvol"));
        free(bands);
        return true;
    }
    if (strcmp(name, "equalizer-preamp") == 0 || strcmp(name, "equalizer-bands") == 0 || strcmp(name, "equalizer-preset") == 0) {
        double preamp = (double)config_GetFloat(obj, "equalizer-preamp");
        char *bands = config_GetPsz(obj, "equalizer-bands");
        bool eqOn = config_GetInt(obj, "equalizer-enable") != 0;
        e->setEqualizer(eqOn, preamp, QString::fromUtf8(bands ? bands : "0 0 0 0 0 0 0 0 0 0"));
        free(bands);
        return true;
    }
    return false;
}

bool intercept_var_get(vlc_object_t *, const char *name, int type, vlc_value_t *val)
{
    MpvEngine *e = engine();
    if (!e || !name || !val) return false;
    if (strcmp(name, "time") == 0 && (type & VLC_VAR_TYPE) == VLC_VAR_INTEGER) { val->i_int = e->timeUs(); return true; }
    if (strcmp(name, "length") == 0 && (type & VLC_VAR_TYPE) == VLC_VAR_INTEGER) { val->i_int = e->lengthUs(); return true; }
    if (strcmp(name, "position") == 0 && (type & VLC_VAR_TYPE) == VLC_VAR_FLOAT) { val->f_float = (float)e->position01(); return true; }
    if (strcmp(name, "state") == 0 && (type & VLC_VAR_TYPE) == VLC_VAR_INTEGER) { val->i_int = e->state(); return true; }
    if (strcmp(name, "rate") == 0 && (type & VLC_VAR_TYPE) == VLC_VAR_FLOAT) { val->f_float = (float)e->getSpeed(); return true; }
    if (strcmp(name, "volume") == 0 && (type & VLC_VAR_TYPE) == VLC_VAR_FLOAT) { val->f_float = e->getVolume(); return true; }
    if (strcmp(name, "mute") == 0 && (type & VLC_VAR_TYPE) == VLC_VAR_BOOL) { val->b_bool = e->getMute(); return true; }
    return false;
}

} // namespace vlc_mpv

/* ==================== C API forwarding to MpvEngine ==================== */
extern "C" {

void playlist_Lock(playlist_t *) { if (auto *e = vlc_mpv::engine()) e->m_mutex.lock(); }
void playlist_Unlock(playlist_t *) { if (auto *e = vlc_mpv::engine()) e->m_mutex.unlock(); }
void playlist_Play(playlist_t *) { if (auto *e = vlc_mpv::engine()) e->play(); }
void playlist_Pause(playlist_t *) { if (auto *e = vlc_mpv::engine()) e->pause(); }
void playlist_TogglePause(playlist_t *) { if (auto *e = vlc_mpv::engine()) e->togglePause(); }
void playlist_Stop(playlist_t *) { if (auto *e = vlc_mpv::engine()) e->stop(); }
void playlist_Prev(playlist_t *) { if (auto *e = vlc_mpv::engine()) e->prev(); }
void playlist_Next(playlist_t *) { if (auto *e = vlc_mpv::engine()) e->next(); }
void playlist_Skip(playlist_t *, int skips)
{
    if (auto *e = vlc_mpv::engine()) {
        if (skips > 0) e->next();
        else if (skips < 0) e->prev();
    }
}

int playlist_Control(playlist_t *pl, int query, bool b_locked, ...)
{
    auto *e = vlc_mpv::engine();
    if (!e) return VLC_EGENERIC;
    va_list ap;
    va_start(ap, b_locked);
    switch (query) {
        case PLAYLIST_PLAY: e->play(); break;
        case PLAYLIST_TOGGLE_PAUSE: e->togglePause(); break;
        case PLAYLIST_PAUSE: e->pause(); break;
        case PLAYLIST_STOP: e->stop(); break;
        case PLAYLIST_NEXT: e->next(); break;
        case PLAYLIST_PREV: e->prev(); break;
        case PLAYLIST_RESUME: e->play(); break;
        case PLAYLIST_SKIP: {
            int n = va_arg(ap, int);
            if (n > 0) e->next(); else if (n < 0) e->prev();
            break;
        }
        case PLAYLIST_VIEWPLAY: {
            va_arg(ap, playlist_item_t *);
            playlist_item_t *it = va_arg(ap, playlist_item_t *);
            if (it && it->p_input) {
                e->syncCurrentIndexFromItem(it);
                e->setCurrentItem(it->p_input);
                e->loadFile(it->p_input->psz_uri, false, true);
            }
            break;
        }
        default: break;
    }
    va_end(ap);
    (void)pl;
    return VLC_SUCCESS;
}

int playlist_Status(playlist_t *) { auto *e = vlc_mpv::engine(); return e ? e->status() : PLAYLIST_STOPPED; }
bool playlist_IsEmpty(playlist_t *pl) { return !pl || !pl->p_playing || pl->p_playing->i_children <= 0; }

input_thread_t *playlist_CurrentInput(playlist_t *)
{
    auto *e = vlc_mpv::engine();
    if (!e) return nullptr;
    input_thread_t *in = e->currentInput();
    if (in) vlc_object_hold(in);
    return in;
}

input_item_t *playlist_CurrentInputItem(playlist_t *)
{
    auto *e = vlc_mpv::engine();
    if (!e) return nullptr;
    input_item_t *it = e->currentItem();
    return it ? input_item_Hold(it) : nullptr;
}

playlist_item_t *playlist_CurrentPlayingItem(playlist_t *pl)
{
    if (!pl || !pl->p_playing || pl->p_playing->i_children <= 0) return nullptr;
    if (pl->i_current_index < 0 || pl->i_current_index >= pl->p_playing->i_children) return nullptr;
    return pl->p_playing->pp_children[pl->i_current_index];
}

int playlist_CurrentSize(playlist_t *pl)
{
    return (pl && pl->p_playing && pl->p_playing->i_children > 0) ? pl->p_playing->i_children : 0;
}

float playlist_VolumeGet(playlist_t *) { auto *e = vlc_mpv::engine(); return e ? e->getVolume() : 1.0f; }
int playlist_VolumeSet(playlist_t *, float vol) { if (auto *e = vlc_mpv::engine()) e->setVolume(vol); return VLC_SUCCESS; }
int playlist_VolumeUp(playlist_t *, int steps, float *volp)
{
    auto *e = vlc_mpv::engine();
    if (!e) return VLC_EGENERIC;
    float maxVol = std::clamp((float)config_GetInt(nullptr, "qt-max-volume") / 100.0f, 1.0f, 3.0f);
    float nv = std::clamp(e->getVolume() + steps * 0.05f, 0.0f, maxVol);
    e->setVolume(nv);
    if (volp) *volp = nv;
    return VLC_SUCCESS;
}
int playlist_MuteGet(playlist_t *) { auto *e = vlc_mpv::engine(); return e ? (e->getMute() ? 1 : 0) : 0; }
int playlist_MuteSet(playlist_t *, bool mute) { if (auto *e = vlc_mpv::engine()) e->setMute(mute); return VLC_SUCCESS; }

audio_output_t *playlist_GetAout(playlist_t *)
{
    auto *e = vlc_mpv::engine();
    if (!e || !e->currentAout()) return nullptr;
    return (audio_output_t *)vlc_object_hold(e->currentAout());
}

void playlist_EnableAudioFilter(playlist_t *, const char *name, bool enable) { aout_EnableFilter(nullptr, name, enable); }
playlist_item_t *playlist_ItemGetById(playlist_t *, int id) { auto *e = vlc_mpv::engine(); return e ? e->findItemById(id) : nullptr; }
playlist_item_t *playlist_ItemGetByInput(playlist_t *, const input_item_t *it) { auto *e = vlc_mpv::engine(); return e ? e->findItemByInput(it) : nullptr; }

int playlist_Add(playlist_t *pl, const char *uri, bool playNow)
{
    return playlist_AddExt(pl, uri, nullptr, playNow, 0, nullptr, 0, true);
}

int playlist_AddExt(playlist_t *pl, const char *uri, const char *name, bool playNow, int i_options, const char *const *opts, unsigned flags, bool)
{
    auto *e = vlc_mpv::engine();
    if (!e || !uri || !uri[0]) return VLC_EGENERIC;
    input_item_t *it = input_item_New(uri, name);
    if (i_options > 0 && opts) input_item_AddOptions(it, i_options, opts, flags);
    playlist_item_t *node = e->addItemNode(it, pl->p_playing, PLAYLIST_END);
    if (playNow && node) {
        e->syncCurrentIndexFromItem(node);
        e->setCurrentItem(it);
        e->loadFile(uri, false, true);
    }
    input_item_Release(it);
    return VLC_SUCCESS;
}

int playlist_AddInput(playlist_t *pl, input_item_t *it, bool playNow, bool)
{
    auto *e = vlc_mpv::engine();
    if (!e || !it) return VLC_EGENERIC;
    playlist_item_t *node = e->addItemNode(it, pl->p_playing, PLAYLIST_END);
    if (playNow && node) {
        e->syncCurrentIndexFromItem(node);
        e->setCurrentItem(it);
        e->loadFile(it->psz_uri, false, true);
    }
    return VLC_SUCCESS;
}

playlist_item_t *playlist_NodeAddInput(playlist_t *, input_item_t *it, playlist_item_t *parent, int mode, int pos)
{
    auto *e = vlc_mpv::engine();
    if (!e || !it) return nullptr;
    playlist_item_t *node = e->addItemNode(it, parent, pos);
    if ((mode & PLAYLIST_GO) && node) {
        e->syncCurrentIndexFromItem(node);
        e->setCurrentItem(it);
        e->loadFile(it->psz_uri, false, true);
    }
    return node;
}

int playlist_NodeAddCopy(playlist_t *pl, playlist_item_t *item, playlist_item_t *parent, int pos)
{
    if (!item || !item->p_input) return pos;
    input_item_t *cp = input_item_Copy(item->p_input);
    playlist_NodeAddInput(pl, cp, parent, PLAYLIST_APPEND, pos);
    input_item_Release(cp);
    return (pos == PLAYLIST_END) ? PLAYLIST_END : (pos + 1);
}

playlist_item_t *playlist_NodeCreate(playlist_t *, const char *name, playlist_item_t *parent, int pos, int flags)
{
    auto *e = vlc_mpv::engine();
    if (!e) return nullptr;
    input_item_t *it = input_item_NewExt("", name ? name : "Folder", -1, ITEM_TYPE_NODE, ITEM_LOCAL);
    playlist_item_t *node = e->addItemNode(it, parent, pos);
    if (node) { node->i_children = 0; node->i_flags = (uint8_t)flags; }
    input_item_Release(it);
    return node;
}

int playlist_NodeDelete(playlist_t *, playlist_item_t *item) { if (auto *e = vlc_mpv::engine()) e->removeItemNode(item); return VLC_SUCCESS; }
int playlist_DeleteFromInput(playlist_t *, input_item_t *it, bool)
{
    auto *e = vlc_mpv::engine();
    if (!e) return VLC_EGENERIC;
    if (auto *node = e->findItemByInput(it)) e->removeItemNode(node);
    return VLC_SUCCESS;
}
int playlist_TreeMove(playlist_t *, playlist_item_t *, playlist_item_t *, int) { return VLC_SUCCESS; }
int playlist_TreeMoveMany(playlist_t *, int, playlist_item_t **, playlist_item_t *, int) { return VLC_SUCCESS; }
void playlist_Clear(playlist_t *pl, bool)
{
    auto *e = vlc_mpv::engine();
    if (!e || !pl || !pl->p_playing) return;
    while (pl->p_playing->i_children > 0)
        e->removeItemNode(pl->p_playing->pp_children[pl->p_playing->i_children - 1]);
    pl->i_current_index = -1;
    ARRAY_RESET(pl->items);
    ARRAY_RESET(pl->current);
}
int playlist_RecursiveNodeSort(playlist_t *, playlist_item_t *, int, int) { return VLC_SUCCESS; }
int playlist_LiveSearchUpdate(playlist_t *, playlist_item_t *, const char *, bool) { return VLC_SUCCESS; }
int playlist_Export(playlist_t *, const char *, bool, const char *) { return VLC_SUCCESS; }
int playlist_Import(playlist_t *pl, const char *file) { return playlist_Add(pl, file, false); }
int playlist_ViewPlay(playlist_t *, playlist_item_t *, playlist_item_t *item)
{
    auto *e = vlc_mpv::engine();
    if (!e || !item || !item->p_input) return VLC_EGENERIC;
    e->syncCurrentIndexFromItem(item);
    e->setCurrentItem(item->p_input);
    e->loadFile(item->p_input->psz_uri, false, true);
    return VLC_SUCCESS;
}
void playlist_SetCurrentMedia(playlist_t *, playlist_item_t *item)
{
    if (auto *e = vlc_mpv::engine()) {
        e->syncCurrentIndexFromItem(item);
        if (item) e->setCurrentItem(item->p_input);
    }
}

int playlist_ServicesDiscoveryAdd(playlist_t *, const char *) { return VLC_SUCCESS; }
int playlist_ServicesDiscoveryRemove(playlist_t *, const char *) { return VLC_SUCCESS; }
bool playlist_IsServicesDiscoveryLoaded(playlist_t *, const char *) { return false; }
int playlist_ServicesDiscoveryControl(playlist_t *, const char *, int, ...) { return VLC_EGENERIC; }

input_item_t *input_GetItem(input_thread_t *) { auto *e = vlc_mpv::engine(); return e ? e->currentItem() : nullptr; }

int input_Control(input_thread_t *, int query, ...)
{
    auto *e = vlc_mpv::engine();
    if (!e) return VLC_EGENERIC;
    va_list ap;
    va_start(ap, query);
    int ret = VLC_SUCCESS;
    switch (query) {
        case INPUT_GET_POSITION: *va_arg(ap, double *) = e->position01(); break;
        case INPUT_SET_POSITION: e->seekPercent(va_arg(ap, double)); break;
        case INPUT_GET_LENGTH:   *va_arg(ap, int64_t *) = e->lengthUs(); break;
        case INPUT_GET_TIME:     *va_arg(ap, int64_t *) = e->timeUs(); break;
        case INPUT_SET_TIME:     e->seekTimeUs(va_arg(ap, int64_t)); break;
        case INPUT_GET_STATE:    *va_arg(ap, int *) = e->state(); break;
        case INPUT_GET_RATE:     *va_arg(ap, int *) = (int)(e->getSpeed() * INPUT_RATE_DEFAULT); break;
        case INPUT_SET_RATE:     e->setSpeed((double)va_arg(ap, int) / INPUT_RATE_DEFAULT); break;
        case INPUT_GET_CAPABILITIES:
            *va_arg(ap, int *) = INPUT_CAPABILITIES_SEEKABLE | INPUT_CAPABILITIES_PAUSEABLE | INPUT_CAPABILITIES_CHANGE_RATE | INPUT_CAPABILITIES_REWINDABLE;
            break;
        case INPUT_GET_AOUT:
            *va_arg(ap, audio_output_t **) = e->currentAout() ? (audio_output_t *)vlc_object_hold(e->currentAout()) : nullptr;
            break;
        case INPUT_GET_VOUTS: {
            vout_thread_t ***pp = va_arg(ap, vout_thread_t ***);
            size_t *n = va_arg(ap, size_t *);
            if (e->currentVout()) {
                *pp = (vout_thread_t **)malloc(sizeof(vout_thread_t *));
                (*pp)[0] = (vout_thread_t *)vlc_object_hold(e->currentVout());
                *n = 1;
            } else {
                *pp = nullptr;
                *n = 0;
            }
            break;
        }
        case INPUT_ADD_SUBTITLE:
        case INPUT_ADD_SLAVE: {
            if (query == INPUT_ADD_SLAVE) va_arg(ap, int);
            const char *uri = va_arg(ap, const char *);
            e->addSubtitleFile(uri);
            break;
        }
        default: ret = VLC_EGENERIC; break;
    }
    va_end(ap);
    return ret;
}

vout_thread_t *input_GetVout(input_thread_t *)
{
    auto *e = vlc_mpv::engine();
    return (e && e->currentVout()) ? (vout_thread_t *)vlc_object_hold(e->currentVout()) : nullptr;
}
audio_output_t *input_GetAout(input_thread_t *)
{
    auto *e = vlc_mpv::engine();
    return (e && e->currentAout()) ? (audio_output_t *)vlc_object_hold(e->currentAout()) : nullptr;
}
int input_GetEsObjects(input_thread_t *, int, vlc_object_t **d, vout_thread_t **v, audio_output_t **a)
{
    if (d) *d = nullptr;
    if (v) *v = nullptr;
    if (a) *a = nullptr;
    return VLC_EGENERIC;
}
int input_AddSlave(input_thread_t *, enum input_slave_type_e type, const char *uri, bool, bool, bool)
{
    auto *e = vlc_mpv::engine();
    if (!e || !uri) return VLC_EGENERIC;
    if (type == SLAVE_TYPE_SPU) e->addSubtitleFile(uri);
    return VLC_SUCCESS;
}

char *aout_DeviceGet(audio_output_t *) { return strdup("auto"); }
int aout_DeviceSet(audio_output_t *, const char *id) { if (auto *e = vlc_mpv::engine()) e->setAudioDevice(id); return 0; }
int aout_DevicesList(audio_output_t *, char ***ids, char ***names)
{
    auto *e = vlc_mpv::engine();
    if (!e) return -1;
    auto devs = e->listAudioDevices();
    *ids = (char **)calloc(devs.size(), sizeof(char *));
    *names = (char **)calloc(devs.size(), sizeof(char *));
    for (int i = 0; i < devs.size(); i++) {
        (*ids)[i] = strdup(devs[i].first.toUtf8().constData());
        (*names)[i] = strdup(devs[i].second.toUtf8().constData());
    }
    return devs.size();
}
float aout_VolumeGet(audio_output_t *) { auto *e = vlc_mpv::engine(); return e ? e->getVolume() : 1.0f; }
int aout_VolumeSet(audio_output_t *, float v) { if (auto *e = vlc_mpv::engine()) e->setVolume(v); return 0; }
int aout_MuteGet(audio_output_t *) { auto *e = vlc_mpv::engine(); return e ? (e->getMute() ? 1 : 0) : 0; }
int aout_MuteSet(audio_output_t *, bool m) { if (auto *e = vlc_mpv::engine()) e->setMute(m); return 0; }
void aout_EnableFilter(audio_output_t *, const char *name, bool enable)
{
    auto *e = vlc_mpv::engine();
    if (!e || !name) return;
    if (strcmp(name, "equalizer") == 0) {
        double preamp = (double)config_GetFloat(nullptr, "equalizer-preamp");
        char *bands = config_GetPsz(nullptr, "equalizer-bands");
        e->setEqualizer(enable, preamp, QString::fromUtf8(bands ? bands : "0 0 0 0 0 0 0 0 0 0"));
        free(bands);
    }
}

void vout_OSDMessage(vout_thread_t *, int, const char *fmt, ...)
{
    auto *e = vlc_mpv::engine();
    if (!e || !fmt) return;
    char buf[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    e->showOsdText(QString::fromUtf8(buf));
}
void vout_EnableFilter(vout_thread_t *, const char *, bool, bool) {}
int vout_GetSnapshot(vout_thread_t *, void **, void **, void *, const char *, mtime_t)
{
    if (auto *e = vlc_mpv::engine()) e->takeSnapshot();
    return VLC_SUCCESS;
}

void vout_window_ReportSize(vout_window_t *, unsigned, unsigned) {}
void vout_window_ReportClose(vout_window_t *) {}
void vout_window_ReportMouseMoved(vout_window_t *, int, int) {}
void vout_window_ReportMousePressed(vout_window_t *, int) {}
void vout_window_ReportMouseReleased(vout_window_t *, int) {}
void vout_window_ReportMouseDoubleClick(vout_window_t *, int) {}

} // extern "C"
