#ifndef VLC_COMMON_H
#define VLC_COMMON_H 1

#include <stdlib.h>
#include <stdarg.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <limits.h>
#include <errno.h>
#include <math.h>
#include <sys/types.h>
#include <unistd.h>
#include <time.h>

#ifdef _WIN32
# ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
# endif
# include <windows.h>
# include <direct.h>
# ifndef ssize_t
#  include <BaseTsd.h>
# endif
#endif

#ifndef VLC_API
# define VLC_API
#endif
#ifndef VLC_USED
# define VLC_USED __attribute__((warn_unused_result))
#endif
#ifndef VLC_UNUSED
# define VLC_UNUSED(x) (void)(x)
#endif
#ifndef VLC_DEPRECATED
# define VLC_DEPRECATED
#endif
#ifndef VLC_NORETURN
# define VLC_NORETURN __attribute__((noreturn))
#endif
#ifndef VLC_MALLOC
# define VLC_MALLOC
#endif
#ifndef VLC_FORMAT
# define VLC_FORMAT(x,y)
#endif
#ifndef likely
# define likely(p)   __builtin_expect(!!(p), 1)
#endif
#ifndef unlikely
# define unlikely(p) __builtin_expect(!!(p), 0)
#endif
#ifndef vlc_assert_unreachable
# define vlc_assert_unreachable() do { } while (0)
#endif

#ifndef ARRAY_SIZE
# define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))
#endif
#ifndef __MAX
# define __MAX(a, b) (((a) > (b)) ? (a) : (b))
#endif
#ifndef __MIN
# define __MIN(a, b) (((a) < (b)) ? (a) : (b))
#endif
#ifndef VLC_CLIP
# define VLC_CLIP(v, min, max) __MIN(__MAX((v), (min)), (max))
#endif
#ifndef EMPTY_STR
# define EMPTY_STR(str) (!(str) || !*(str))
#endif
#ifndef FREENULL
# define FREENULL(a) do { free(a); (a) = NULL; } while (0)
#endif
#ifndef DIR_SEP
# define DIR_SEP "\\"
# define DIR_SEP_CHAR '\\'
#endif

#define VLC_SUCCESS         (-0)
#define VLC_EGENERIC        (-1)
#define VLC_ENOMEM          (-2)
#define VLC_ETIMEOUT        (-3)
#define VLC_ENOMOD          (-4)
#define VLC_ENOOBJ          (-5)
#define VLC_ENOVAR          (-6)
#define VLC_EBADVAR         (-7)
#define VLC_ENOITEM         (-8)

/* Time types */
typedef int64_t mtime_t;
typedef int64_t vlc_tick_t;
#define CLOCK_FREQ INT64_C(1000000)
#define VLC_TS_INVALID INT64_C(0)
#define VLC_TS_0       INT64_C(1)
#define MSTRTIME_MAX_SIZE 22

static inline int64_t mdate(void)
{
#ifdef _WIN32
    LARGE_INTEGER freq, cnt;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&cnt);
    return (int64_t)((double)cnt.QuadPart * 1000000.0 / (double)freq.QuadPart);
#else
    return 0;
#endif
}

static inline char *secstotimestr(char *psz_buffer, int32_t i_seconds)
{
    if (unlikely(i_seconds < 0))
        i_seconds = 0;
    div_t d = div(i_seconds, 60);
    int i_sec = d.rem;
    d = div(d.quot, 60);
    int i_min = d.rem;
    int i_hour = d.quot;
    if (i_hour)
        snprintf(psz_buffer, MSTRTIME_MAX_SIZE, "%02d:%02d:%02d", i_hour, i_min, i_sec);
    else
        snprintf(psz_buffer, MSTRTIME_MAX_SIZE, "%02d:%02d", i_min, i_sec);
    return psz_buffer;
}

/* FourCC */
typedef uint32_t vlc_fourcc_t;
#define VLC_FOURCC(a, b, c, d) \
    (((uint32_t)(a)) | ((uint32_t)(b) << 8) | ((uint32_t)(c) << 16) | ((uint32_t)(d) << 24))
#define VLC_TWOCC(a, b) ((uint16_t)((a) | ((b) << 8)))

/* Forward declarations */
typedef struct vlc_object_t vlc_object_t;
typedef struct libvlc_int_t libvlc_int_t;
typedef struct intf_thread_t intf_thread_t;
typedef struct intf_sys_t intf_sys_t;
typedef struct playlist_t playlist_t;
typedef struct playlist_item_t playlist_item_t;
typedef struct input_thread_t input_thread_t;
typedef struct input_item_t input_item_t;
typedef struct input_item_node_t input_item_node_t;
typedef struct input_stats_t input_stats_t;
typedef struct input_attachment_t input_attachment_t;
typedef struct vout_thread_t vout_thread_t;
typedef struct vout_window_t vout_window_t;
typedef struct audio_output audio_output_t;
typedef struct aout_instance_t aout_instance_t;
typedef struct decoder_t decoder_t;
typedef struct filter_t filter_t;
typedef struct module_t module_t;
typedef struct module_config_t module_config_t;
typedef struct vlc_meta_t vlc_meta_t;
typedef struct vlc_epg_t vlc_epg_t;
typedef struct vlc_epg_event_t vlc_epg_event_t;
typedef struct vlc_event_manager_t vlc_event_manager_t;
typedef struct vlc_renderer_item_t vlc_renderer_item_t;
typedef struct vlc_renderer_discovery_t vlc_renderer_discovery_t;
typedef struct services_discovery_t services_discovery_t;
typedef struct extensions_manager_t extensions_manager_t;
typedef struct addons_manager_t addons_manager_t;
typedef struct vlm_t vlm_t;
typedef struct vlm_message_t vlm_message_t;
typedef struct config_category_t config_category_t;
typedef struct vlc_log_t vlc_log_t;
typedef struct vlc_dictionary_t vlc_dictionary_t;
typedef struct vlc_list_t vlc_list_t;

typedef struct {
    int i_num;
    int i_den;
} vlc_rational_t;

/* vlc_value_t */
typedef union {
    int64_t  i_int;
    bool     b_bool;
    float    f_float;
    char    *psz_string;
    void    *p_address;
    vlc_list_t *p_list;
    struct { int32_t x; int32_t y; } coords;
} vlc_value_t;

struct vlc_list_t {
    int          i_type;
    int          i_count;
    vlc_value_t *p_values;
};

/* Base object layout */
#define VLC_COMMON_MEMBERS \
    const char *psz_object_type; \
    char *psz_header; \
    int i_flags; \
    bool force; \
    libvlc_int_t *p_libvlc; \
    vlc_object_t *p_parent; \
    vlc_object_t *obj_private; \
    struct { \
        const char *object_type; \
        char *header; \
        int flags; \
        bool force; \
        libvlc_int_t *libvlc; \
        vlc_object_t *parent; \
        bool no_interact; \
    } obj;

struct vlc_object_t {
    VLC_COMMON_MEMBERS
};

struct libvlc_int_t {
    VLC_COMMON_MEMBERS
};

#define VLC_OBJECT(x) ((vlc_object_t *)(x))

/* Object flags */
#define OBJECT_FLAGS_QUIET 0x0002

/* Alloc helpers */
static inline void *vlc_alloc(size_t count, size_t size)
{
    return calloc(count, size);
}
static inline void *vlc_reallocarray(void *ptr, size_t count, size_t size)
{
    return realloc(ptr, count * size);
}
static inline void *xmalloc(size_t len) { return malloc(len); }
static inline void *xcalloc(size_t n, size_t s) { return calloc(n, s); }
static inline char *xstrdup(const char *s) { return s ? strdup(s) : NULL; }

#ifdef __cplusplus
extern "C" {
#endif

/* Object lifecycle */
VLC_API void *vlc_object_create(vlc_object_t *parent, size_t size);
#define vlc_object_create(a, b) vlc_object_create((vlc_object_t *)(a), b)
VLC_API void *vlc_object_hold(vlc_object_t *obj);
VLC_API void vlc_object_release(vlc_object_t *obj);
VLC_API char *vlc_object_get_name(const vlc_object_t *obj);
VLC_API vlc_object_t *vlc_object_find_name(vlc_object_t *obj, const char *name);
VLC_API int vlc_object_alive(vlc_object_t *obj);
VLC_API void libvlc_Quit(libvlc_int_t *);
static inline const char *VLC_CompileBy(void) { return "vlc-mpv"; }
static inline const char *VLC_CompileHost(void) { return "windows"; }
static inline vlc_list_t *vlc_list_children(vlc_object_t *o)
{
    (void)o;
    vlc_list_t *l = (vlc_list_t *)calloc(1, sizeof(vlc_list_t));
    return l;
}
static inline void vlc_list_release(vlc_list_t *l)
{
    if (!l) return;
    free(l->p_values);
    free(l);
}
#define vlc_list_children(x) vlc_list_children(VLC_OBJECT(x))
#define vlc_object_find_name(a, b) vlc_object_find_name(VLC_OBJECT(a), b)
#define vlc_object_hold(x) vlc_object_hold(VLC_OBJECT(x))
#define vlc_object_release(x) vlc_object_release(VLC_OBJECT(x))

/* Logging */
enum vlc_log_type {
    VLC_MSG_INFO = 0,
    VLC_MSG_ERR  = 1,
    VLC_MSG_WARN = 2,
    VLC_MSG_DBG  = 3,
};

struct vlc_log_t {
    uintptr_t i_object_id;
    const char *psz_object_type;
    const char *psz_module;
    const char *psz_header;
};

typedef void (*vlc_log_cb)(void *data, int type, const vlc_log_t *item, const char *fmt, va_list args);
VLC_API void vlc_Log(vlc_object_t *obj, int type, const char *module, const char *fmt, ...);
VLC_API void vlc_LogSet(libvlc_int_t *vlc, vlc_log_cb cb, void *opaque);

#ifndef MODULE_STRING
# define MODULE_STRING "qt"
#endif

#define msg_Generic(p_this, prio, ...) \
    vlc_Log(VLC_OBJECT(p_this), prio, MODULE_STRING, __VA_ARGS__)
#define msg_Info(p_this, ...) msg_Generic(p_this, VLC_MSG_INFO, __VA_ARGS__)
#define msg_Err(p_this, ...)  msg_Generic(p_this, VLC_MSG_ERR,  __VA_ARGS__)
#define msg_Warn(p_this, ...) msg_Generic(p_this, VLC_MSG_WARN, __VA_ARGS__)
#define msg_Dbg(p_this, ...)  msg_Generic(p_this, VLC_MSG_DBG,  __VA_ARGS__)

/* Gettext */
static inline const char *vlc_gettext(const char *msgid) { return msgid; }
static inline const char *vlc_pgettext(const char *ctx, const char *msgid) { (void)ctx; return msgid; }
static inline const char *vlc_ngettext(const char *s, const char *p, unsigned long n) { return (n == 1) ? s : p; }
#define vlc_pgettext(ctx, id) (id)

/* User dirs */
typedef enum vlc_userdir {
    VLC_HOME_DIR,
    VLC_CONFIG_DIR,
    VLC_DATA_DIR,
    VLC_CACHE_DIR,
    VLC_DESKTOP_DIR = 4,
    VLC_DOWNLOAD_DIR,
    VLC_TEMPLATES_DIR,
    VLC_PUBLICSHARE_DIR,
    VLC_DOCUMENTS_DIR,
    VLC_MUSIC_DIR,
    VLC_PICTURES_DIR,
    VLC_VIDEOS_DIR,
} vlc_userdir_t;

VLC_API char *config_GetUserDir(vlc_userdir_t type);
VLC_API char *config_GetDataDir(void);
VLC_API char *config_GetLibDir(void);
VLC_API char *config_GetSysPath(vlc_userdir_t type, const char *filename);

/* C++ helpers used in VLC headers */
#ifdef __cplusplus
}
#endif

#ifdef _WIN32
static inline int vlc_vasprintf(char **strp, const char *fmt, va_list ap)
{
    va_list ap2;
    va_copy(ap2, ap);
    int len = vsnprintf(NULL, 0, fmt, ap2);
    va_end(ap2);
    if (len < 0) return -1;
    *strp = (char *)malloc((size_t)len + 1);
    if (!*strp) return -1;
    return vsnprintf(*strp, (size_t)len + 1, fmt, ap);
}
#ifndef vasprintf
# define vasprintf vlc_vasprintf
#endif
#endif

/* Commonly expected VLC headers included transitively by real vlc_common.h */
#include <vlc_threads.h>
#include <vlc_arrays.h>
#include <vlc_variables.h>
#include <vlc_configuration.h>

#endif
