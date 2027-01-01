#ifndef VLC_VOUT_H_
#define VLC_VOUT_H_ 1

#include <vlc_common.h>
#include <vlc_vout_window.h>

#ifdef __cplusplus
extern "C" {
#endif

struct vout_thread_t {
    VLC_COMMON_MEMBERS
};

VLC_API void vout_OSDMessage(vout_thread_t *, int, const char *, ...);
VLC_API void vout_EnableFilter(vout_thread_t *, const char *, bool, bool);
VLC_API int vout_GetSnapshot(vout_thread_t *, void **, void **, void *, const char *, mtime_t);

#define VOUT_SPU_CHANNEL_INVALID (-1)

#ifdef __cplusplus
}
#endif

#endif
