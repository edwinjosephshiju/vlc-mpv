#include "app_features.hpp"
#include "mpv_features_dialog.hpp"
#include "mpv_engine.hpp"

#include "qt.hpp"
#include "main_interface.hpp"
#include "input_manager.hpp"
#include "dialogs_provider.hpp"
#include "dialogs/preferences.hpp"
#include "menus.hpp"
#include "actions_manager.hpp"
#include "components/controller.hpp"
#include "components/interface_widgets.hpp"

#include <QApplication>
#include <QStyleFactory>
#include <QPalette>
#include <QColor>
#include <QCursor>
#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QLineEdit>
#include <QTextEdit>
#include <QPlainTextEdit>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QPushButton>
#include <QToolButton>
#include <QSettings>
#include <QDesktopServices>
#include <QUrl>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QMetaObject>

#include <cmath>
#include <algorithm>

namespace {

bool g_darkActive = false;
QPointer<MainInterface> g_mainWin;
intf_thread_t *g_intfPtr = nullptr;
QPointer<MpvStatsDialog> g_statsDlg;
QPointer<MpvConsoleDialog> g_consoleDlg;
QPointer<QAction> g_vsrAction;
QPointer<QAction> g_hdrAction;
QPointer<QAction> g_debandAction;
QPointer<QAction> g_interpAction;
QPointer<QAction> g_loudnormAction;

static void sync_menu_checks()
{
    MpvEngine *eng = vlc_mpv::engine();
    GpuInfo gpu = eng ? eng->gpuInfo() : vlc_mpv::detect_gpu_info();
    if (g_vsrAction) {
        g_vsrAction->setEnabled(gpu.isNvidia);
        g_vsrAction->setChecked(config_GetInt(nullptr, "mpv-nvidia-vsr-auto") != 0 && gpu.isNvidia);
    }
    if (g_hdrAction) {
        g_hdrAction->setEnabled(gpu.isNvidiaRtx);
        g_hdrAction->setChecked(config_GetInt(nullptr, "mpv-nvidia-true-hdr") != 0 && gpu.isNvidiaRtx);
    }
    if (g_debandAction)
        g_debandAction->setChecked(config_GetInt(nullptr, "mpv-deband") != 0);
    if (g_interpAction)
        g_interpAction->setChecked(config_GetInt(nullptr, "mpv-interpolation") != 0);
    if (g_loudnormAction)
        g_loudnormAction->setChecked(config_GetInt(nullptr, "mpv-loudnorm") != 0);
}

static QPalette buildVlc3DarkPalette(const QColor &accentOverride)
{
    QPalette darkPalette;
    static const QColor darkColor  (33, 33, 33);
    static const QColor gray       (75, 75, 75);
    static const QColor lightGray  (138, 138, 138);
    static const QColor baseColor  (18, 18, 18);
    static const QColor linkColor  (255, 168, 81);
    static const QColor shadowColor(12, 12, 12);

    QColor accentColor = accentOverride;
    if (!accentColor.isValid()) {
#ifdef _WIN32
        QSettings dwm("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\DWM", QSettings::NativeFormat);
        QVariant v = dwm.value("AccentColor");
        if (v.isValid()) {
            quint32 abgr = v.toUInt();
            accentColor = QColor(abgr & 0xFF, (abgr >> 8) & 0xFF, (abgr >> 16) & 0xFF);
        }
#endif
        if (!accentColor.isValid())
            accentColor = QColor(42, 130, 218);
    }

    darkPalette.setColor(QPalette::Active, QPalette::Window,          darkColor);
    darkPalette.setColor(QPalette::Active, QPalette::WindowText,      Qt::white);
    darkPalette.setColor(QPalette::Active, QPalette::Base,            baseColor);
    darkPalette.setColor(QPalette::Active, QPalette::AlternateBase,   darkColor);
    darkPalette.setColor(QPalette::Active, QPalette::ToolTipBase,     darkColor);
    darkPalette.setColor(QPalette::Active, QPalette::ToolTipText,     Qt::white);
    darkPalette.setColor(QPalette::Active, QPalette::Button,          darkColor);
    darkPalette.setColor(QPalette::Active, QPalette::ButtonText,      Qt::white);
    darkPalette.setColor(QPalette::Active, QPalette::Text,            Qt::white);
    darkPalette.setColor(QPalette::Active, QPalette::Highlight,       accentColor);
    darkPalette.setColor(QPalette::Active, QPalette::HighlightedText, Qt::white);
    darkPalette.setColor(QPalette::Active, QPalette::Link,            linkColor);
    darkPalette.setColor(QPalette::Active, QPalette::Light,           QColor(58, 58, 58));
    darkPalette.setColor(QPalette::Active, QPalette::Midlight,        QColor(45, 45, 45));
    darkPalette.setColor(QPalette::Active, QPalette::Mid,             QColor(28, 28, 28));
    darkPalette.setColor(QPalette::Active, QPalette::Dark,            QColor(20, 20, 20));
    darkPalette.setColor(QPalette::Active, QPalette::Shadow,          shadowColor);
    darkPalette.setColor(QPalette::Active, QPalette::BrightText,      Qt::red);
#if QT_VERSION >= QT_VERSION_CHECK(5, 12, 0)
    darkPalette.setColor(QPalette::Active, QPalette::PlaceholderText, lightGray);
#endif

    darkPalette.setColor(QPalette::Inactive, QPalette::Window,          darkColor);
    darkPalette.setColor(QPalette::Inactive, QPalette::WindowText,      lightGray);
    darkPalette.setColor(QPalette::Inactive, QPalette::Base,            baseColor);
    darkPalette.setColor(QPalette::Inactive, QPalette::AlternateBase,   darkColor);
    darkPalette.setColor(QPalette::Inactive, QPalette::ToolTipBase,     darkColor);
    darkPalette.setColor(QPalette::Inactive, QPalette::ToolTipText,     Qt::white);
    darkPalette.setColor(QPalette::Inactive, QPalette::Button,          darkColor);
    darkPalette.setColor(QPalette::Inactive, QPalette::ButtonText,      lightGray);
    darkPalette.setColor(QPalette::Inactive, QPalette::Text,            lightGray);
    darkPalette.setColor(QPalette::Inactive, QPalette::Highlight,       accentColor);
    darkPalette.setColor(QPalette::Inactive, QPalette::HighlightedText, lightGray);
    darkPalette.setColor(QPalette::Inactive, QPalette::Light,           QColor(58, 58, 58));
    darkPalette.setColor(QPalette::Inactive, QPalette::Dark,            QColor(20, 20, 20));
    darkPalette.setColor(QPalette::Inactive, QPalette::Shadow,          shadowColor);

    darkPalette.setColor(QPalette::Disabled, QPalette::Window,          darkColor);
    darkPalette.setColor(QPalette::Disabled, QPalette::WindowText,      lightGray);
    darkPalette.setColor(QPalette::Disabled, QPalette::Base,            baseColor);
    darkPalette.setColor(QPalette::Disabled, QPalette::AlternateBase,   darkColor);
    darkPalette.setColor(QPalette::Disabled, QPalette::Button,          baseColor);
    darkPalette.setColor(QPalette::Disabled, QPalette::ButtonText,      gray);
    darkPalette.setColor(QPalette::Disabled, QPalette::Text,            gray);
    darkPalette.setColor(QPalette::Disabled, QPalette::Highlight,       gray);
    darkPalette.setColor(QPalette::Disabled, QPalette::HighlightedText, gray);
    darkPalette.setColor(QPalette::Disabled, QPalette::Light,           darkColor);

    return darkPalette;
}

} // namespace

namespace vlc_mpv {

bool detect_windows_dark_mode()
{
#ifdef _WIN32
    QSettings reg("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", QSettings::NativeFormat);
    return reg.value("AppsUseLightTheme", 1).toInt() == 0;
#else
    return false;
#endif
}

bool is_dark_theme_active()
{
    return g_darkActive;
}

void apply_theme(const QString &mode, const QString &)
{
    bool useDark = false;
    QString m = mode.toLower();
    if (m == "dark") useDark = true;
    else if (m == "light") useDark = false;
    else useDark = detect_windows_dark_mode();

    g_darkActive = useDark;

    if (auto *app = qobject_cast<QApplication *>(QApplication::instance())) {
        /* Keep 100% native VLC 3.x UI/UX — Fusion + built-in dark palette, zero custom QSS */
        app->setStyleSheet(QString());
        if (useDark) {
            if (QStyle *fusion = QStyleFactory::create("Fusion"))
                app->setStyle(fusion);
            app->setPalette(buildVlc3DarkPalette(QColor()));
        } else {
            if (QStyle *win = QStyleFactory::create("windowsvista"))
                app->setStyle(win);
            else if (QStyle *fusion = QStyleFactory::create("Fusion"))
                app->setStyle(fusion);
            app->setPalette(app->style()->standardPalette());
        }
    }
}

void toggle_dark_mode(intf_thread_t *)
{
    bool nextDark = !g_darkActive;
    QString mode = nextDark ? "dark" : "light";
    config_PutInt(nullptr, "vlc-mpv-follow-system-theme", 0);
    config_PutPsz(nullptr, "vlc-mpv-theme", mode.toUtf8().constData());
    config_PutInt(nullptr, "qt-dark-palette", nextDark ? 1 : 0);
    config_SaveConfigFile(nullptr);
    apply_theme(mode);
    if (auto *e = engine())
        e->showOsdText(nextDark ? "Dark Mode: ON" : "Light Mode: ON", 1200);
}

void apply_theme_from_config()
{
    if (config_GetInt(nullptr, "vlc-mpv-follow-system-theme") != 0)
        apply_theme("system");
    else
        apply_theme(config_GetInt(nullptr, "qt-dark-palette") != 0 ? "dark" : "light");
}

void show_mpv_settings_dialog(MainInterface *mi, intf_thread_t *p_intf)
{
    if (!p_intf) return;
    auto *p = new PrefsDialog(mi, p_intf);
    p->openSimpleCategory(SPrefsMpvEngine);
    p->show();
    p->raise();
    p->activateWindow();
}

void show_mpv_stats_dialog(MainInterface *mi, intf_thread_t *p_intf)
{
    if (!g_statsDlg)
        g_statsDlg = new MpvStatsDialog(p_intf, mi);
    if (g_statsDlg->isVisible()) g_statsDlg->hide();
    else { g_statsDlg->show(); g_statsDlg->raise(); }
}

void show_mpv_console_dialog(MainInterface *mi, intf_thread_t *p_intf)
{
    if (!g_consoleDlg)
        g_consoleDlg = new MpvConsoleDialog(p_intf, mi);
    if (g_consoleDlg->isVisible()) g_consoleDlg->hide();
    else { g_consoleDlg->show(); g_consoleDlg->raise(); g_consoleDlg->activateWindow(); }
}

void install_app_features(MainInterface *mi, intf_thread_t *p_intf)
{
    if (!mi) return;
    g_mainWin = mi;
    g_intfPtr = p_intf;

    /* Install global VLC 3.x keyboard & mouse event filter + fullscreen controller mouse watcher */
    auto *filter = new VlcMpvEventFilter(mi, p_intf, mi);
    qApp->installEventFilter(filter);
}

} // namespace vlc_mpv

static void markStaticMenuItem(QAction *act)
{
    if (act)
        act->setData(static_cast<int>(VLCMenuBar::ACTION_STATIC | VLCMenuBar::ACTION_ALWAYS_ENABLED));
}

extern "C" void vlc_mpv_populate_video_menu(QMenu *menu)
{
    if (!menu) return;
    QAction *sep = menu->addSeparator();
    markStaticMenuItem(sep);

    QMenu *rtxMenu = new QMenu("RTX / mpv Rendering", menu);
    markStaticMenuItem(menu->addMenu(rtxMenu));

    MpvEngine *eng = vlc_mpv::engine();
    GpuInfo gpu = eng ? eng->gpuInfo() : vlc_mpv::detect_gpu_info();
    QAction *gpuInfoAct = rtxMenu->addAction(
        QString("GPU: %1%2").arg(gpu.name.isEmpty() ? "Unknown" : gpu.name)
                            .arg(gpu.isNvidiaRtx ? " (RTX VSR Ready)" : ""));
    gpuInfoAct->setEnabled(false);
    rtxMenu->addSeparator();

    g_vsrAction = rtxMenu->addAction("NVIDIA RTX Video Super Resolution\tCtrl+Alt+V");
    g_vsrAction->setCheckable(true);
    g_vsrAction->setEnabled(gpu.isNvidia);
    g_vsrAction->setChecked(config_GetInt(nullptr, "mpv-nvidia-vsr-auto") != 0 && gpu.isNvidia);
    QObject::connect(g_vsrAction, &QAction::triggered, [](bool checked) {
        if (auto *e = vlc_mpv::engine()) {
            double sc = config_GetFloat(nullptr, "mpv-nvidia-vsr-scale");
            char *m = config_GetPsz(nullptr, "mpv-nvidia-vsr-mode");
            bool hdr = config_GetInt(nullptr, "mpv-nvidia-true-hdr") != 0;
            e->setNvidiaVsr(checked, sc > 0 ? sc : 2.0, m ? QString::fromUtf8(m) : "nvidia", hdr);
            free(m);
        }
    });

    g_hdrAction = rtxMenu->addAction("NVIDIA RTX Video HDR");
    g_hdrAction->setCheckable(true);
    g_hdrAction->setEnabled(gpu.isNvidiaRtx);
    g_hdrAction->setChecked(config_GetInt(nullptr, "mpv-nvidia-true-hdr") != 0 && gpu.isNvidiaRtx);
    QObject::connect(g_hdrAction, &QAction::triggered, [](bool checked) {
        if (auto *e = vlc_mpv::engine()) {
            bool vsr = config_GetInt(nullptr, "mpv-nvidia-vsr-auto") != 0;
            double sc = config_GetFloat(nullptr, "mpv-nvidia-vsr-scale");
            char *m = config_GetPsz(nullptr, "mpv-nvidia-vsr-mode");
            e->setNvidiaVsr(vsr, sc > 0 ? sc : 2.0, m ? QString::fromUtf8(m) : "nvidia", checked);
            free(m);
        }
    });

    rtxMenu->addSeparator();

    g_debandAction = rtxMenu->addAction("Debanding Filter");
    g_debandAction->setCheckable(true);
    g_debandAction->setChecked(config_GetInt(nullptr, "mpv-deband") != 0);
    QObject::connect(g_debandAction, &QAction::triggered, [](bool c) {
        config_PutInt(nullptr, "mpv-deband", c ? 1 : 0);
        if (auto *e = vlc_mpv::engine()) {
            e->setPropertyString("deband", c ? "yes" : "no");
            e->showOsdText(c ? "Deband: ON" : "Deband: OFF");
        }
    });

    g_interpAction = rtxMenu->addAction("Motion Interpolation");
    g_interpAction->setCheckable(true);
    g_interpAction->setChecked(config_GetInt(nullptr, "mpv-interpolation") != 0);
    QObject::connect(g_interpAction, &QAction::triggered, [](bool c) {
        config_PutInt(nullptr, "mpv-interpolation", c ? 1 : 0);
        if (auto *e = vlc_mpv::engine()) {
            e->setPropertyString("interpolation", c ? "yes" : "no");
            e->showOsdText(c ? "Interpolation: ON" : "Interpolation: OFF");
        }
    });

    QMenu *tmMenu = rtxMenu->addMenu("HDR Tone Mapping");
    for (const char *tm : {"auto", "bt.2446a", "spline", "bt.2390", "reinhard", "hable", "clip"}) {
        QAction *ta = tmMenu->addAction(tm);
        QObject::connect(ta, &QAction::triggered, [tm]() {
            config_PutPsz(nullptr, "mpv-tone-mapping", tm);
            if (auto *e = vlc_mpv::engine()) {
                e->setPropertyString("tone-mapping", tm);
                e->showOsdText(QString("Tone Mapping: %1").arg(tm));
            }
        });
    }
}

extern "C" void vlc_mpv_populate_audio_menu(QMenu *menu)
{
    if (!menu) return;
    g_loudnormAction = menu->addAction("Audio Loudness Normalization");
    g_loudnormAction->setCheckable(true);
    g_loudnormAction->setChecked(config_GetInt(nullptr, "mpv-loudnorm") != 0);
    markStaticMenuItem(g_loudnormAction);
    QObject::connect(g_loudnormAction, &QAction::triggered, [](bool c) {
        if (auto *e = vlc_mpv::engine()) e->setLoudnorm(c);
    });
}

extern "C" void vlc_mpv_populate_tools_menu(QMenu *menu)
{
    if (!menu) return;
    QMenu *mpvTools = new QMenu("mpv Tools", menu);
    markStaticMenuItem(menu->addMenu(mpvTools));

    QAction *statsAct = mpvTools->addAction("mpv OSD Stats Overlay\tShift+I");
    QObject::connect(statsAct, &QAction::triggered, []() {
        if (auto *e = vlc_mpv::engine()) e->toggleStatsOverlay();
    });
    QAction *statsDlgAct = mpvTools->addAction("mpv Live Stats Window...\tCtrl+Shift+I");
    QObject::connect(statsDlgAct, &QAction::triggered, []() {
        vlc_mpv::show_mpv_stats_dialog(g_mainWin, g_intfPtr);
    });
    QAction *consoleAct = mpvTools->addAction("mpv Command Console...\t`");
    QObject::connect(consoleAct, &QAction::triggered, []() {
        vlc_mpv::show_mpv_console_dialog(g_mainWin, g_intfPtr);
    });
    mpvTools->addSeparator();
    QAction *confAct = mpvTools->addAction("Open mpv.conf...");
    QObject::connect(confAct, &QAction::triggered, []() {
        if (auto *e = vlc_mpv::engine()) {
            QString path = e->userMpvConfPath();
            if (!QFileInfo::exists(path)) {
                QFile f(path);
                if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
                    f.write("# Custom mpv configuration for VLC-mpv\n");
                    f.close();
                }
            }
            QDesktopServices::openUrl(QUrl::fromLocalFile(path));
        }
    });
    markStaticMenuItem(menu->addSeparator());
}

extern "C" void vlc_mpv_on_prefs_saved(void)
{
    vlc_mpv::apply_theme_from_config();
    if (auto *e = vlc_mpv::engine()) {
        e->applyAllSettings();
        e->showOsdText("Preferences saved & applied");
    }
    sync_menu_checks();
}

extern "C" void vlc_mpv_apply_dark_flag(bool dark)
{
    vlc_mpv::apply_theme(dark ? "dark" : "light");
}

extern "C" void vlc_mpv_refresh_media_info(void)
{
    if (auto *e = vlc_mpv::engine()) {
        e->refreshTracks();
        e->refreshMetadata();
        e->updateStats();
    }
}

extern "C" void vlc_mpv_set_fsc_sub_margin(bool visible, int fscHeightPx, int screenHeightPx)
{
    if (auto *e = vlc_mpv::engine())
        e->setSubFscOffset(visible, fscHeightPx, screenHeightPx);
}

/* ==================== VLC 3.x Keyboard & Fullscreen Event Filter ==================== */
VlcMpvEventFilter::VlcMpvEventFilter(MainInterface *mi, intf_thread_t *p_intf, QObject *parent)
    : QObject(parent), m_mi(mi), m_intf(p_intf)
{
    m_fsMouseTimer.setInterval(150);
    connect(&m_fsMouseTimer, &QTimer::timeout, this, &VlcMpvEventFilter::pollFullscreenMouse);
    m_fsMouseTimer.start();
}

bool VlcMpvEventFilter::isTextInputFocused() const
{
    QWidget *fw = QApplication::focusWidget();
    if (!fw) return false;
    return qobject_cast<QLineEdit *>(fw) ||
           qobject_cast<QTextEdit *>(fw) ||
           qobject_cast<QPlainTextEdit *>(fw) ||
           qobject_cast<QAbstractSpinBox *>(fw) ||
           (qobject_cast<QComboBox *>(fw) && static_cast<QComboBox *>(fw)->isEditable());
}

bool VlcMpvEventFilter::isVideoAreaWidget(QObject *obj) const
{
    QWidget *w = qobject_cast<QWidget *>(obj);
    if (!w || !m_mi || w->window() != m_mi) return false;
    if (qobject_cast<QPushButton *>(w) || qobject_cast<QToolButton *>(w) ||
        qobject_cast<QMenuBar *>(w) || qobject_cast<QMenu *>(w) ||
        qobject_cast<QAbstractSpinBox *>(w) || qobject_cast<QLineEdit *>(w) ||
        qobject_cast<QComboBox *>(w))
        return false;
    QString cn = QString::fromLatin1(w->metaObject()->className());
    return cn == "VideoWidget" || cn == "BackgroundWidget" ||
           (w->parentWidget() && QString::fromLatin1(w->parentWidget()->metaObject()->className()) == "VideoWidget");
}

void VlcMpvEventFilter::setVideoFullscreen(bool fs)
{
    if (!m_mi) return;
    m_videoFs = fs;

    auto *fsc = m_mi->getFullscreenControllerWidget();
    vout_thread_t *p_vout = vlc_mpv::engine() ? vlc_mpv::engine()->currentVout() : nullptr;

    if (!fs) {
        m_fsMouseTimer.stop();
        if (fsc) {
            if (p_vout)
                fsc->fullscreenChanged(p_vout, false, 2500);
            QApplication::postEvent(fsc, new IMEvent(IMEvent::FullscreenControlHide));
        }
        vlc_mpv_set_fsc_sub_margin(false, 0, 0);
    }

    /* Queue VLC 3.x's genuine video fullscreen transition so the key event unwinds cleanly first
       (prevents Win32/D3D11 re-entrancy freezes when pressing Esc/F then Space). */
    QMetaObject::invokeMethod(m_mi, "setVideoFullScreen", Qt::QueuedConnection, Q_ARG(bool, fs));

    if (fs && fsc) {
        m_lastCursorPos = QCursor::pos();
        if (p_vout)
            fsc->fullscreenChanged(p_vout, true, 2500);
        /* Show & raise AFTER setVideoFullScreen(true) commits the fullscreen window/D3D11 swap */
        QPointer<FullscreenControllerWidget> safeFsc(fsc);
        QTimer::singleShot(120, this, [this, safeFsc]() {
            if (!m_videoFs || !safeFsc) return;
            QApplication::postEvent(safeFsc, new IMEvent(IMEvent::FullscreenControlShow));
            QApplication::postEvent(safeFsc, new IMEvent(IMEvent::FullscreenControlPlanHide));
        });
        m_fsMouseTimer.start();
    }
    if (m_intf && m_intf->p_sys && m_intf->p_sys->p_playlist)
        vlc_mpv::var_set_internal_bool(VLC_OBJECT(m_intf->p_sys->p_playlist), "fullscreen", fs);
}

void VlcMpvEventFilter::toggleVideoFullscreen()
{
    setVideoFullscreen(!(m_videoFs || m_mi->isFullScreen()));
}

void VlcMpvEventFilter::pollFullscreenMouse()
{
    if (!m_mi || (!m_videoFs && !m_mi->isFullScreen()) || m_mi->menuBar()->isVisible()) return;
    QPoint cur = QCursor::pos();
    if (cur != m_lastCursorPos) {
        m_lastCursorPos = cur;
        if (auto *fsc = m_mi->getFullscreenControllerWidget()) {
            /* Skip re-planning hide if cursor is already hovering over the floating bar */
            if (fsc->isVisible() && fsc->geometry().contains(cur))
                return;
            QApplication::postEvent(fsc, new IMEvent(IMEvent::FullscreenControlShow));
            QApplication::postEvent(fsc, new IMEvent(IMEvent::FullscreenControlPlanHide));
        }
    }
}

bool VlcMpvEventFilter::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::KeyPress) {
        if (handleKeyPress(static_cast<QKeyEvent *>(event)))
            return true;
    } else if (event->type() == QEvent::MouseButtonDblClick && isVideoAreaWidget(watched)) {
        auto *me = static_cast<QMouseEvent *>(event);
        if (me->button() == Qt::LeftButton) {
            toggleVideoFullscreen();
            return true;
        }
    } else if (event->type() == QEvent::Wheel && isVideoAreaWidget(watched)) {
        auto *we = static_cast<QWheelEvent *>(event);
        auto *e = vlc_mpv::engine();
        if (e && we->angleDelta().y() != 0) {
            int dir = we->angleDelta().y() > 0 ? 1 : -1;
            if (we->modifiers() & Qt::ControlModifier) {
                e->adjustSubScale(dir * 0.1);
            } else if (we->modifiers() & Qt::ShiftModifier) {
                e->seekRelativeSec(dir * 5.0);
            } else {
                e->setVolume(e->getVolume() + dir * 0.05f);
            }
            return true;
        }
    }
    return QObject::eventFilter(watched, event);
}

bool VlcMpvEventFilter::handleKeyPress(QKeyEvent *ke)
{
    auto *e = vlc_mpv::engine();
    if (!e || !m_mi) return false;

    const int key = ke->key();
    const Qt::KeyboardModifiers mods = ke->modifiers();
    const bool ctrl = mods & Qt::ControlModifier;
    const bool shift = mods & Qt::ShiftModifier;
    const bool alt = mods & Qt::AltModifier;

    /* mpv Engine specific global shortcuts */
    if (ctrl && alt && key == Qt::Key_V) {
        bool cur = config_GetInt(nullptr, "mpv-nvidia-vsr-auto") != 0;
        double sc = config_GetFloat(nullptr, "mpv-nvidia-vsr-scale");
        char *m = config_GetPsz(nullptr, "mpv-nvidia-vsr-mode");
        bool hdr = config_GetInt(nullptr, "mpv-nvidia-true-hdr") != 0;
        e->setNvidiaVsr(!cur, sc > 0 ? sc : 2.0, m ? QString::fromUtf8(m) : "nvidia", hdr);
        if (g_vsrAction) g_vsrAction->setChecked(!cur && e->gpuInfo().isNvidia);
        free(m);
        return true;
    }
    if (ctrl && alt && key == Qt::Key_P) { vlc_mpv::show_mpv_settings_dialog(m_mi, m_intf); return true; }
    if (ctrl && shift && key == Qt::Key_I) { vlc_mpv::show_mpv_stats_dialog(m_mi, m_intf); return true; }
    if (ctrl && !alt && !shift && key == Qt::Key_D) { vlc_mpv::toggle_dark_mode(m_intf); return true; }

    /* VLC 3.x Ctrl shortcuts (from vlc-3.x/src/libvlc-module.c) */
    if (ctrl && !alt && !shift && key == Qt::Key_Q) { if (DialogsProvider::getInstance()) DialogsProvider::getInstance()->quit(); return true; }
    if (ctrl && !alt && !shift && key == Qt::Key_O) { if (DialogsProvider::getInstance()) DialogsProvider::getInstance()->openFileDialog(); return true; }
    if (ctrl && !alt && !shift && key == Qt::Key_N) { if (DialogsProvider::getInstance()) DialogsProvider::getInstance()->openNetDialog(); return true; }
    if (ctrl && !alt && !shift && key == Qt::Key_L) { m_mi->togglePlaylist(); return true; }
    if (ctrl && !alt && !shift && key == Qt::Key_E) { if (DialogsProvider::getInstance()) DialogsProvider::getInstance()->extendedDialog(); return true; }
    if (ctrl && !alt && !shift && key == Qt::Key_P) { if (DialogsProvider::getInstance()) DialogsProvider::getInstance()->prefsDialog(); return true; }
    if (ctrl && !alt && !shift && key == Qt::Key_I) { if (DialogsProvider::getInstance()) DialogsProvider::getInstance()->mediaInfoDialog(); return true; }
    if (ctrl && !alt && !shift && key == Qt::Key_J) { if (DialogsProvider::getInstance()) DialogsProvider::getInstance()->mediaCodecDialog(); return true; }
    if (ctrl && !alt && !shift && key == Qt::Key_M) { if (DialogsProvider::getInstance()) DialogsProvider::getInstance()->messagesDialog(); return true; }
    if (ctrl && !alt && !shift && key == Qt::Key_T) { if (DialogsProvider::getInstance()) DialogsProvider::getInstance()->gotoTimeDialog(); return true; }
    if (ctrl && !alt && !shift && key == Qt::Key_H) { m_mi->toggleMinimalView(true); return true; }
    if (ctrl && !alt && !shift && key == Qt::Key_W) { if (m_intf && m_intf->p_sys && m_intf->p_sys->p_playlist) playlist_Clear(m_intf->p_sys->p_playlist, false); return true; }
    if (ctrl && !alt && !shift && key == Qt::Key_0) { e->setPropertyDouble("sub-scale", 1.0); e->showOsdText("Subtitle Scale: 100%"); return true; }

    /* Skip single-key/Alt shortcuts while typing, navigating a popup menu, or in another window/dialog */
    if (isTextInputFocused() || QApplication::activePopupWidget()) return false;
    QWidget *aw = QApplication::activeWindow();
    if (aw && aw != m_mi) return false;

    /* Exact VLC 3.x Windows default hotkeys (src/libvlc-module.c) */
    const bool repeat = ke->isAutoRepeat();
    if (key == Qt::Key_Escape) {
        if (repeat) return true;
        if (m_videoFs || m_mi->isFullScreen()) { setVideoFullscreen(false); return true; }
        return false;
    }
    if (!ctrl && !alt && key == Qt::Key_F) { if (!repeat) toggleVideoFullscreen(); return true; }
    if (key == Qt::Key_F11) { if (!repeat) m_mi->toggleInterfaceFullScreen(); return true; }
    if (key == Qt::Key_Space) { if (!repeat) e->togglePause(); return true; }

    /* Seeking: VLC Shift=±3s, Alt=±10s, Ctrl=±60s, Ctrl+Alt=±300s, plain Left/Right=±5s */
    if (key == Qt::Key_Left) {
        if (ctrl && alt) e->seekRelativeSec(-300.0);
        else if (ctrl)   e->seekRelativeSec(-60.0);
        else if (alt)    e->seekRelativeSec(-10.0);
        else if (shift)  e->seekRelativeSec(-3.0);
        else             e->seekRelativeSec(-5.0);
        return true;
    }
    if (key == Qt::Key_Right) {
        if (ctrl && alt) e->seekRelativeSec(300.0);
        else if (ctrl)   e->seekRelativeSec(60.0);
        else if (alt)    e->seekRelativeSec(10.0);
        else if (shift)  e->seekRelativeSec(3.0);
        else             e->seekRelativeSec(5.0);
        return true;
    }

    /* Volume: VLC Ctrl+Up/Down (+ plain Up/Down convenience) with native mpv OSD bar */
    if (key == Qt::Key_Up)   { e->setVolume(e->getVolume() + 0.05f); return true; }
    if (key == Qt::Key_Down) { e->setVolume(e->getVolume() - 0.05f); return true; }
    if (!ctrl && !alt && key == Qt::Key_M) { if (!repeat) e->setMute(!e->getMute()); return true; }

    /* Speed: VLC + / - / = / ] / [ */
    if (!ctrl && !alt && (key == Qt::Key_Plus || (key == Qt::Key_Equal && shift))) { e->setSpeed(e->getSpeed() * 1.25); return true; }
    if (!ctrl && !alt && key == Qt::Key_Minus)        { e->setSpeed(e->getSpeed() / 1.25); return true; }
    if (!ctrl && !alt && key == Qt::Key_Equal)        { e->setSpeed(1.0); return true; }
    if (!ctrl && !alt && key == Qt::Key_BracketRight) { e->setSpeed(e->getSpeed() + 0.1); return true; }
    if (!ctrl && !alt && key == Qt::Key_BracketLeft)  { e->setSpeed(e->getSpeed() - 0.1); return true; }

    /* Playback & navigation */
    if (!ctrl && !alt && !shift && key == Qt::Key_S) { e->stop(); return true; }
    if (!ctrl && !alt && shift && key == Qt::Key_S)  { e->takeSnapshot(); return true; }
    if (!ctrl && !alt && !shift && key == Qt::Key_N) { e->next(); return true; }
    if (!ctrl && !alt && !shift && key == Qt::Key_P) { e->prev(); return true; }
    if (!ctrl && !alt && shift && key == Qt::Key_N)  { e->nextChapter(); return true; }
    if (!ctrl && !alt && shift && key == Qt::Key_P)  { e->prevChapter(); return true; }
    if (!ctrl && !alt && key == Qt::Key_E) { e->frameStep(); return true; }
    if (!ctrl && !alt && key == Qt::Key_T) { e->showProgressOsd(); return true; }
    if (!ctrl && !alt && !shift && key == Qt::Key_L) { e->cycleLoopMode(); return true; }
    if (!ctrl && !alt && !shift && key == Qt::Key_R) {
        if (m_intf && m_intf->p_sys && m_intf->p_sys->p_playlist) {
            bool nr = var_ToggleBool(m_intf->p_sys->p_playlist, "random");
            e->showOsdText(nr ? "Random: ON" : "Random: OFF");
        }
        return true;
    }

    /* Tracks & delays (exact VLC 3.x bindings) */
    if (!ctrl && !alt && key == Qt::Key_B) { e->cycleAudioTrack(); return true; }
    if (!ctrl && !alt && shift && key == Qt::Key_A) { e->cycleAudioDevice(); return true; }
    if (!ctrl && !alt && !shift && key == Qt::Key_V) { e->cycleSubtitleTrack(); return true; }
    if (!ctrl && !alt && shift && key == Qt::Key_V)  { e->toggleSubtitleVisibility(); return true; }
    if (!ctrl && alt && key == Qt::Key_V)            { e->reverseSubtitleTrack(); return true; }
    if (!ctrl && !alt && key == Qt::Key_H) { e->adjustSubDelayMs(50); return true; }
    if (!ctrl && !alt && key == Qt::Key_G) { e->adjustSubDelayMs(-50); return true; }
    if (!ctrl && !alt && key == Qt::Key_K) { e->adjustAudioDelayMs(50); return true; }
    if (!ctrl && !alt && key == Qt::Key_J) { e->adjustAudioDelayMs(-50); return true; }

    /* Video geometry, crop, zoom, deinterlace (exact VLC 3.x bindings) */
    if (!ctrl && !alt && !shift && key == Qt::Key_A) { e->cycleAspectRatio(); return true; }
    if (!ctrl && !alt && !shift && key == Qt::Key_C) { e->cycleCrop(); return true; }
    if (!ctrl && !alt && !shift && key == Qt::Key_O) { e->toggleAutoscale(); return true; }
    if (!ctrl && !alt && !shift && key == Qt::Key_D) { e->cycleDeinterlace(); return true; }
    if (!ctrl && !alt && shift && key == Qt::Key_D)  { e->cycleDeinterlaceMode(); return true; }
    if (!ctrl && !alt && !shift && key == Qt::Key_Z) { e->cycleZoom(); return true; }
    if (!ctrl && !alt && shift && key == Qt::Key_Z)  { e->setZoom(1.0); e->showOsdText("Zoom: 1.0x"); return true; }
    if (!ctrl && alt && key == Qt::Key_1) { e->setZoom(0.25); e->showOsdText("Zoom: 1:4 Quarter"); return true; }
    if (!ctrl && alt && key == Qt::Key_2) { e->setZoom(0.5);  e->showOsdText("Zoom: 1:2 Half"); return true; }
    if (!ctrl && alt && key == Qt::Key_3) { e->setZoom(1.0);  e->showOsdText("Zoom: 1:1 Original"); return true; }
    if (!ctrl && alt && key == Qt::Key_4) { e->setZoom(2.0);  e->showOsdText("Zoom: 2:1 Double"); return true; }

    /* Pixel crop (exact VLC 3.x Alt+R/D/C/F & Shift to uncrop) */
    if (!ctrl && alt && key == Qt::Key_R) { e->adjustPixelCrop(shift ? -8 : 8, 0, 0, 0); return true; }
    if (!ctrl && alt && key == Qt::Key_C) { e->adjustPixelCrop(0, shift ? -8 : 8, 0, 0); return true; }
    if (!ctrl && alt && key == Qt::Key_D) { e->adjustPixelCrop(0, 0, shift ? -8 : 8, 0); return true; }
    if (!ctrl && alt && key == Qt::Key_F) { e->adjustPixelCrop(0, 0, 0, shift ? -8 : 8); return true; }

    /* Fullscreen controller toggle (VLC I) + mpv OSD stats (Shift+I) + console (`) */
    if (!ctrl && !alt && !shift && key == Qt::Key_I) {
        if (m_videoFs && m_mi->getFullscreenControllerWidget())
            m_mi->toggleFSC();
        else
            vlc_mpv::show_mpv_stats_dialog(m_mi, m_intf);
        return true;
    }
    if (!ctrl && !alt && shift && key == Qt::Key_I) { e->toggleStatsOverlay(); return true; }
    if (key == Qt::Key_QuoteLeft || key == Qt::Key_AsciiTilde) { vlc_mpv::show_mpv_console_dialog(m_mi, m_intf); return true; }

    return false;
}
