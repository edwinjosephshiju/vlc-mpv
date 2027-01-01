#ifndef VLC_STRINGS_H_
#define VLC_STRINGS_H_ 1

#include <vlc_common.h>

#ifdef __cplusplus
extern "C" {
#endif

VLC_API char *vlc_xml_encode(const char *str);
VLC_API void  vlc_xml_decode(char *str);
VLC_API char *str_format(input_thread_t *, input_item_t *, const char *fmt);
VLC_API char *vlc_strfinput(input_thread_t *, const char *fmt);
VLC_API char *str_format_meta(input_thread_t *, const char *fmt);
VLC_API char *vlc_strftime(const char *tformat);

static inline char *vlc_b64_encode(const char *s) { return s ? strdup(s) : NULL; }

#ifdef __cplusplus
}
#endif

#endif
