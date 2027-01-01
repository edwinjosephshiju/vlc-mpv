#ifndef VLC_VOUT_OSD_H_
#define VLC_VOUT_OSD_H_ 1

#include <vlc_common.h>

#ifdef __cplusplus
extern "C" {
#endif

static inline void vout_OSDSlider(vout_thread_t *v, int c, int p, short t) { (void)v;(void)c;(void)p;(void)t; }
static inline void vout_OSDIcon(vout_thread_t *v, int c, short t) { (void)v;(void)c;(void)t; }

#ifdef __cplusplus
}
#endif

#endif
