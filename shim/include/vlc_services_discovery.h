#ifndef VLC_SERVICES_DISCOVERY_H_
#define VLC_SERVICES_DISCOVERY_H_ 1

#include <vlc_common.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct services_discovery_descriptor_t {
    char *psz_short_desc;
    char *psz_long_desc;
    char *psz_icon_url;
    char *psz_url;
    int i_capabilities;
} services_discovery_descriptor_t;

#define SD_CAP_SEARCH 0x01
#define SD_CMD_SEARCH 0x01
#define SD_CMD_DESCRIPTOR 0x02

struct services_discovery_t {
    VLC_COMMON_MEMBERS
};

static inline char **vlc_sd_GetNames(vlc_object_t *o, char ***p, int **c)
{
    (void)o;
    if (p) *p = NULL;
    if (c) *c = NULL;
    return NULL;
}
#define vlc_sd_GetNames(a,b,c) vlc_sd_GetNames(VLC_OBJECT(a), b, c)

#ifdef __cplusplus
}
#endif

#endif
