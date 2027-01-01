#ifndef VLC_MPV_CONFIG_H_
#define VLC_MPV_CONFIG_H_

/* Generated config.h for standalone VLC 3.0.x Qt UI powered by libmpv */
#define PACKAGE "vlc-mpv"
#define PACKAGE_NAME "VLC-mpv"
#define PACKAGE_VERSION "3.0.21-mpv"
#define PACKAGE_STRING "VLC-mpv 3.0.21-mpv"
#define VERSION "3.0.21-mpv"
#define VERSION_MESSAGE "3.0.21-mpv (VLC 3.x UI + mpv engine)"
#define COPYRIGHT_MESSAGE "VLC 3.x Qt UI (VideoLAN) + mpv playback engine"
#define DOMAIN "vlc"
#define VLC_COMPILE_BY "vlc-mpv"
#define VLC_COMPILE_HOST "windows"
#define VLC_COMPILER "gcc"
#define _REENTRANT 1
#define __STDC_CONSTANT_MACROS 1
#define __STDC_FORMAT_MACROS 1
#define __STDC_LIMIT_MACROS 1
#define HAVE_CONFIG_H 1

/* Windows platform */
#ifndef _WIN32_WINNT
# define _WIN32_WINNT 0x0601
#endif
#ifndef UNICODE
# define UNICODE
#endif
#ifndef _UNICODE
# define _UNICODE
#endif
#ifndef NOMINMAX
# define NOMINMAX
#endif

/* Disable VLC-only features not backed by mpv */
/* #undef UPDATE_CHECK */
/* #undef QT_HAS_X11 */
/* #undef QT_HAS_XCB */
/* #undef HAVE_QT5_X11 */
/* #undef ENABLE_VLM */
/* #undef ENABLE_NLS */

#define MODULE_STRING "qt"
#define VLC_API

#ifndef N_
# define N_(str) (str)
#endif
#ifndef _
# define _(str) (str)
#endif

#include <vlc_common.h>

#endif
