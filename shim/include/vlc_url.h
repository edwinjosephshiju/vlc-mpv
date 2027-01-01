#ifndef VLC_URL_H_
#define VLC_URL_H_ 1

#include <vlc_common.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct vlc_url_t {
    char *psz_protocol;
    char *psz_username;
    char *psz_password;
    char *psz_host;
    unsigned i_port;
    char *psz_path;
    char *psz_option;
    char *psz_buffer;
} vlc_url_t;

VLC_API char *vlc_uri2path(const char *url);
VLC_API char *vlc_path2uri(const char *path, const char *scheme);
VLC_API char *vlc_uri_decode(char *str);
VLC_API char *vlc_uri_decode_duplicate(const char *str);
VLC_API char *vlc_uri_encode(const char *str);
VLC_API int   vlc_UrlParse(vlc_url_t *url, const char *str);
VLC_API void  vlc_UrlClean(vlc_url_t *url);
static inline char *vlc_uri_fixup(const char *str) { return str ? strdup(str) : NULL; }

#ifdef __cplusplus
}
#endif

#endif
