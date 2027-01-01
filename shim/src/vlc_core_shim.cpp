#include "mpv_engine.hpp"

#include <vlc_common.h>
#include <vlc_variables.h>
#include <vlc_configuration.h>
#include <vlc_config_cat.h>
#include <vlc_modules.h>
#include <vlc_url.h>
#include <vlc_charset.h>
#include <vlc_strings.h>
#include <vlc_actions.h>
#include <vlc_dialog.h>
#include <vlc_interface.h>

#include <QCoreApplication>
#include <QMetaObject>
#include <QDir>
#include <QStandardPaths>
#include <QSettings>
#include <QUrl>
#include <QMutex>
#include <QMutexLocker>
#include <QHash>
#include <QVector>
#include <QByteArray>
#include <QString>
#include <QDateTime>

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <mutex>

namespace {

struct VarChoice {
    vlc_value_t val;
    QByteArray text;
};

struct VarCallback {
    vlc_callback_t cb;
    void *data;
};

struct VarListCallback {
    vlc_list_callback_t cb;
    void *data;
};

struct VarEntry {
    int type = 0;
    vlc_value_t val{};
    vlc_value_t min{};
    vlc_value_t max{};
    vlc_value_t step{};
    bool hasMin = false, hasMax = false, hasStep = false;
    QByteArray strStorage;
    QByteArray text;
    QVector<VarChoice> choices;
    QVector<QByteArray> choiceStrings;
    QVector<VarCallback> callbacks;
    QVector<VarListCallback> listCallbacks;

    void setString(const char *s) {
        strStorage = s ? QByteArray(s) : QByteArray();
        val.psz_string = strStorage.data();
    }
};

struct ObjState {
    std::atomic<int> refs{1};
    QHash<QByteArray, VarEntry> vars;
};

QRecursiveMutex g_objMutex;
QHash<vlc_object_t *, ObjState *> g_objects;

QMutex g_logMutex;
vlc_log_cb g_logCb = nullptr;
void *g_logOpaque = nullptr;

QMutex g_cfgMutex;
QSettings *g_settings = nullptr;
QHash<QByteArray, module_config_t *> g_configItems;

intf_thread_t *g_mainIntf = nullptr;
MpvEngine *g_engine = nullptr;

static void init_default_config()
{
    auto addBool = [](const char *name, bool def, const char *text) {
        auto *c = (module_config_t *)calloc(1, sizeof(module_config_t));
        c->i_type = CONFIG_ITEM_BOOL;
        c->psz_name = strdup(name);
        c->psz_text = strdup(text ? text : name);
        c->psz_longtext = strdup("");
        c->orig.i = def ? 1 : 0;
        c->value.i = def ? 1 : 0;
        g_configItems.insert(name, c);
    };
    auto addInt = [](const char *name, int64_t def, int64_t mn, int64_t mx, const char *text) {
        auto *c = (module_config_t *)calloc(1, sizeof(module_config_t));
        c->i_type = CONFIG_ITEM_INTEGER;
        c->psz_name = strdup(name);
        c->psz_text = strdup(text ? text : name);
        c->psz_longtext = strdup("");
        c->orig.i = def;
        c->value.i = def;
        c->min.i = mn;
        c->max.i = mx;
        g_configItems.insert(name, c);
    };
    auto addFloat = [](const char *name, float def, float mn, float mx, const char *text) {
        auto *c = (module_config_t *)calloc(1, sizeof(module_config_t));
        c->i_type = CONFIG_ITEM_FLOAT;
        c->psz_name = strdup(name);
        c->psz_text = strdup(text ? text : name);
        c->psz_longtext = strdup("");
        c->orig.f = def;
        c->value.f = def;
        c->min.f = mn;
        c->max.f = mx;
        g_configItems.insert(name, c);
    };
    auto addStr = [](const char *name, const char *def, const char *text) {
        auto *c = (module_config_t *)calloc(1, sizeof(module_config_t));
        c->i_type = CONFIG_ITEM_STRING;
        c->psz_name = strdup(name);
        c->psz_text = strdup(text ? text : name);
        c->psz_longtext = strdup("");
        c->orig.psz = strdup(def ? def : "");
        c->value.psz = strdup(def ? def : "");
        g_configItems.insert(name, c);
    };

    /* Interface defaults matching VLC 3.0.x */
    addBool("qt-video-autoresize", true, "Resize interface to the native video size");
    addBool("qt-name-in-title", true, "Show playing item name in window title");
    addBool("qt-system-tray", true, "Systray icon");
    addBool("qt-start-minimized", false, "Start minimized");
    addBool("qt-fs-controller", true, "Show a controller in fullscreen mode");
    addBool("qt-embedded-open", false, "Embed file browser in open dialog");
    addBool("qt-minimal-view", false, "Minimal view");
    addBool("qt-bgcone", true, "Display background cone or art");
    addBool("qt-bgcone-expands", false, "Expanding background cone or art");
    addBool("qt-disable-volume-keys", false, "Ignore keyboard volume buttons");
    addBool("qt-pause-minimized", false, "Pause when minimized");
    addBool("qt-icon-change", true, "Allow automatic icon changes");
    addBool("qt-recentplay", true, "Save recently played items");
    addBool("qt-error-dialogs", true, "Show error dialogs");
    addBool("qt-dark-palette", false, "Enable Dark Mode");
    addBool("qt-advanced-pref", false, "Show advanced preferences");
    addBool("qt-autoload-extensions", false, "Load extensions on startup");
    addBool("qt-privacy-ask", false, "Ask for network policy at start");
    addBool("qt-updates-notif", false, "Check for updates");
    addInt("qt-updates-days", 14, 0, 180, "Days between update checks");
    addInt("qt-notification", 1, 0, 2, "Notification on track change");
    addInt("qt-fs-sensitivity", 3, 0, 4000, "Fullscreen controller mouse sensitivity");
    addInt("qt-fullscreen-screennumber", -1, -1, 16, "Fullscreen screen");
    addInt("qt-auto-raise", 1, 0, 3, "When to raise the interface");
    addInt("qt-continue", 1, 0, 2, "Continue playback?");
    addInt("qt-max-volume", 125, 60, 300, "Maximum volume displayed");
    addFloat("qt-opacity", 1.0f, 0.1f, 1.0f, "Windows opacity");
    addFloat("qt-fs-opacity", 0.8f, 0.1f, 1.0f, "Fullscreen controller opacity");
    addStr("qt-slider-colours", "255;255;255;20;226;20;255;176;15;235;30;20", "Volume slider colors");
    addStr("qt-recentplay-filter", "", "Recent filter");

    /* Playback / Video / Audio / Subtitles */
    addBool("embedded-video", true, "Embedded video");
    addBool("fullscreen", false, "Fullscreen video output");
    addBool("video-on-top", false, "Always on top");
    addBool("mouse-events", true, "Mouse events");
    addBool("video-wallpaper", false, "Wallpaper mode");
    addBool("autoscale", true, "Video Auto Scaling");
    addBool("volume-save", true, "Remember audio volume");
    addBool("audio-replay-gain-mode", false, "Replay gain mode");
    addBool("loop", false, "Repeat all");
    addBool("repeat", false, "Repeat one");
    addBool("random", false, "Random");
    addBool("play-and-exit", false, "Play and exit");
    addBool("play-and-stop", false, "Play and stop");
    addBool("play-and-pause", false, "Play and pause");
    addBool("start-paused", false, "Start paused");
    addBool("metadata-network-access", false, "Allow metadata network access");
    addBool("one-instance", false, "Allow only one instance");
    addBool("one-instance-when-started-from-file", true, "Only one instance from file");
    addBool("playlist-enqueue", false, "Enqueue items");
    addBool("playlist-autostart", true, "Auto start");
    addBool("equalizer-enable", false, "Equalizer enabled");
    addBool("equalizer-2pass", false, "Equalizer 2-pass");
    addBool("snapshot-preview", false, "Display snapshot preview");
    addBool("snapshot-sequential", false, "Sequential numbering");
    addBool("spu", true, "Enable sub-pictures");
    addBool("osd", true, "Enable On Screen Display");
    addBool("video-title-show", true, "Show media title on video");
    addBool("deinterlace-auto", true, "Auto deinterlace");
    addBool("skip-frames", true, "Skip frames");
    addBool("drop-late-frames", true, "Drop late frames");
    addInt("deinterlace", 0, -1, 1, "Deinterlace");
    addInt("verbose", 0, -1, 3, "Verbosity");
    addInt("gain", 1, 0, 8, "Audio gain");
    addInt("file-caching", 300, 0, 60000, "File caching (ms)");
    addInt("network-caching", 1000, 0, 60000, "Network caching (ms)");
    addInt("short-jump-size", 10, 1, 3600, "Short jump length");
    addInt("medium-jump-size", 60, 1, 3600, "Medium jump length");
    addInt("long-jump-size", 300, 1, 3600, "Long jump length");
    addInt("extrashort-jump-size", 3, 1, 3600, "Extra short jump length");
    addInt("sub-text-scale", 100, 10, 500, "Subtitles text scaling factor");
    addInt("freetype-rel-fontsize", 16, 1, 100, "Subtitle font size");
    addInt("freetype-color", 16777215, 0, 16777215, "Subtitle text color");
    addInt("freetype-outline-thickness", 4, 0, 10, "Outline thickness");
    addInt("freetype-background-opacity", 0, 0, 255, "Background opacity");
    addFloat("equalizer-preamp", 0.0f, -20.0f, 20.0f, "Equalizer preamp");
    addFloat("brightness", 1.0f, 0.0f, 2.0f, "Brightness");
    addFloat("contrast", 1.0f, 0.0f, 2.0f, "Contrast");
    addFloat("hue", 0.0f, -180.0f, 180.0f, "Hue");
    addFloat("saturation", 1.0f, 0.0f, 3.0f, "Saturation");
    addFloat("gamma", 1.0f, 0.01f, 10.0f, "Gamma");
    addFloat("volume-step", 12.8f, 1.0f, 256.0f, "Audio volume step");
    addFloat("audio-replay-gain-default", -7.0f, -30.0f, 30.0f, "Default replay gain");
    addFloat("audio-replay-gain-preamp", 0.0f, -30.0f, 30.0f, "Replay preamp");
    addFloat("zoom", 1.0f, 0.25f, 4.0f, "Zoom video");
    addStr("equalizer-bands", "0 0 0 0 0 0 0 0 0 0", "Equalizer bands");
    addStr("equalizer-preset", "flat", "Equalizer preset");
    addStr("deinterlace-mode", "auto", "Deinterlace mode");
    addStr("aspect-ratio", "", "Source aspect ratio");
    addStr("crop", "", "Video cropping");
    addStr("snapshot-path", "", "Video snapshot directory");
    addStr("snapshot-prefix", "vlcsnap-", "Video snapshot file prefix");
    addStr("snapshot-format", "png", "Video snapshot format");
    addStr("aout", "any", "Audio output module");
    addStr("vout", "any", "Video output module");
    addStr("avcodec-hw", "any", "Hardware-accelerated decoding");
    addStr("subsdec-encoding", "", "Subtitle text encoding");
    addStr("freetype-font", "Arial", "Subtitle font");
    addStr("input-record-path", "", "Record directory");
    addStr("audio-language", "", "Audio language");
    addStr("sub-language", "", "Subtitle language");
    addStr("video-filter", "", "Video filter");
    addStr("audio-filter", "", "Audio filter");
    addStr("intf", "qt", "Interface module");
    addStr("extra-intf", "", "Extra interface modules");
    addStr("hotkeys-y-wheel-mode", "0", "Mouse wheel vertical axis control");
    addStr("hotkeys-x-wheel-mode", "2", "Mouse wheel horizontal axis control");

    /* Native mpv Engine + GPU + NVIDIA RTX VSR + Theme defaults */
    addStr("mpv-vo", "gpu-next", "Video output driver");
    addStr("mpv-gpu-api", "d3d11", "GPU API backend");
    addStr("mpv-hwdec", "auto-safe", "Hardware decoding mode");
    addStr("mpv-profile", "high-quality", "mpv rendering profile");
    addStr("mpv-scale", "spline36", "Luma upscaler");
    addStr("mpv-cscale", "spline36", "Chroma upscaler");
    addStr("mpv-dscale", "mitchell", "Downscaler");
    addStr("mpv-tscale", "oversample", "Temporal scaler");
    addStr("mpv-tone-mapping", "auto", "HDR tone mapping algorithm");
    addStr("mpv-video-sync", "audio", "Video synchronization mode");
    addStr("mpv-framedrop", "vo", "Frame dropping mode");
    addStr("mpv-dither-depth", "auto", "Dither bit depth");
    addBool("mpv-deband", false, "Debanding filter");
    addBool("mpv-interpolation", false, "Frame interpolation (motion smoothing)");
    addBool("mpv-hdr-compute-peak", true, "HDR dynamic peak detection");
    addBool("mpv-target-colorspace-hint", true, "Pass HDR metadata to display");
    addBool("mpv-icc-profile-auto", false, "Auto-load display ICC profile");
    addBool("mpv-keep-open", true, "Keep player open at end of file");
    addBool("mpv-flip-h", false, "Flip video horizontally");
    addBool("mpv-flip-v", false, "Flip video vertically");
    addInt("mpv-rotate", 0, 0, 270, "Video rotation angle");
    addFloat("mpv-sharpen", 0.0f, -2.0f, 5.0f, "Sharpen filter strength");
    addFloat("mpv-panscan", 0.0f, 0.0f, 1.0f, "Pan-and-scan");
    addStr("mpv-custom-vf", "", "Custom video filter chain");
    addStr("mpv-glsl-shaders", "", "Active GLSL shader files (semicolon-separated)");
    addStr("mpv-custom-af", "", "Custom audio filter chain");
    addStr("mpv-audio-device", "auto", "Audio output device");
    addStr("mpv-audio-channels", "auto", "Audio output channels");
    addBool("mpv-audio-pitch-correction", true, "Audio pitch correction");
    addBool("mpv-audio-exclusive", false, "Exclusive audio output");
    addBool("mpv-loudnorm", false, "Audio loudness normalization");
    addInt("mpv-osd-level", 1, 0, 3, "OSD verbosity level");
    addInt("mpv-cache-mb", 150, 10, 4096, "Demuxer cache size (MiB)");
    addInt("mpv-cache-secs", 60, 0, 3600, "Read-ahead cache seconds");
    addStr("mpv-ytdl-format", "bestvideo[height<=?1080]+bestaudio/best", "yt-dlp format selector");
    addBool("mpv-sub-visibility", true, "Show subtitles");
    addFloat("mpv-sub-scale", 1.0f, 0.2f, 4.0f, "Subtitle scale");
    addInt("mpv-sub-pos", 100, 0, 150, "Subtitle vertical position");
    addStr("mpv-sub-auto", "fuzzy", "Subtitle auto-load mode");
    addStr("mpv-sub-ass-override", "no", "ASS subtitle style override");
    addStr("mpv-sub-font", "Segoe UI", "Subtitle font");
    addBool("mpv-sub-bold", false, "Subtitle bold text");
    addFloat("mpv-sub-border-size", 2.5f, 0.0f, 10.0f, "Subtitle border thickness");
    addFloat("mpv-sub-shadow-offset", 1.0f, 0.0f, 10.0f, "Subtitle shadow offset");
    addStr("mpv-screenshot-format", "png", "Screenshot format");
    addStr("mpv-screenshot-dir", "", "Screenshot directory");
    addStr("mpv-screenshot-template", "vlc-mpv-%F-%P", "Screenshot filename template");

    /* NVIDIA RTX Video Super Resolution / Video HDR (auto-enabled on RTX GPUs!) */
    addBool("mpv-nvidia-vsr-auto", true, "Automatically enable NVIDIA RTX VSR");
    addBool("mpv-nvidia-vsr-upscale-only", true, "Only enable VSR when upscaling");
    addFloat("mpv-nvidia-vsr-scale", 2.0f, 1.0f, 4.0f, "VSR upscale factor");
    addStr("mpv-nvidia-vsr-mode", "nvidia", "D3D11 VPP scaling mode");
    addBool("mpv-nvidia-true-hdr", false, "Enable NVIDIA RTX Video HDR");

    /* Appearance & Theme */
    addBool("vlc-mpv-follow-system-theme", false, "Follow Windows system theme");
    addStr("vlc-mpv-theme", "system", "Theme mode (system, light, dark)");
    addStr("vlc-mpv-accent", "#ff8800", "UI accent color");
    addFloat("vlc-mpv-saved-volume", 1.0f, 0.0f, 3.0f, "Last saved volume");
    addInt("vlc-mpv-resume-timeout", 10, 3, 60, "Continue watching prompt timeout (s)");
}

static ObjState *get_state(vlc_object_t *obj)
{
    if (!obj) return nullptr;
    auto it = g_objects.find(obj);
    return it != g_objects.end() ? it.value() : nullptr;
}

static void invoke_callbacks(vlc_object_t *obj, const char *name,
                             const QVector<VarCallback> &cbs,
                             vlc_value_t oldv, vlc_value_t newv)
{
    for (const auto &c : cbs) {
        if (c.cb) c.cb(obj, name, oldv, newv, c.data);
    }
}

} // namespace

namespace vlc_mpv {

void core_init(QObject *app)
{
    Q_UNUSED(app);
    QMutexLocker lk(&g_cfgMutex);
    if (!g_settings) {
        g_settings = new QSettings(QSettings::IniFormat, QSettings::UserScope, "vlc-mpv", "vlc-mpv");
        init_default_config();
    }
}

void core_shutdown()
{
    QMutexLocker lk(&g_cfgMutex);
    for (auto *c : g_configItems) {
        if (!c) continue;
        free(c->psz_name);
        free(c->psz_text);
        free(c->psz_longtext);
        if (IsConfigStringType(c->i_type)) {
            free(c->orig.psz);
            free(c->value.psz);
        }
        free(c);
    }
    g_configItems.clear();
    delete g_settings;
    g_settings = nullptr;
}

void set_main_intf(intf_thread_t *intf) { g_mainIntf = intf; }
intf_thread_t *get_main_intf() { return g_mainIntf; }

MpvEngine *engine() { return g_engine; }
void set_engine(MpvEngine *e) { g_engine = e; }

void register_object(vlc_object_t *obj)
{
    QMutexLocker lk(&g_objMutex);
    if (obj && !g_objects.contains(obj))
        g_objects.insert(obj, new ObjState());
}

void unregister_object(vlc_object_t *obj)
{
    QMutexLocker lk(&g_objMutex);
    ObjState *st = g_objects.take(obj);
    delete st;
}

void var_set_internal_int(vlc_object_t *obj, const char *name, int64_t val)
{
    if (!obj || !name) return;
    QVector<VarCallback> cbs;
    vlc_value_t oldv{}, newv{};
    newv.i_int = val;
    {
        QMutexLocker lk(&g_objMutex);
        ObjState *st = get_state(obj);
        if (!st) return;
        VarEntry &e = st->vars[name];
        if (!e.type) e.type = VLC_VAR_INTEGER;
        oldv = e.val;
        e.val.i_int = val;
        cbs = e.callbacks;
    }
    invoke_callbacks(obj, name, cbs, oldv, newv);
}

void var_set_internal_bool(vlc_object_t *obj, const char *name, bool val)
{
    if (!obj || !name) return;
    QVector<VarCallback> cbs;
    vlc_value_t oldv{}, newv{};
    newv.b_bool = val;
    {
        QMutexLocker lk(&g_objMutex);
        ObjState *st = get_state(obj);
        if (!st) return;
        VarEntry &e = st->vars[name];
        if (!e.type) e.type = VLC_VAR_BOOL;
        oldv = e.val;
        e.val.b_bool = val;
        cbs = e.callbacks;
    }
    invoke_callbacks(obj, name, cbs, oldv, newv);
}

void var_set_internal_float(vlc_object_t *obj, const char *name, float val)
{
    if (!obj || !name) return;
    QVector<VarCallback> cbs;
    vlc_value_t oldv{}, newv{};
    newv.f_float = val;
    {
        QMutexLocker lk(&g_objMutex);
        ObjState *st = get_state(obj);
        if (!st) return;
        VarEntry &e = st->vars[name];
        if (!e.type) e.type = VLC_VAR_FLOAT;
        oldv = e.val;
        e.val.f_float = val;
        cbs = e.callbacks;
    }
    invoke_callbacks(obj, name, cbs, oldv, newv);
}

void var_set_internal_str(vlc_object_t *obj, const char *name, const char *val)
{
    if (!obj || !name) return;
    QVector<VarCallback> cbs;
    QByteArray oldCopy;
    QByteArray newCopy(val ? val : "");
    vlc_value_t oldv{}, newv{};
    {
        QMutexLocker lk(&g_objMutex);
        ObjState *st = get_state(obj);
        if (!st) return;
        VarEntry &e = st->vars[name];
        if (!e.type) e.type = VLC_VAR_STRING;
        oldCopy = e.strStorage;
        e.setString(newCopy.constData());
        oldv.psz_string = oldCopy.data();
        newv.psz_string = newCopy.data();
        cbs = e.callbacks;
    }
    invoke_callbacks(obj, name, cbs, oldv, newv);
}

void var_set_internal_addr(vlc_object_t *obj, const char *name, void *val)
{
    if (!obj || !name) return;
    QVector<VarCallback> cbs;
    vlc_value_t oldv{}, newv{};
    newv.p_address = val;
    {
        QMutexLocker lk(&g_objMutex);
        ObjState *st = get_state(obj);
        if (!st) return;
        VarEntry &e = st->vars[name];
        if (!e.type) e.type = VLC_VAR_ADDRESS;
        oldv = e.val;
        e.val.p_address = val;
        cbs = e.callbacks;
    }
    invoke_callbacks(obj, name, cbs, oldv, newv);
}

void var_clear_choices_internal(vlc_object_t *obj, const char *name)
{
    QMutexLocker lk(&g_objMutex);
    ObjState *st = get_state(obj);
    if (!st) return;
    auto it = st->vars.find(name);
    if (it != st->vars.end()) {
        it->choices.clear();
        it->choiceStrings.clear();
    }
}

void var_add_choice_int_internal(vlc_object_t *obj, const char *name, int64_t val, const char *text)
{
    QMutexLocker lk(&g_objMutex);
    ObjState *st = get_state(obj);
    if (!st) return;
    VarEntry &e = st->vars[name];
    if (!e.type) e.type = VLC_VAR_INTEGER | VLC_VAR_HASCHOICE;
    e.type |= VLC_VAR_HASCHOICE;
    VarChoice ch;
    ch.val.i_int = val;
    ch.text = text ? QByteArray(text) : QByteArray::number((qlonglong)val);
    e.choices.append(ch);
}

void var_add_choice_str_internal(vlc_object_t *obj, const char *name, const char *val, const char *text)
{
    QMutexLocker lk(&g_objMutex);
    ObjState *st = get_state(obj);
    if (!st) return;
    VarEntry &e = st->vars[name];
    if (!e.type) e.type = VLC_VAR_STRING | VLC_VAR_HASCHOICE;
    e.type |= VLC_VAR_HASCHOICE;
    e.choiceStrings.append(val ? QByteArray(val) : QByteArray());
    VarChoice ch;
    ch.val.psz_string = e.choiceStrings.last().data();
    ch.text = text ? QByteArray(text) : e.choiceStrings.last();
    e.choices.append(ch);
}

} // namespace vlc_mpv

extern "C" {

/* ==================== Object lifecycle ==================== */
#undef vlc_object_create
void *vlc_object_create(vlc_object_t *parent, size_t size)
{
    vlc_object_t *obj = (vlc_object_t *)calloc(1, size);
    if (!obj) return nullptr;
    obj->p_parent = parent;
    obj->p_libvlc = parent ? parent->p_libvlc : (libvlc_int_t *)obj;
    obj->obj.parent = parent;
    obj->obj.libvlc = obj->p_libvlc;
    vlc_mpv::register_object(obj);
    return obj;
}

#undef vlc_object_hold
#undef vlc_object_release
#undef vlc_object_find_name
void *vlc_object_hold(vlc_object_t *obj)
{
    if (!obj) return nullptr;
    QMutexLocker lk(&g_objMutex);
    ObjState *st = get_state(obj);
    if (st) st->refs++;
    return obj;
}

#undef vlc_object_release
void vlc_object_release(vlc_object_t *obj)
{
    if (!obj) return;
    bool destroy = false;
    {
        QMutexLocker lk(&g_objMutex);
        ObjState *st = get_state(obj);
        if (st && --st->refs <= 0) {
            g_objects.remove(obj);
            delete st;
            destroy = true;
        }
    }
    if (destroy) {
        free(obj->psz_header);
        free(obj);
    }
}

char *vlc_object_get_name(const vlc_object_t *obj)
{
    return (obj && obj->psz_object_type) ? strdup(obj->psz_object_type) : strdup("vlc-mpv");
}

vlc_object_t *vlc_object_find_name(vlc_object_t *, const char *)
{
    return nullptr;
}

int vlc_object_alive(vlc_object_t *obj)
{
    return obj ? 1 : 0;
}

void libvlc_Quit(libvlc_int_t *)
{
    if (QCoreApplication::instance())
        QCoreApplication::quit();
}

/* ==================== Logging ==================== */
void vlc_Log(vlc_object_t *obj, int type, const char *module, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vlc_log_cb cb = nullptr;
    void *opaque = nullptr;
    {
        QMutexLocker lk(&g_logMutex);
        cb = g_logCb;
        opaque = g_logOpaque;
    }
    if (cb) {
        vlc_log_t item{};
        item.i_object_id = (uintptr_t)obj;
        item.psz_object_type = (obj && obj->psz_object_type) ? obj->psz_object_type : "core";
        item.psz_module = module ? module : "qt";
        item.psz_header = obj ? obj->psz_header : nullptr;
        va_list copy;
        va_copy(copy, args);
        cb(opaque, type, &item, fmt, copy);
        va_end(copy);
    }
    va_end(args);
}

void vlc_LogSet(libvlc_int_t *, vlc_log_cb cb, void *opaque)
{
    QMutexLocker lk(&g_logMutex);
    g_logCb = cb;
    g_logOpaque = opaque;
}

/* ==================== Mutex / Cond / Threads ==================== */
static void ensure_mutex(vlc_mutex_t *m)
{
    if (!m->initialized) {
        InitializeCriticalSection(&m->cs);
        m->initialized = true;
    }
}

void vlc_mutex_init(vlc_mutex_t *m) { InitializeCriticalSection(&m->cs); m->initialized = true; }
void vlc_mutex_init_recursive(vlc_mutex_t *m) { InitializeCriticalSection(&m->cs); m->initialized = true; }
void vlc_mutex_destroy(vlc_mutex_t *m) { if (m->initialized) { DeleteCriticalSection(&m->cs); m->initialized = false; } }
void vlc_mutex_lock(vlc_mutex_t *m) { ensure_mutex(m); EnterCriticalSection(&m->cs); }
int  vlc_mutex_trylock(vlc_mutex_t *m) { ensure_mutex(m); return TryEnterCriticalSection(&m->cs) ? 0 : EBUSY; }
void vlc_mutex_unlock(vlc_mutex_t *m) { ensure_mutex(m); LeaveCriticalSection(&m->cs); }

void vlc_cond_init(vlc_cond_t *c) { InitializeConditionVariable(&c->cv); c->initialized = true; }
void vlc_cond_destroy(vlc_cond_t *c) { c->initialized = false; }
void vlc_cond_signal(vlc_cond_t *c) { if (!c->initialized) vlc_cond_init(c); WakeConditionVariable(&c->cv); }
void vlc_cond_broadcast(vlc_cond_t *c) { if (!c->initialized) vlc_cond_init(c); WakeAllConditionVariable(&c->cv); }
void vlc_cond_wait(vlc_cond_t *c, vlc_mutex_t *m)
{
    if (!c->initialized) vlc_cond_init(c);
    ensure_mutex(m);
    SleepConditionVariableCS(&c->cv, &m->cs, INFINITE);
}
int vlc_cond_timedwait(vlc_cond_t *c, vlc_mutex_t *m, int64_t deadline)
{
    if (!c->initialized) vlc_cond_init(c);
    ensure_mutex(m);
    int64_t diff = (deadline - mdate()) / 1000;
    if (diff < 0) diff = 0;
    return SleepConditionVariableCS(&c->cv, &m->cs, (DWORD)diff) ? 0 : ETIMEDOUT;
}

struct vlc_thread {
    std::thread thr;
    void *result = nullptr;
};

int vlc_clone(vlc_thread_t *th, void *(*entry)(void *), void *data, int)
{
    auto *t = new vlc_thread();
    t->thr = std::thread([t, entry, data]() { t->result = entry(data); });
    *th = t;
    return 0;
}
void vlc_join(vlc_thread_t th, void **result)
{
    if (!th) return;
    if (th->thr.joinable()) th->thr.join();
    if (result) *result = th->result;
    delete th;
}
void vlc_cancel(vlc_thread_t) {}
int vlc_savecancel(void) { return 0; }
void vlc_restorecancel(int) {}
void vlc_testcancel(void) {}

/* ==================== Variables ==================== */
#undef var_Create
#undef var_Destroy
#undef var_Change
#undef var_Type
#undef var_Set
#undef var_Get
#undef var_AddCallback
#undef var_DelCallback
#undef var_TriggerCallback
#undef var_AddListCallback
#undef var_DelListCallback
#undef var_Inherit
#undef var_GetAndSet
#undef var_SetChecked
#undef var_GetChecked

int var_Create(vlc_object_t *obj, const char *name, int type)
{
    if (!obj || !name) return VLC_EBADVAR;
    QMutexLocker lk(&g_objMutex);
    ObjState *st = get_state(obj);
    if (!st) return VLC_ENOOBJ;
    VarEntry &e = st->vars[name];
    e.type = type;
    if (type & VLC_VAR_DOINHERIT) {
        vlc_value_t inh{};
        if (var_Inherit(obj, name, type & VLC_VAR_TYPE, &inh) == VLC_SUCCESS) {
            if ((type & VLC_VAR_TYPE) == VLC_VAR_STRING) {
                e.setString(inh.psz_string);
                free(inh.psz_string);
            } else {
                e.val = inh;
            }
        }
    }
    return VLC_SUCCESS;
}

void var_Destroy(vlc_object_t *obj, const char *name)
{
    if (!obj || !name) return;
    QMutexLocker lk(&g_objMutex);
    ObjState *st = get_state(obj);
    if (st) st->vars.remove(name);
}

int var_Type(vlc_object_t *obj, const char *name)
{
    if (!obj || !name) return 0;
    QMutexLocker lk(&g_objMutex);
    ObjState *st = get_state(obj);
    if (!st) return 0;
    auto it = st->vars.find(name);
    if (it != st->vars.end()) return it->type;
    if (obj->p_parent) return var_Type(obj->p_parent, name);
    return 0;
}

int var_Change(vlc_object_t *obj, const char *name, int action, vlc_value_t *p_val, vlc_value_t *p_val2)
{
    if (!obj || !name) return VLC_EBADVAR;
    QMutexLocker lk(&g_objMutex);
    ObjState *st = get_state(obj);
    if (!st) return VLC_ENOOBJ;
    VarEntry &e = st->vars[name];
    switch (action) {
        case VLC_VAR_ADDCHOICE: {
            if (!p_val) return VLC_EBADVAR;
            e.type |= VLC_VAR_HASCHOICE;
            VarChoice ch;
            if ((e.type & VLC_VAR_TYPE) == VLC_VAR_STRING) {
                e.choiceStrings.append(p_val->psz_string ? QByteArray(p_val->psz_string) : QByteArray());
                ch.val.psz_string = e.choiceStrings.last().data();
            } else {
                ch.val = *p_val;
            }
            if (p_val2 && p_val2->psz_string) ch.text = QByteArray(p_val2->psz_string);
            e.choices.append(ch);
            return VLC_SUCCESS;
        }
        case VLC_VAR_DELCHOICE:
            return VLC_SUCCESS;
        case VLC_VAR_CLEARCHOICES:
            e.choices.clear();
            e.choiceStrings.clear();
            return VLC_SUCCESS;
        case VLC_VAR_SETVALUE:
            if (!p_val) return VLC_EBADVAR;
            if ((e.type & VLC_VAR_TYPE) == VLC_VAR_STRING) e.setString(p_val->psz_string);
            else e.val = *p_val;
            return VLC_SUCCESS;
        case VLC_VAR_GETCHOICES: {
            if (!p_val) return VLC_EBADVAR;
            int n = e.choices.size();
            p_val->p_list = (vlc_list_t *)calloc(1, sizeof(vlc_list_t));
            p_val->p_list->i_type = e.type & VLC_VAR_TYPE;
            p_val->p_list->i_count = n;
            p_val->p_list->p_values = n ? (vlc_value_t *)calloc(n, sizeof(vlc_value_t)) : nullptr;
            vlc_list_t *texts = nullptr;
            if (p_val2) {
                texts = (vlc_list_t *)calloc(1, sizeof(vlc_list_t));
                texts->i_type = VLC_VAR_STRING;
                texts->i_count = n;
                texts->p_values = n ? (vlc_value_t *)calloc(n, sizeof(vlc_value_t)) : nullptr;
                p_val2->p_list = texts;
            }
            for (int i = 0; i < n; i++) {
                if ((e.type & VLC_VAR_TYPE) == VLC_VAR_STRING)
                    p_val->p_list->p_values[i].psz_string = strdup(e.choices[i].val.psz_string ? e.choices[i].val.psz_string : "");
                else
                    p_val->p_list->p_values[i] = e.choices[i].val;
                if (texts)
                    texts->p_values[i].psz_string = strdup(e.choices[i].text.constData());
            }
            return VLC_SUCCESS;
        }
        case VLC_VAR_CHOICESCOUNT:
            if (p_val) p_val->i_int = e.choices.size();
            return VLC_SUCCESS;
        case VLC_VAR_SETMIN: if (p_val) { e.min = *p_val; e.hasMin = true; } return VLC_SUCCESS;
        case VLC_VAR_SETMAX: if (p_val) { e.max = *p_val; e.hasMax = true; } return VLC_SUCCESS;
        case VLC_VAR_SETSTEP: if (p_val) { e.step = *p_val; e.hasStep = true; } return VLC_SUCCESS;
        case VLC_VAR_GETMIN: if (p_val) *p_val = e.min; return e.hasMin ? VLC_SUCCESS : VLC_ENOVAR;
        case VLC_VAR_GETMAX: if (p_val) *p_val = e.max; return e.hasMax ? VLC_SUCCESS : VLC_ENOVAR;
        case VLC_VAR_GETSTEP: if (p_val) *p_val = e.step; return e.hasStep ? VLC_SUCCESS : VLC_ENOVAR;
        case VLC_VAR_SETTEXT:
            if (p_val && p_val->psz_string) e.text = QByteArray(p_val->psz_string);
            return VLC_SUCCESS;
        case VLC_VAR_GETTEXT:
            if (p_val) p_val->psz_string = e.text.isEmpty() ? nullptr : strdup(e.text.constData());
            return VLC_SUCCESS;
        case VLC_VAR_SETMINMAX:
            if (p_val) { e.min = *p_val; e.hasMin = true; }
            if (p_val2) { e.max = *p_val2; e.hasMax = true; }
            return VLC_SUCCESS;
        default:
            return VLC_EGENERIC;
    }
}

int var_FreeList(vlc_value_t *p_val, vlc_value_t *p_val2)
{
    auto freeOne = [](vlc_value_t *v) {
        if (!v || !v->p_list) return;
        if ((v->p_list->i_type & VLC_VAR_TYPE) == VLC_VAR_STRING) {
            for (int i = 0; i < v->p_list->i_count; i++)
                free(v->p_list->p_values[i].psz_string);
        }
        free(v->p_list->p_values);
        free(v->p_list);
        v->p_list = nullptr;
    };
    freeOne(p_val);
    freeOne(p_val2);
    return VLC_SUCCESS;
}

int var_SetChecked(vlc_object_t *obj, const char *name, int type, vlc_value_t val)
{
    if (!obj || !name) return VLC_EBADVAR;
    /* Let libmpv engine intercept playback/video/audio/subtitle commands */
    vlc_mpv::intercept_var_set(obj, name, type, val);

    QVector<VarCallback> cbs;
    QByteArray oldCopy, newCopy;
    vlc_value_t oldv{}, newv = val;
    {
        QMutexLocker lk(&g_objMutex);
        ObjState *st = get_state(obj);
        if (!st) return VLC_ENOOBJ;
        VarEntry &e = st->vars[name];
        if (!e.type) e.type = type;
        if ((type & VLC_VAR_TYPE) == VLC_VAR_STRING) {
            oldCopy = e.strStorage;
            newCopy = val.psz_string ? QByteArray(val.psz_string) : QByteArray();
            e.setString(newCopy.constData());
            oldv.psz_string = oldCopy.data();
            newv.psz_string = newCopy.data();
        } else {
            oldv = e.val;
            e.val = val;
        }
        cbs = e.callbacks;
    }
    invoke_callbacks(obj, name, cbs, oldv, newv);
    return VLC_SUCCESS;
}

int var_GetChecked(vlc_object_t *obj, const char *name, int type, vlc_value_t *p_val)
{
    if (!obj || !name || !p_val) return VLC_EBADVAR;
    if (vlc_mpv::intercept_var_get(obj, name, type, p_val))
        return VLC_SUCCESS;
    QMutexLocker lk(&g_objMutex);
    ObjState *st = get_state(obj);
    if (!st) return VLC_ENOOBJ;
    auto it = st->vars.find(name);
    if (it == st->vars.end()) return VLC_ENOVAR;
    if ((type & VLC_VAR_TYPE) == VLC_VAR_STRING)
        p_val->psz_string = strdup(it->strStorage.constData());
    else
        *p_val = it->val;
    return VLC_SUCCESS;
}

int var_Set(vlc_object_t *obj, const char *name, vlc_value_t val)
{
    int t = var_Type(obj, name);
    if (!t) t = VLC_VAR_INTEGER;
    return var_SetChecked(obj, name, t & VLC_VAR_TYPE, val);
}

int var_Get(vlc_object_t *obj, const char *name, vlc_value_t *p_val)
{
    int t = var_Type(obj, name);
    if (!t) return VLC_ENOVAR;
    return var_GetChecked(obj, name, t & VLC_VAR_TYPE, p_val);
}

int var_GetAndSet(vlc_object_t *obj, const char *name, int action, vlc_value_t *p_val)
{
    (void)action;
    return var_Get(obj, name, p_val);
}

int var_Inherit(vlc_object_t *obj, const char *name, int type, vlc_value_t *p_val)
{
    if (!name || !p_val) return VLC_EBADVAR;
    if (vlc_mpv::intercept_var_get(obj, name, type, p_val))
        return VLC_SUCCESS;
    {
        QMutexLocker lk(&g_objMutex);
        vlc_object_t *cur = obj;
        while (cur) {
            ObjState *st = get_state(cur);
            if (st) {
                auto it = st->vars.find(name);
                if (it != st->vars.end()) {
                    if ((type & VLC_VAR_TYPE) == VLC_VAR_STRING)
                        p_val->psz_string = strdup(it->strStorage.constData());
                    else
                        *p_val = it->val;
                    return VLC_SUCCESS;
                }
            }
            cur = cur->p_parent;
        }
    }
    /* Fallback to config store */
    switch (type & VLC_VAR_TYPE) {
        case VLC_VAR_BOOL:    p_val->b_bool = config_GetInt(obj, name) != 0; return VLC_SUCCESS;
        case VLC_VAR_INTEGER: p_val->i_int = config_GetInt(obj, name); return VLC_SUCCESS;
        case VLC_VAR_FLOAT:   p_val->f_float = config_GetFloat(obj, name); return VLC_SUCCESS;
        case VLC_VAR_STRING:  p_val->psz_string = config_GetPsz(obj, name); return VLC_SUCCESS;
        default: return VLC_ENOVAR;
    }
}

void var_AddCallback(vlc_object_t *obj, const char *name, vlc_callback_t cb, void *data)
{
    if (!obj || !name || !cb) return;
    QMutexLocker lk(&g_objMutex);
    ObjState *st = get_state(obj);
    if (!st) return;
    st->vars[name].callbacks.append({cb, data});
}

void var_DelCallback(vlc_object_t *obj, const char *name, vlc_callback_t cb, void *data)
{
    if (!obj || !name) return;
    QMutexLocker lk(&g_objMutex);
    ObjState *st = get_state(obj);
    if (!st) return;
    auto it = st->vars.find(name);
    if (it == st->vars.end()) return;
    auto &cbs = it->callbacks;
    for (int i = cbs.size() - 1; i >= 0; i--) {
        if (cbs[i].cb == cb && cbs[i].data == data)
            cbs.removeAt(i);
    }
}

void var_TriggerCallback(vlc_object_t *obj, const char *name)
{
    if (!obj || !name) return;
    QVector<VarCallback> cbs;
    vlc_value_t v{};
    {
        QMutexLocker lk(&g_objMutex);
        ObjState *st = get_state(obj);
        if (!st) return;
        auto it = st->vars.find(name);
        if (it == st->vars.end()) return;
        v = it->val;
        cbs = it->callbacks;
    }
    invoke_callbacks(obj, name, cbs, v, v);
}

void var_AddListCallback(vlc_object_t *obj, const char *name, vlc_list_callback_t cb, void *data)
{
    if (!obj || !name || !cb) return;
    QMutexLocker lk(&g_objMutex);
    ObjState *st = get_state(obj);
    if (!st) return;
    st->vars[name].listCallbacks.append({cb, data});
}

void var_DelListCallback(vlc_object_t *obj, const char *name, vlc_list_callback_t cb, void *data)
{
    if (!obj || !name) return;
    QMutexLocker lk(&g_objMutex);
    ObjState *st = get_state(obj);
    if (!st) return;
    auto it = st->vars.find(name);
    if (it == st->vars.end()) return;
    auto &cbs = it->listCallbacks;
    for (int i = cbs.size() - 1; i >= 0; i--) {
        if (cbs[i].cb == cb && cbs[i].data == data)
            cbs.removeAt(i);
    }
}

int var_LocationParse(vlc_object_t *, const char *, const char *) { return VLC_SUCCESS; }

/* ==================== Configuration ==================== */
#undef config_GetInt
#undef config_PutInt
#undef config_GetFloat
#undef config_PutFloat
#undef config_GetPsz
#undef config_PutPsz
#undef config_GetIntChoices
#undef config_GetPszChoices
#undef config_SaveConfigFile
#undef config_ResetAll
#undef config_ExistIntf
#undef config_AddIntf
#undef config_RemoveIntf

int config_GetType(const char *name)
{
    if (!name) return 0;
    QMutexLocker lk(&g_cfgMutex);
    auto it = g_configItems.find(name);
    return it != g_configItems.end() ? it.value()->i_type : 0;
}

module_config_t *config_FindConfig(const char *name)
{
    if (!name) return nullptr;
    QMutexLocker lk(&g_cfgMutex);
    auto it = g_configItems.find(name);
    return it != g_configItems.end() ? it.value() : nullptr;
}

int64_t config_GetInt(vlc_object_t *, const char *name)
{
    if (!name) return 0;
    QMutexLocker lk(&g_cfgMutex);
    if (g_settings && g_settings->contains(name))
        return g_settings->value(name).toLongLong();
    auto it = g_configItems.find(name);
    return it != g_configItems.end() ? it.value()->value.i : 0;
}

extern "C" void vlc_mpv_apply_dark_flag(bool dark);

void config_PutInt(vlc_object_t *, const char *name, int64_t val)
{
    if (!name) return;
    {
        QMutexLocker lk(&g_cfgMutex);
        if (g_settings) g_settings->setValue(name, (qlonglong)val);
        auto it = g_configItems.find(name);
        if (it != g_configItems.end()) it.value()->value.i = val;
    }
    /* Cross-map VLC Preferences directly to live libmpv properties */
    if (auto *e = vlc_mpv::engine()) {
        if (strcmp(name, "qt-max-volume") == 0) e->setPropertyInt("volume-max", std::clamp(val, (int64_t)100, (int64_t)300));
        else if (strcmp(name, "osd") == 0) e->setPropertyInt("osd-level", val ? 1 : 0);
        else if (strcmp(name, "spu") == 0) e->setPropertyBool("sub-visibility", val != 0);
        else if (strcmp(name, "deinterlace") == 0) e->setDeinterlace((int)val, nullptr);
        else if (strcmp(name, "video-on-top") == 0) e->setOntop(val != 0);
        else if (strcmp(name, "sub-text-scale") == 0) e->setPropertyDouble("sub-scale", (double)val / 100.0);
        else if (strcmp(name, "freetype-rel-fontsize") == 0) e->setPropertyInt("sub-font-size", std::clamp(val * 3, (int64_t)12, (int64_t)120));
        else if (strcmp(name, "freetype-outline-thickness") == 0) e->setPropertyDouble("sub-border-size", (double)val * 0.6);
        else if (strcmp(name, "file-caching") == 0 || strcmp(name, "network-caching") == 0)
            e->setPropertyInt("demuxer-readahead-secs", std::max((int64_t)1, val / 100));
        else if (strcmp(name, "skip-frames") == 0 || strcmp(name, "drop-late-frames") == 0)
            e->setPropertyString("framedrop", val ? "vo" : "no");
        else if (strcmp(name, "equalizer-enable") == 0) {
            char *bands = config_GetPsz(nullptr, "equalizer-bands");
            e->setEqualizer(val != 0, (double)config_GetFloat(nullptr, "equalizer-preamp"),
                            QString::fromUtf8(bands ? bands : "0 0 0 0 0 0 0 0 0 0"));
            free(bands);
        }
    }
    /* Sync VLC's built-in "Use a dark palette" / follow-system checkbox live with Light/Dark theme */
    if (strcmp(name, "qt-dark-palette") == 0) {
        QMetaObject::invokeMethod(QCoreApplication::instance(), [val]() {
            if (config_GetInt(nullptr, "vlc-mpv-follow-system-theme") == 0)
                vlc_mpv_apply_dark_flag(val != 0);
        }, Qt::QueuedConnection);
    } else if (strcmp(name, "vlc-mpv-follow-system-theme") == 0) {
        QMetaObject::invokeMethod(QCoreApplication::instance(), [val]() {
            if (val != 0) {
                QSettings reg("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", QSettings::NativeFormat);
                bool sysDark = reg.value("AppsUseLightTheme", 1).toInt() == 0;
                vlc_mpv_apply_dark_flag(sysDark);
            } else {
                vlc_mpv_apply_dark_flag(config_GetInt(nullptr, "qt-dark-palette") != 0);
            }
        }, Qt::QueuedConnection);
    }
}

float config_GetFloat(vlc_object_t *, const char *name)
{
    if (!name) return 0.0f;
    QMutexLocker lk(&g_cfgMutex);
    if (g_settings && g_settings->contains(name))
        return g_settings->value(name).toFloat();
    auto it = g_configItems.find(name);
    return it != g_configItems.end() ? it.value()->value.f : 0.0f;
}

void config_PutFloat(vlc_object_t *, const char *name, float val)
{
    if (!name) return;
    QMutexLocker lk(&g_cfgMutex);
    if (g_settings) g_settings->setValue(name, (double)val);
    auto it = g_configItems.find(name);
    if (it != g_configItems.end()) it.value()->value.f = val;
}

char *config_GetPsz(vlc_object_t *, const char *name)
{
    if (!name) return nullptr;
    QMutexLocker lk(&g_cfgMutex);
    if (g_settings && g_settings->contains(name)) {
        QByteArray b = g_settings->value(name).toString().toUtf8();
        return strdup(b.constData());
    }
    auto it = g_configItems.find(name);
    if (it != g_configItems.end() && it.value()->value.psz)
        return strdup(it.value()->value.psz);
    return nullptr;
}

void config_PutPsz(vlc_object_t *, const char *name, const char *val)
{
    if (!name) return;
    {
        QMutexLocker lk(&g_cfgMutex);
        if (g_settings) g_settings->setValue(name, QString::fromUtf8(val ? val : ""));
        auto it = g_configItems.find(name);
        if (it != g_configItems.end()) {
            free(it.value()->value.psz);
            it.value()->value.psz = strdup(val ? val : "");
        }
    }
    /* Cross-map VLC string Preferences directly to live libmpv properties */
    if (auto *e = vlc_mpv::engine()) {
        const char *s = val ? val : "";
        if (strcmp(name, "avcodec-hw") == 0) {
            if (strcmp(s, "none") == 0) e->setPropertyString("hwdec", "no");
            else if (strcmp(s, "dxva2") == 0) e->setPropertyString("hwdec", "dxva2");
            else if (strcmp(s, "d3d11va") == 0) e->setPropertyString("hwdec", "d3d11va");
            else e->setPropertyString("hwdec", "auto-safe");
        } else if (strcmp(name, "deinterlace-mode") == 0) {
            e->setPropertyString("deinterlace", strcmp(s, "off") == 0 ? "no" : "auto");
        } else if (strcmp(name, "aspect-ratio") == 0) {
            e->setAspectRatio(s);
        } else if (strcmp(name, "crop") == 0) {
            e->setCrop(s);
        } else if (strcmp(name, "snapshot-path") == 0 && s[0]) {
            e->setPropertyString("screenshot-dir", s);
        } else if (strcmp(name, "snapshot-format") == 0 && s[0]) {
            e->setPropertyString("screenshot-format", s);
        } else if (strcmp(name, "freetype-font") == 0 && s[0]) {
            e->setPropertyString("sub-font", s);
        } else if (strcmp(name, "subsdec-encoding") == 0) {
            e->setPropertyString("sub-codepage", s[0] ? s : "auto");
        } else if (strcmp(name, "audio-language") == 0) {
            e->setPropertyString("alang", s);
        } else if (strcmp(name, "sub-language") == 0) {
            e->setPropertyString("slang", s);
        } else if (strcmp(name, "equalizer-bands") == 0) {
            e->setEqualizer(config_GetInt(nullptr, "equalizer-enable") != 0,
                            (double)config_GetFloat(nullptr, "equalizer-preamp"),
                            QString::fromUtf8(s));
        }
    }
}

ssize_t config_GetIntChoices(vlc_object_t *, const char *name, int64_t **values, char ***texts)
{
    if (!name || !values || !texts) return 0;
    struct IntOpt { int64_t val; const char *label; };
    const IntOpt *opts = nullptr;
    ssize_t count = 0;

    static const IntOpt kContinue[] = { {0, "Never"}, {1, "Ask"}, {2, "Always"} };
    static const IntOpt kNotif[]    = { {0, "Never"}, {1, "When minimized"}, {2, "Always"} };
    static const IntOpt kAutoRaise[]= { {0, "Never"}, {1, "Video"}, {2, "Audio"}, {3, "Audio/Video"} };
    static const IntOpt kDeint[]    = { {0, "Off"}, {-1, "Automatic"}, {1, "On"} };
    static const IntOpt kTitlePos[] = { {0, "Center"}, {1, "Left"}, {2, "Right"}, {4, "Top"}, {8, "Bottom"}, {5, "Top-Left"}, {6, "Top-Right"}, {9, "Bottom-Left"}, {10, "Bottom-Right"} };
    static const IntOpt kFontSize[] = { {20, "Smaller"}, {18, "Small"}, {16, "Normal"}, {12, "Large"}, {6, "Larger"} };
    static const IntOpt kOutline[]  = { {0, "None"}, {2, "Thin"}, {4, "Normal"}, {6, "Thick"} };
    static const IntOpt kLoopFilt[] = { {0, "None"}, {1, "Non-ref"}, {2, "Bidir"}, {3, "Non-key"}, {4, "All"} };
    static const IntOpt kAviIdx[]   = { {0, "Ask for action"}, {1, "Always fix"}, {2, "Never fix"}, {3, "Force index creation"} };
    static const IntOpt kPassthru[] = { {0, "Disabled"}, {1, "Enabled"}, {2, "Enabled (AC3/DTS only)"} };
    static const IntOpt kRotate[]   = { {0, "0°"}, {90, "90°"}, {180, "180°"}, {270, "270°"} };
    static const IntOpt kOsdLevel[] = { {0, "0 - Disabled"}, {1, "1 - Seek/Volume/User"}, {2, "2 - + Current Time"}, {3, "3 - + Duration"} };

    if (strcmp(name, "qt-continue") == 0)                 { opts = kContinue;  count = 3; }
    else if (strcmp(name, "qt-notification") == 0)        { opts = kNotif;     count = 3; }
    else if (strcmp(name, "qt-auto-raise") == 0)          { opts = kAutoRaise; count = 4; }
    else if (strcmp(name, "deinterlace") == 0)            { opts = kDeint;     count = 3; }
    else if (strcmp(name, "video-title-position") == 0)   { opts = kTitlePos;  count = 9; }
    else if (strcmp(name, "freetype-rel-fontsize") == 0)  { opts = kFontSize;  count = 5; }
    else if (strcmp(name, "freetype-outline-thickness") == 0) { opts = kOutline; count = 4; }
    else if (strcmp(name, "avcodec-skiploopfilter") == 0) { opts = kLoopFilt;  count = 5; }
    else if (strcmp(name, "avi-index") == 0)              { opts = kAviIdx;    count = 4; }
    else if (strcmp(name, "mmdevice-passthrough") == 0)   { opts = kPassthru;  count = 3; }
    else if (strcmp(name, "mpv-rotate") == 0)             { opts = kRotate;    count = 4; }
    else if (strcmp(name, "mpv-osd-level") == 0)          { opts = kOsdLevel;  count = 4; }

    if (count > 0 && opts) {
        *values = (int64_t *)malloc(sizeof(int64_t) * count);
        *texts  = (char **)malloc(sizeof(char *) * count);
        for (ssize_t i = 0; i < count; i++) {
            (*values)[i] = opts[i].val;
            (*texts)[i]  = strdup(opts[i].label);
        }
        return count;
    }
    *values = nullptr;
    *texts = nullptr;
    return 0;
}

ssize_t config_GetPszChoices(vlc_object_t *, const char *name, char ***values, char ***texts)
{
    if (!name || !values || !texts) return 0;
    struct StrOpt { const char *val; const char *label; };
    const StrOpt *opts = nullptr;
    ssize_t count = 0;

    static const StrOpt kHwdec[]    = { {"auto", "Automatic"}, {"d3d11va", "Direct3D11 Video Acceleration"}, {"nvdec", "NVIDIA NVDEC"}, {"dxva2", "DXVA 2.0"}, {"none", "Disable"} };
    static const StrOpt kDeintMode[]= { {"auto", "Automatic"}, {"blend", "Blend"}, {"bob", "Bob"}, {"yadif", "Yadif"}, {"yadif2x", "Yadif (2x)"}, {"mean", "Mean"}, {"x", "X"} };
    static const StrOpt kShotFmt[]  = { {"png", "png"}, {"jpg", "jpg"}, {"webp", "webp"}, {"jxl", "jxl"} };
    static const StrOpt kVout[]     = { {"any", "Automatic (mpv gpu-next)"}, {"gpu-next", "mpv gpu-next (D3D11)"}, {"gpu", "mpv gpu"}, {"d3d11", "Direct3D 11"} };
    static const StrOpt kAout[]     = { {"any", "Automatic (WASAPI)"}, {"wasapi", "Windows WASAPI"} };
    static const StrOpt kReplay[]   = { {"none", "None"}, {"track", "Track"}, {"album", "Album"} };
    static const StrOpt kSubEnc[]   = { {"", "Default (UTF-8 / Auto)"}, {"UTF-8", "Universal (UTF-8)"}, {"Windows-1252", "Western European (Windows-1252)"}, {"ISO-8859-1", "Western European (Latin-1)"}, {"Shift_JIS", "Japanese (Shift JIS)"}, {"GB18030", "Chinese Simplified (GB18030)"} };
    static const StrOpt kVisu[]     = { {"none", "Disable"} };
    static const StrOpt kMpvVo[]    = { {"gpu-next", "gpu-next (recommended)"}, {"gpu", "gpu"}, {"d3d11", "d3d11"}, {"direct3d", "direct3d"} };
    static const StrOpt kMpvApi[]   = { {"d3d11", "d3d11"}, {"vulkan", "vulkan"}, {"opengl", "opengl"}, {"auto", "auto"} };
    static const StrOpt kMpvHwdec[] = { {"d3d11va", "d3d11va"}, {"nvdec", "nvdec"}, {"d3d11va-copy", "d3d11va-copy"}, {"nvdec-copy", "nvdec-copy"}, {"auto-safe", "auto-safe"}, {"auto", "auto"}, {"no", "no"} };
    static const StrOpt kMpvProf[]  = { {"high-quality", "high-quality"}, {"default", "default"}, {"fast", "fast"}, {"gpu-hq", "gpu-hq"} };
    static const StrOpt kMpvScale[] = { {"spline36", "spline36"}, {"ewa_lanczos", "ewa_lanczos"}, {"ewa_lanczossharp", "ewa_lanczossharp"}, {"lanczos", "lanczos"}, {"mitchell", "mitchell"}, {"catmull_rom", "catmull_rom"}, {"bilinear", "bilinear"}, {"nearest", "nearest"} };
    static const StrOpt kMpvCScale[]= { {"spline36", "spline36"}, {"ewa_lanczos", "ewa_lanczos"}, {"mitchell", "mitchell"}, {"catmull_rom", "catmull_rom"}, {"bilinear", "bilinear"} };
    static const StrOpt kMpvDScale[]= { {"mitchell", "mitchell"}, {"hermite", "hermite"}, {"spline36", "spline36"}, {"catmull_rom", "catmull_rom"}, {"bilinear", "bilinear"} };
    static const StrOpt kMpvTScale[]= { {"oversample", "oversample"}, {"linear", "linear"}, {"mitchell", "mitchell"}, {"sphinx", "sphinx"}, {"bicubic", "bicubic"} };
    static const StrOpt kMpvTM[]    = { {"auto", "auto"}, {"bt.2446a", "bt.2446a"}, {"spline", "spline"}, {"bt.2390", "bt.2390"}, {"reinhard", "reinhard"}, {"hable", "hable"}, {"mobius", "mobius"}, {"clip", "clip"} };
    static const StrOpt kMpvSync[]  = { {"audio", "audio"}, {"display-resample", "display-resample"}, {"display-tempo", "display-tempo"}, {"display-adrop", "display-adrop"}, {"desync", "desync"} };
    static const StrOpt kMpvDrop[]  = { {"vo", "vo"}, {"decoder", "decoder"}, {"decoder+vo", "decoder+vo"}, {"no", "no"} };
    static const StrOpt kMpvDith[]  = { {"auto", "auto"}, {"8", "8"}, {"10", "10"}, {"no", "no"} };
    static const StrOpt kMpvVsr[]   = { {"nvidia", "NVIDIA RTX VSR (nvidia)"}, {"intel", "Intel VSR (intel)"}, {"standard", "Standard D3D11 (standard)"} };
    static const StrOpt kMpvCh[]    = { {"auto", "auto"}, {"auto-safe", "auto-safe"}, {"stereo", "stereo"}, {"mono", "mono"}, {"5.1", "5.1"}, {"7.1", "7.1"} };
    static const StrOpt kMpvSubA[]  = { {"fuzzy", "fuzzy"}, {"exact", "exact"}, {"all", "all"}, {"no", "no"} };
    static const StrOpt kMpvAss[]   = { {"no", "no"}, {"scale", "scale"}, {"force", "force"}, {"strip", "strip"} };
    static const StrOpt kAspect[]   = { {"", "Default"}, {"16:9", "16:9"}, {"4:3", "4:3"}, {"1:1", "1:1"}, {"16:10", "16:10"}, {"2.35:1", "2.35:1"}, {"2.39:1", "2.39:1"}, {"21:9", "21:9"} };
    static const StrOpt kCrop[]     = { {"", "Default"}, {"16:9", "16:9"}, {"4:3", "4:3"}, {"1:1", "1:1"}, {"16:10", "16:10"}, {"2.35:1", "2.35:1"} };

    if (strcmp(name, "avcodec-hw") == 0)                  { opts = kHwdec;     count = 5; }
    else if (strcmp(name, "deinterlace-mode") == 0)       { opts = kDeintMode; count = 7; }
    else if (strcmp(name, "snapshot-format") == 0 ||
             strcmp(name, "mpv-screenshot-format") == 0)  { opts = kShotFmt;   count = 4; }
    else if (strcmp(name, "vout") == 0)                   { opts = kVout;      count = 4; }
    else if (strcmp(name, "aout") == 0)                   { opts = kAout;      count = 2; }
    else if (strcmp(name, "audio-replay-gain-mode") == 0) { opts = kReplay;    count = 3; }
    else if (strcmp(name, "subsdec-encoding") == 0)       { opts = kSubEnc;    count = 6; }
    else if (strcmp(name, "audio-visual") == 0)           { opts = kVisu;      count = 1; }
    else if (strcmp(name, "mpv-vo") == 0)                 { opts = kMpvVo;     count = 4; }
    else if (strcmp(name, "mpv-gpu-api") == 0)            { opts = kMpvApi;    count = 4; }
    else if (strcmp(name, "mpv-hwdec") == 0)              { opts = kMpvHwdec;  count = 7; }
    else if (strcmp(name, "mpv-profile") == 0)            { opts = kMpvProf;   count = 4; }
    else if (strcmp(name, "mpv-scale") == 0)              { opts = kMpvScale;  count = 8; }
    else if (strcmp(name, "mpv-cscale") == 0)             { opts = kMpvCScale; count = 5; }
    else if (strcmp(name, "mpv-dscale") == 0)             { opts = kMpvDScale; count = 5; }
    else if (strcmp(name, "mpv-tscale") == 0)             { opts = kMpvTScale; count = 5; }
    else if (strcmp(name, "mpv-tone-mapping") == 0)       { opts = kMpvTM;     count = 8; }
    else if (strcmp(name, "mpv-video-sync") == 0)         { opts = kMpvSync;   count = 5; }
    else if (strcmp(name, "mpv-framedrop") == 0)          { opts = kMpvDrop;   count = 4; }
    else if (strcmp(name, "mpv-dither-depth") == 0)       { opts = kMpvDith;   count = 4; }
    else if (strcmp(name, "mpv-nvidia-vsr-mode") == 0)    { opts = kMpvVsr;    count = 3; }
    else if (strcmp(name, "mpv-audio-channels") == 0)     { opts = kMpvCh;     count = 6; }
    else if (strcmp(name, "mpv-sub-auto") == 0)           { opts = kMpvSubA;   count = 4; }
    else if (strcmp(name, "mpv-sub-ass-override") == 0)   { opts = kMpvAss;    count = 4; }
    else if (strcmp(name, "aspect-ratio") == 0)           { opts = kAspect;    count = 8; }
    else if (strcmp(name, "crop") == 0)                   { opts = kCrop;      count = 6; }

    if (count > 0 && opts) {
        *values = (char **)malloc(sizeof(char *) * count);
        *texts  = (char **)malloc(sizeof(char *) * count);
        for (ssize_t i = 0; i < count; i++) {
            (*values)[i] = strdup(opts[i].val);
            (*texts)[i]  = strdup(opts[i].label);
        }
        return count;
    }
    *values = nullptr;
    *texts = nullptr;
    return 0;
}

int config_SaveConfigFile(vlc_object_t *)
{
    QMutexLocker lk(&g_cfgMutex);
    if (g_settings) g_settings->sync();
    return VLC_SUCCESS;
}

void config_ResetAll(vlc_object_t *)
{
    QMutexLocker lk(&g_cfgMutex);
    if (g_settings) g_settings->clear();
}

int config_ExistIntf(vlc_object_t *, const char *) { return 0; }
void config_AddIntf(vlc_object_t *, const char *) {}
void config_RemoveIntf(vlc_object_t *, const char *) {}

const char *config_CategoryNameGet(int cat)
{
    switch (cat) {
        case CAT_INTERFACE: return "Interface";
        case CAT_AUDIO: return "Audio";
        case CAT_VIDEO: return "Video";
        case CAT_INPUT: return "Input / Codecs";
        case CAT_SOUT: return "Stream output";
        case CAT_PLAYLIST: return "Playlist";
        case CAT_ADVANCED: return "Advanced";
        case SUBCAT_INTERFACE_GENERAL: return "Interface";
        case SUBCAT_INTERFACE_MAIN: return "Main interfaces";
        case SUBCAT_AUDIO_GENERAL: return "Audio";
        case SUBCAT_AUDIO_AFILTER: return "Filters & Loudnorm";
        case SUBCAT_VIDEO_GENERAL: return "Video";
        case SUBCAT_VIDEO_VOUT: return "NVIDIA RTX VSR & mpv Renderer";
        case SUBCAT_VIDEO_VFILTER: return "Color & Filters";
        case SUBCAT_VIDEO_SUBPIC: return "Subtitles / OSD (libass)";
        case SUBCAT_INPUT_GENERAL: return "Cache & Streaming (yt-dlp)";
        case SUBCAT_PLAYLIST_GENERAL: return "Playlist";
        case SUBCAT_ADVANCED_MISC: return "Advanced (mpv Engine)";
        default: return "General";
    }
}

const char *config_CategoryHelpGet(int cat)
{
    switch (cat) {
        case SUBCAT_VIDEO_VOUT:
            return "Configure NVIDIA RTX Video Super Resolution, RTX Video HDR, mpv GPU renderer, and scalers. Changes to vo / GPU API take full effect after restart.";
        case SUBCAT_VIDEO_SUBPIC:
            return "Configure libass subtitle rendering, styling, auto-loading, and OSD options backed by libmpv.";
        case SUBCAT_INPUT_GENERAL:
            return "Configure demuxer cache, read-ahead buffering, hardware decoding, and yt-dlp streaming quality.";
        case SUBCAT_AUDIO_AFILTER:
            return "Configure loudness normalization, equalizer, and custom FFmpeg/mpv audio filter chains.";
        case SUBCAT_ADVANCED_MISC:
            return "Only functional options backed by libmpv or the Qt UI are listed here.";
        default:
            return "";
    }
}

char *config_GetUserDir(vlc_userdir_t type)
{
    QStandardPaths::StandardLocation loc = QStandardPaths::HomeLocation;
    switch (type) {
        case VLC_CONFIG_DIR: loc = QStandardPaths::AppConfigLocation; break;
        case VLC_DATA_DIR:   loc = QStandardPaths::AppDataLocation; break;
        case VLC_CACHE_DIR:  loc = QStandardPaths::CacheLocation; break;
        case VLC_DESKTOP_DIR: loc = QStandardPaths::DesktopLocation; break;
        case VLC_DOWNLOAD_DIR: loc = QStandardPaths::DownloadLocation; break;
        case VLC_DOCUMENTS_DIR: loc = QStandardPaths::DocumentsLocation; break;
        case VLC_MUSIC_DIR:  loc = QStandardPaths::MusicLocation; break;
        case VLC_PICTURES_DIR: loc = QStandardPaths::PicturesLocation; break;
        case VLC_VIDEOS_DIR: loc = QStandardPaths::MoviesLocation; break;
        default: loc = QStandardPaths::HomeLocation; break;
    }
    QString dir = QStandardPaths::writableLocation(loc);
    if (dir.isEmpty()) dir = QDir::homePath();
    QDir().mkpath(dir);
    return strdup(dir.toUtf8().constData());
}

char *config_GetDataDir(void)
{
    return strdup(QCoreApplication::applicationDirPath().toUtf8().constData());
}
char *config_GetLibDir(void) { return config_GetDataDir(); }
char *config_GetSysPath(vlc_userdir_t type, const char *filename)
{
    char *dir = config_GetUserDir(type);
    if (!filename) return dir;
    QString full = QString::fromUtf8(dir) + "/" + QString::fromUtf8(filename);
    free(dir);
    return strdup(full.toUtf8().constData());
}

/* ==================== Modules (minimal stubs) ==================== */
#undef module_need
#undef module_unneed
static module_t g_mainMod = { "main", "VLC-mpv", "VLC-mpv (libmpv engine)", "libmpv backend", "core", 100 };

module_t *module_need(vlc_object_t *, const char *, const char *, bool) { return nullptr; }
void module_unneed(vlc_object_t *, module_t *) {}
bool module_exists(const char *) { return false; }
module_t *module_find(const char *) { return nullptr; }
module_t **module_list_get(size_t *n) { if (n) *n = 0; return nullptr; }
void module_list_free(module_t **) {}
bool module_provides(const module_t *, const char *) { return false; }
const char *module_get_object(const module_t *m) { return m ? m->psz_object_name : "mpv"; }
const char *module_get_name(const module_t *m, bool long_name) { return m ? (long_name ? m->psz_longname : m->psz_shortname) : "mpv"; }
const char *module_GetLongName(const module_t *m) { return m ? m->psz_longname : "mpv"; }
const char *module_get_help(const module_t *m) { return m ? m->psz_help : ""; }
const char *module_get_capability(const module_t *m) { return m ? m->psz_capability : ""; }
int module_get_score(const module_t *m) { return m ? m->i_score : 0; }
module_t *module_get_main(void) { return &g_mainMod; }
static QVector<module_config_t> g_advPrefsTable;
static QHash<int, QByteArray> g_advPrefsStrings;

static void adv_add_cat(int cat) {
    module_config_t c{};
    c.i_type = CONFIG_CATEGORY;
    c.value.i = cat;
    g_advPrefsTable.append(c);
}

static void adv_add_subcat(int subcat) {
    module_config_t c{};
    c.i_type = CONFIG_SUBCATEGORY;
    c.value.i = subcat;
    g_advPrefsTable.append(c);
}

static void adv_add_sec(const char *title) {
    module_config_t c{};
    c.i_type = CONFIG_SECTION;
    c.psz_text = const_cast<char *>(title);
    g_advPrefsTable.append(c);
}

static void adv_add_opt(const char *name, bool hasList = false, uint8_t typeOverride = 0) {
    auto it = g_configItems.find(name);
    if (it == g_configItems.end()) return;
    module_config_t c = *it.value();
    if (typeOverride != 0) c.i_type = typeOverride;
    if (hasList) {
        if (IsConfigStringType(c.i_type)) c.list.psz_cb = "cb";
        else if (IsConfigIntegerType(c.i_type)) c.list.i_cb = "cb";
    }
    g_advPrefsTable.append(c);
}

static void adv_sync_values() {
    for (int i = 0; i < g_advPrefsTable.size(); i++) {
        module_config_t &c = g_advPrefsTable[i];
        if (!CONFIG_ITEM(c.i_type) || !c.psz_name) continue;
        if (g_settings && g_settings->contains(c.psz_name)) {
            if (IsConfigIntegerType(c.i_type))
                c.value.i = g_settings->value(c.psz_name).toLongLong();
            else if (IsConfigFloatType(c.i_type))
                c.value.f = g_settings->value(c.psz_name).toFloat();
            else if (IsConfigStringType(c.i_type)) {
                g_advPrefsStrings[i] = g_settings->value(c.psz_name).toString().toUtf8();
                c.value.psz = g_advPrefsStrings[i].data();
            }
        } else {
            auto it = g_configItems.find(c.psz_name);
            if (it != g_configItems.end()) {
                c.value = it.value()->value;
                if (IsConfigStringType(c.i_type) && c.value.psz) {
                    g_advPrefsStrings[i] = QByteArray(c.value.psz);
                    c.value.psz = g_advPrefsStrings[i].data();
                }
            }
        }
    }
}

module_config_t *module_config_get(const module_t *m, unsigned *n)
{
    if (m != &g_mainMod) {
        if (n) *n = 0;
        return nullptr;
    }
    QMutexLocker lk(&g_cfgMutex);
    if (g_advPrefsTable.isEmpty()) {
        g_advPrefsTable.reserve(128);

        /* Interface */
        adv_add_cat(CAT_INTERFACE);
        adv_add_subcat(SUBCAT_INTERFACE_GENERAL);
        adv_add_sec("Appearance && Window");
        adv_add_opt("qt-dark-palette");
        adv_add_opt("vlc-mpv-follow-system-theme");
        adv_add_opt("qt-video-autoresize");
        adv_add_opt("qt-fs-controller");
        adv_add_opt("qt-pause-minimized");
        adv_add_opt("qt-system-tray");
        adv_add_opt("qt-minimal-view");
        adv_add_opt("qt-notification", true);
        adv_add_opt("qt-auto-raise", true);
        adv_add_sec("Continue Watching && History");
        adv_add_opt("qt-recentplay");
        adv_add_opt("qt-continue", true);
        adv_add_opt("vlc-mpv-resume-timeout");
        adv_add_opt("qt-max-volume");

        /* Audio */
        adv_add_cat(CAT_AUDIO);
        adv_add_subcat(SUBCAT_AUDIO_GENERAL);
        adv_add_sec("Output && Playback");
        adv_add_opt("mpv-audio-channels", true);
        adv_add_opt("mpv-audio-pitch-correction");
        adv_add_opt("mpv-audio-exclusive");
        adv_add_opt("volume-save");
        adv_add_opt("audio-language");
        adv_add_opt("qt-max-volume");
        adv_add_subcat(SUBCAT_AUDIO_AFILTER);
        adv_add_sec("Filters && Normalization");
        adv_add_opt("mpv-loudnorm");
        adv_add_opt("equalizer-enable");
        adv_add_opt("equalizer-preamp");
        adv_add_opt("equalizer-bands");
        adv_add_opt("mpv-custom-af");

        /* Video */
        adv_add_cat(CAT_VIDEO);
        adv_add_subcat(SUBCAT_VIDEO_GENERAL);
        adv_add_sec("Display && Geometry");
        adv_add_opt("fullscreen");
        adv_add_opt("video-on-top");
        adv_add_opt("autoscale");
        adv_add_opt("aspect-ratio", true);
        adv_add_opt("crop", true);
        adv_add_opt("deinterlace", true);
        adv_add_opt("deinterlace-mode", true);
        adv_add_opt("mpv-panscan");
        adv_add_opt("mpv-rotate", true);
        adv_add_opt("mpv-flip-h");
        adv_add_opt("mpv-flip-v");
        adv_add_opt("mpv-sharpen");
        adv_add_opt("mpv-custom-vf");
        adv_add_sec("Screenshots");
        adv_add_opt("mpv-screenshot-format", true);
        adv_add_opt("mpv-screenshot-dir", false, CONFIG_ITEM_DIRECTORY);
        adv_add_opt("mpv-screenshot-template");

        adv_add_subcat(SUBCAT_VIDEO_VOUT);
        adv_add_sec("NVIDIA RTX Video Super Resolution && Video HDR");
        adv_add_opt("mpv-nvidia-vsr-auto");
        adv_add_opt("mpv-nvidia-vsr-upscale-only");
        adv_add_opt("mpv-nvidia-vsr-scale");
        adv_add_opt("mpv-nvidia-vsr-mode", true);
        adv_add_opt("mpv-nvidia-true-hdr");
        adv_add_sec("mpv GPU Renderer && Scaling");
        adv_add_opt("mpv-vo", true);
        adv_add_opt("mpv-gpu-api", true);
        adv_add_opt("mpv-hwdec", true);
        adv_add_opt("mpv-profile", true);
        adv_add_opt("mpv-scale", true);
        adv_add_opt("mpv-cscale", true);
        adv_add_opt("mpv-dscale", true);
        adv_add_opt("mpv-tscale", true);
        adv_add_opt("mpv-tone-mapping", true);
        adv_add_opt("mpv-video-sync", true);
        adv_add_opt("mpv-framedrop", true);
        adv_add_opt("mpv-dither-depth", true);
        adv_add_opt("mpv-deband");
        adv_add_opt("mpv-interpolation");
        adv_add_opt("mpv-hdr-compute-peak");
        adv_add_opt("mpv-target-colorspace-hint");
        adv_add_opt("mpv-icc-profile-auto");
        adv_add_opt("mpv-glsl-shaders");

        adv_add_subcat(SUBCAT_VIDEO_SUBPIC);
        adv_add_sec("libass Subtitles");
        adv_add_opt("mpv-sub-visibility");
        adv_add_opt("mpv-sub-scale");
        adv_add_opt("mpv-sub-pos");
        adv_add_opt("mpv-sub-auto", true);
        adv_add_opt("mpv-sub-ass-override", true);
        adv_add_opt("mpv-sub-font", false, CONFIG_ITEM_FONT);
        adv_add_opt("mpv-sub-bold");
        adv_add_opt("mpv-sub-border-size");
        adv_add_opt("mpv-sub-shadow-offset");
        adv_add_opt("sub-language");
        adv_add_opt("subsdec-encoding", true);
        adv_add_sec("On Screen Display (OSD)");
        adv_add_opt("osd");
        adv_add_opt("mpv-osd-level", true);
        adv_add_opt("video-title-show");

        /* Input / Codecs */
        adv_add_cat(CAT_INPUT);
        adv_add_subcat(SUBCAT_INPUT_GENERAL);
        adv_add_sec("Demuxer Cache && Streaming (yt-dlp)");
        adv_add_opt("mpv-cache-mb");
        adv_add_opt("mpv-cache-secs");
        adv_add_opt("mpv-ytdl-format");
        adv_add_sec("Hardware Decoding && Frame Drop");
        adv_add_opt("avcodec-hw", true);
        adv_add_opt("skip-frames");
        adv_add_opt("drop-late-frames");

        /* Playlist */
        adv_add_cat(CAT_PLAYLIST);
        adv_add_subcat(SUBCAT_PLAYLIST_GENERAL);
        adv_add_sec("Playback Behavior");
        adv_add_opt("mpv-keep-open");
        adv_add_opt("loop");
        adv_add_opt("repeat");
        adv_add_opt("random");
        adv_add_opt("playlist-autostart");
        adv_add_opt("qt-recentplay");
        adv_add_opt("qt-continue", true);

        /* Advanced */
        adv_add_cat(CAT_ADVANCED);
        adv_add_subcat(SUBCAT_ADVANCED_MISC);
        adv_add_sec("mpv Engine Diagnostics && Overrides");
        adv_add_opt("mpv-osd-level", true);
        adv_add_opt("mpv-keep-open");
        adv_add_opt("mpv-custom-vf");
        adv_add_opt("mpv-custom-af");
        adv_add_opt("mpv-screenshot-template");
        adv_add_opt("mpv-ytdl-format");
    }
    adv_sync_values();
    if (n) *n = (unsigned)g_advPrefsTable.size();
    return g_advPrefsTable.data();
}
void module_config_free(module_config_t *) {}
bool module_is_main(const module_t *m) { return m == &g_mainMod; }

/* ==================== URL / Charset / Strings ==================== */
char *vlc_uri2path(const char *url)
{
    if (!url) return nullptr;
    QUrl u(QString::fromUtf8(url));
    if (u.isLocalFile())
        return strdup(QDir::toNativeSeparators(u.toLocalFile()).toUtf8().constData());
    return strdup(url);
}

char *vlc_path2uri(const char *path, const char *scheme)
{
    if (!path) return nullptr;
    QString s = QString::fromUtf8(path);
    if (s.contains("://")) return strdup(path);
    if (scheme && strcmp(scheme, "file") != 0)
        return strdup((QString::fromUtf8(scheme) + "://" + s).toUtf8().constData());
    return strdup(QUrl::fromLocalFile(s).toEncoded().constData());
}

char *vlc_uri_decode(char *str)
{
    if (!str) return nullptr;
    QByteArray dec = QByteArray::fromPercentEncoding(str);
    strcpy(str, dec.constData());
    return str;
}
char *vlc_uri_decode_duplicate(const char *str)
{
    if (!str) return nullptr;
    QByteArray dec = QByteArray::fromPercentEncoding(str);
    return strdup(dec.constData());
}
char *vlc_uri_encode(const char *str)
{
    if (!str) return nullptr;
    return strdup(QUrl::toPercentEncoding(QString::fromUtf8(str)).constData());
}

int vlc_UrlParse(vlc_url_t *url, const char *str)
{
    memset(url, 0, sizeof(*url));
    if (!str) return -1;
    QUrl u = QUrl::fromUserInput(QString::fromUtf8(str));
    if (!u.scheme().isEmpty()) url->psz_protocol = strdup(u.scheme().toUtf8().constData());
    if (!u.host().isEmpty()) url->psz_host = strdup(u.host().toUtf8().constData());
    if (u.port() > 0) url->i_port = (unsigned)u.port();
    if (!u.path().isEmpty()) url->psz_path = strdup(u.path().toUtf8().constData());
    if (!u.userName().isEmpty()) url->psz_username = strdup(u.userName().toUtf8().constData());
    if (!u.password().isEmpty()) url->psz_password = strdup(u.password().toUtf8().constData());
    if (!u.query().isEmpty()) url->psz_option = strdup(u.query().toUtf8().constData());
    return 0;
}

void vlc_UrlClean(vlc_url_t *url)
{
    if (!url) return;
    free(url->psz_protocol);
    free(url->psz_username);
    free(url->psz_password);
    free(url->psz_host);
    free(url->psz_path);
    free(url->psz_option);
    free(url->psz_buffer);
    memset(url, 0, sizeof(*url));
}

char *FromWide(const wchar_t *wide)
{
    if (!wide) return nullptr;
    return strdup(QString::fromWCharArray(wide).toUtf8().constData());
}
wchar_t *ToWide(const char *utf8)
{
    if (!utf8) return nullptr;
    QString s = QString::fromUtf8(utf8);
    wchar_t *w = (wchar_t *)calloc(s.size() + 1, sizeof(wchar_t));
    s.toWCharArray(w);
    return w;
}
char *FromLocaleDup(const char *s) { return s ? strdup(s) : nullptr; }
char *ToLocaleDup(const char *s) { return s ? strdup(s) : nullptr; }
char *EnsureUTF8(char *s) { return s; }
double us_atof(const char *s) { return s ? QByteArray(s).toDouble() : 0.0; }
int vlc_strcasecmp_natural(const char *a, const char *b) { return strcasecmp(a ? a : "", b ? b : ""); }
FILE *vlc_fopen(const char *filename, const char *mode)
{
    if (!filename || !mode) return nullptr;
    wchar_t *wf = ToWide(filename);
    wchar_t *wm = ToWide(mode);
    FILE *f = _wfopen(wf, wm);
    free(wf);
    free(wm);
    return f;
}

char *vlc_xml_encode(const char *str)
{
    if (!str) return nullptr;
    QString s = QString::fromUtf8(str).toHtmlEscaped();
    return strdup(s.toUtf8().constData());
}
void vlc_xml_decode(char *) {}
char *str_format(input_thread_t *, input_item_t *it, const char *fmt)
{
    if (!fmt) return strdup("");
    if (it && it->psz_name) return strdup(it->psz_name);
    return strdup(fmt);
}
char *vlc_strfinput(input_thread_t *i, const char *fmt) { return str_format(i, nullptr, fmt); }
char *str_format_meta(input_thread_t *, const char *fmt) { return strdup(fmt ? fmt : ""); }
char *vlc_strftime(const char *tformat)
{
    return strdup(QDateTime::currentDateTime().toString(QString::fromUtf8(tformat ? tformat : "yyyy-MM-dd")).toUtf8().constData());
}

/* ==================== Actions ==================== */
char *vlc_keycode2str(uint_fast32_t, bool) { return strdup(""); }
uint_fast32_t vlc_str2keycode(const char *) { return KEY_UNSET; }
const char *vlc_actions_get_key_name(vlc_action_id_t) { return nullptr; }
vlc_action_id_t vlc_actions_get_id(const char *) { return ACTIONID_NONE; }
size_t vlc_actions_get_keycodes(libvlc_int_t *, const char *, bool, uint_fast32_t **pp)
{
    if (pp) *pp = nullptr;
    return 0;
}

/* ==================== Dialogs ==================== */
#undef vlc_dialog_provider_set_callbacks
#undef vlc_dialog_provider_set_ext_callback
#undef vlc_dialog_display_error

static vlc_dialog_cbs g_dialogCbs{};
static void *g_dialogData = nullptr;

void vlc_dialog_provider_set_callbacks(vlc_object_t *, const vlc_dialog_cbs *cbs, void *data)
{
    if (cbs) g_dialogCbs = *cbs;
    else memset(&g_dialogCbs, 0, sizeof(g_dialogCbs));
    g_dialogData = data;
}
void vlc_dialog_provider_set_ext_callback(vlc_object_t *, void (*)(struct extension_dialog_t *, void *), void *) {}
void vlc_dialog_id_set_context(vlc_dialog_id *, void *) {}
void *vlc_dialog_id_get_context(vlc_dialog_id *) { return nullptr; }
int vlc_dialog_id_post_login(vlc_dialog_id *, const char *, const char *, bool) { return VLC_SUCCESS; }
int vlc_dialog_id_post_action(vlc_dialog_id *, int) { return VLC_SUCCESS; }
int vlc_dialog_id_dismiss(vlc_dialog_id *) { return VLC_SUCCESS; }
int vlc_dialog_display_error(vlc_object_t *, const char *title, const char *fmt, ...)
{
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt ? fmt : "", args);
    va_end(args);
    if (g_dialogCbs.pf_display_error)
        g_dialogCbs.pf_display_error(g_dialogData, title ? title : "Error", buf);
    return VLC_SUCCESS;
}

/* ==================== Interface helpers ==================== */
#undef intf_Eject
int intf_Create(libvlc_int_t *, const char *) { return VLC_SUCCESS; }
int intf_Eject(vlc_object_t *, const char *) { return VLC_SUCCESS; }

} // extern "C"
