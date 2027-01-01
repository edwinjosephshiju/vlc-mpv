#ifndef VLC_CHARSET_H_
#define VLC_CHARSET_H_ 1

#include <vlc_common.h>

#ifdef __cplusplus
extern "C" {
#endif

VLC_API char *FromWide(const wchar_t *wide);
VLC_API wchar_t *ToWide(const char *utf8);
VLC_API char *FromLocaleDup(const char *str);
VLC_API char *ToLocaleDup(const char *str);
VLC_API char *EnsureUTF8(char *str);
VLC_API double us_atof(const char *str);
VLC_API int vlc_strcasecmp_natural(const char *a, const char *b);
VLC_API FILE *vlc_fopen(const char *filename, const char *mode);

static inline char *vlc_strcasestr(const char *haystack, const char *needle)
{
    if (!haystack || !needle) return NULL;
    size_t nlen = strlen(needle);
    if (!nlen) return (char *)haystack;
    for (const char *p = haystack; *p; p++) {
        if (strncasecmp(p, needle, nlen) == 0)
            return (char *)p;
    }
    return NULL;
}

#define FromLocale(s) (s)
#define LocaleFree(s) ((void)(s))
#define ToLocale(s)   (s)

#ifdef __cplusplus
}
#endif

#endif
