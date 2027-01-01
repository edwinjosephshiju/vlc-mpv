#include "mpv_engine.hpp"
#include "app_features.hpp"

#include "qt.hpp"
#include "input_manager.hpp"
#include "dialogs_provider.hpp"
#include "actions_manager.hpp"
#include "recents.hpp"
#include "util/qvlcapp.hpp"
#include "main_interface_win32.hpp"

#include <QApplication>
#include <QSettings>
#include <QFileInfo>
#include <QUrl>
#include <QDir>
#include <QSystemTrayIcon>

#ifdef _WIN32
# include <shobjidl.h>
# include <windows.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>

/* Provide VLC Qt UI globals expected by dialogs/menus/components */
bool isDarkPaletteEnabled(intf_thread_t *)
{
    return vlc_mpv::is_dark_theme_active();
}

void applyDarkPalette()
{
    vlc_mpv::apply_theme("dark");
}

void WindowResized(vout_window_t *, const QSize &) {}
void WindowOrphaned(vout_window_t *) {}

int main(int argc, char *argv[])
{
#ifdef _WIN32
    /* Proper Windows taskbar identity & grouping for purple-cone VLC-mpv */
    SetCurrentProcessExplicitAppUserModelID(L"VLC.mpv.MediaPlayer");
#endif
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);

    QVLCApp app(argc, argv);
    app.setQuitOnLastWindowClosed(true);
    app.setApplicationName("VLC-mpv");
    app.setOrganizationName("vlc-mpv");
    app.setApplicationDisplayName("mpv engine");
    app.setWindowIcon(QIcon(":/logo/vlc256.png"));

    vlc_mpv::core_init(&app);

    /* Single source of truth: VLC's built-in "qt-dark-palette" checkbox (or optional follow Windows theme) */
    vlc_mpv::apply_theme_from_config();

    /* Create core VLC-compatible object hierarchy */
    auto *libvlc = (libvlc_int_t *)vlc_object_create(nullptr, sizeof(libvlc_int_t));
    libvlc->psz_object_type = "libvlc";
    libvlc->p_libvlc = libvlc;

    auto *pl = (playlist_t *)vlc_object_create(VLC_OBJECT(libvlc), sizeof(playlist_t));
    pl->psz_object_type = "playlist";
    pl->i_current_index = -1;
    ARRAY_INIT(pl->items);
    ARRAY_INIT(pl->current);

    /* Build root -> playing & media library tree nodes */
    input_item_t *rootItem = input_item_NewExt("", "Root", -1, ITEM_TYPE_NODE, ITEM_LOCAL);
    pl->p_root = (playlist_item_t *)calloc(1, sizeof(playlist_item_t));
    pl->p_root->i_id = 1;
    pl->p_root->p_input = rootItem;
    pl->p_root->i_children = 0;

    input_item_t *playItem = input_item_NewExt("", "Playlist", -1, ITEM_TYPE_NODE, ITEM_LOCAL);
    pl->p_playing = (playlist_item_t *)calloc(1, sizeof(playlist_item_t));
    pl->p_playing->i_id = 2;
    pl->p_playing->p_input = playItem;
    pl->p_playing->p_parent = pl->p_root;
    pl->p_playing->i_children = 0;
    TAB_APPEND(pl->p_root->i_children, pl->p_root->pp_children, pl->p_playing);

    input_item_t *mlItem = input_item_NewExt("", "Media Library", -1, ITEM_TYPE_NODE, ITEM_LOCAL);
    pl->p_media_library = (playlist_item_t *)calloc(1, sizeof(playlist_item_t));
    pl->p_media_library->i_id = 3;
    pl->p_media_library->p_input = mlItem;
    pl->p_media_library->p_parent = pl->p_root;
    pl->p_media_library->i_children = 0;
    TAB_APPEND(pl->p_root->i_children, pl->p_root->pp_children, pl->p_media_library);

    auto *p_intf = (intf_thread_t *)vlc_object_create(VLC_OBJECT(libvlc), sizeof(intf_thread_t));
    p_intf->psz_object_type = "interface";
    p_intf->psz_intf = "qt";
    p_intf->p_sys = new intf_sys_t{};
    p_intf->p_sys->p_app = &app;
    p_intf->p_sys->p_playlist = pl;
    p_intf->p_sys->voutWindowType = VOUT_WINDOW_TYPE_HWND;
    p_intf->p_sys->b_isDialogProvider = false;
    p_intf->p_sys->mainSettings = new QSettings(QSettings::IniFormat, QSettings::UserScope, "vlc-mpv", "vlc-qt-interface");
    p_intf->p_sys->disable_volume_keys = var_InheritBool(p_intf, "qt-disable-volume-keys");

    vlc_mpv::set_main_intf(p_intf);

    /* Create engine object; start event loop AFTER GUI singletons exist on GUI thread */
    MpvEngine engine(p_intf, pl);
    vlc_mpv::set_engine(&engine);

    MainInputManager::getInstance(p_intf);
    DialogsProvider::getInstance(p_intf);
    MainInterfaceWin32 *p_mi = new MainInterfaceWin32(p_intf);
    p_intf->p_sys->p_mi = p_mi;

    /* Install mpv Engine menu, NVIDIA RTX VSR controls, Dark Mode toggle, and global shortcuts */
    vlc_mpv::install_app_features(p_mi, p_intf);

    /* Ensure closing the main window or tray Quit stops playback immediately, hides tray, and exits cleanly */
    QObject::connect(p_mi, &MainInterface::askToQuit, &app, [p_mi, &engine, &app]() {
        if (p_mi) {
            if (p_mi->getSysTray())
                p_mi->getSysTray()->hide();
            p_mi->hide();
        }
        engine.stopPlaybackForQuit();
        app.quit();
    }, Qt::QueuedConnection);

    p_mi->show();
    QApplication::processEvents();
    engine.init();

    /* Load any media paths passed on the command line */
    QStringList args = app.arguments();
    bool first = true;
    for (int i = 1; i < args.size(); i++) {
        QString a = args[i];
        if (a.startsWith("-")) continue;
        QByteArray uri;
        if (a.contains("://")) {
            uri = a.toUtf8();
        } else {
            QFileInfo fi(a);
            uri = QUrl::fromLocalFile(fi.absoluteFilePath()).toEncoded();
        }
        playlist_Add(pl, uri.constData(), first);
        first = false;
    }

    int rc = app.exec();

    /* Hide system tray icon immediately so Windows never leaves ghost cones in the taskbar */
    if (p_mi->getSysTray()) {
        p_mi->getSysTray()->hide();
        QApplication::processEvents();
    }

    /* Capture last saved playback position BEFORE InputManager::delInput() runs VLC's 60s filter */
    engine.saveCurrentResumeTime(true);
    QString resumeUri = engine.lastSavedResumeUri();
    int64_t resumeTimeUs = engine.lastSavedResumeTimeUs();

    /* Clean shutdown (persists volume & resume position, bounded deadline against hung DXGI/D3D11) */
    engine.shutdown();
    bool shutdownTimedOut = engine.didShutdownTimeout();
    vlc_mpv::set_engine(nullptr);

    /* Re-apply exact resume position & flush settings BEFORE tearing down singletons */
    if (!resumeUri.isEmpty() && resumeTimeUs > 0) {
        if (RecentsMRL *rec = RecentsMRL::getInstance(p_intf)) {
            rec->addRecent(resumeUri);
            rec->setTime(resumeUri, resumeTimeUs);
        }
    }
    config_SaveConfigFile(nullptr);

    if (shutdownTimedOut) {
#ifdef _WIN32
        TerminateProcess(GetCurrentProcess(), (UINT)rc);
#else
        _exit(rc);
#endif
    }

    DialogsProvider::killInstance();
    MainInputManager::killInstance();
    ActionsManager::killInstance();
    RecentsMRL::killInstance();

    delete p_mi;
    p_intf->p_sys->p_mi = nullptr;
    delete p_intf->p_sys->mainSettings;
    delete p_intf->p_sys;

    vlc_object_release(p_intf);
    vlc_object_release(pl);
    vlc_object_release(libvlc);
    vlc_mpv::core_shutdown();

    /* All settings, resume history, tray icon, and libmpv state are already flushed and destroyed.
       Bypass Windows LdrShutdownProcess()/nvwgf2umx.dll/libmpv DllMain teardown deadlocks on exit. */
    std::fflush(nullptr);
#ifdef _WIN32
    TerminateProcess(GetCurrentProcess(), (UINT)rc);
#endif
    return rc;
}
