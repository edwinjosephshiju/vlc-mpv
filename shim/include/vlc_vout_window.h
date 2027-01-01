#ifndef VLC_VOUT_WINDOW_H_
#define VLC_VOUT_WINDOW_H_ 1

#include <vlc_common.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VOUT_WINDOW_TYPE_INVALID = 0,
    VOUT_WINDOW_TYPE_XID     = 1,
    VOUT_WINDOW_TYPE_HWND    = 2,
    VOUT_WINDOW_TYPE_NSOBJECT = 4,
    VOUT_WINDOW_TYPE_ANDROID_NATIVE = 5,
    VOUT_WINDOW_TYPE_WAYLAND = 6,
};

enum {
    VOUT_WINDOW_STATE_NORMAL = 0,
    VOUT_WINDOW_STATE_ABOVE  = 1,
    VOUT_WINDOW_STATE_BELOW  = 2,
};

enum {
    VOUT_WINDOW_SET_STATE = 0,
    VOUT_WINDOW_SET_SIZE,
    VOUT_WINDOW_SET_FULLSCREEN,
    VOUT_WINDOW_HIDE_MOUSE,
};

enum {
    VOUT_WINDOW_EVENT_RESIZED = 0,
    VOUT_WINDOW_EVENT_CLOSED,
    VOUT_WINDOW_EVENT_MOUSE_MOVED,
    VOUT_WINDOW_EVENT_MOUSE_PRESSED,
    VOUT_WINDOW_EVENT_MOUSE_RELEASED,
    VOUT_WINDOW_EVENT_MOUSE_DOUBLE_CLICK,
};

typedef struct vout_window_cfg_t {
    bool is_standalone;
    bool is_fullscreen;
    unsigned type;
    unsigned width;
    unsigned height;
    int x;
    int y;
} vout_window_cfg_t;

typedef struct vout_window_sys_t vout_window_sys_t;

struct vout_window_t {
    VLC_COMMON_MEMBERS
    unsigned type;
    union {
        void     *hwnd;
        uint32_t  xid;
        void     *nsobject;
        void     *wl;
    } handle;
    union {
        char *x11;
        void *wl;
    } display;
    int (*control)(vout_window_t *, int query, va_list);
    void (*event)(vout_window_t *, int type, va_list);
    vout_window_sys_t *sys;
    struct {
        bool has_hide_mouse;
    } info;
};

VLC_API void vout_window_ReportSize(vout_window_t *, unsigned width, unsigned height);
VLC_API void vout_window_ReportClose(vout_window_t *);
VLC_API void vout_window_ReportMouseMoved(vout_window_t *, int x, int y);
VLC_API void vout_window_ReportMousePressed(vout_window_t *, int button);
VLC_API void vout_window_ReportMouseReleased(vout_window_t *, int button);
VLC_API void vout_window_ReportMouseDoubleClick(vout_window_t *, int button);

/* Mouse buttons */
#define MOUSE_BUTTON_LEFT        0
#define MOUSE_BUTTON_CENTER      1
#define MOUSE_BUTTON_RIGHT       2
#define MOUSE_BUTTON_WHEEL_UP    3
#define MOUSE_BUTTON_WHEEL_DOWN  4
#define MOUSE_BUTTON_WHEEL_LEFT  5
#define MOUSE_BUTTON_WHEEL_RIGHT 6

#ifdef __cplusplus
}
#endif

#endif
