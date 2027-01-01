#ifndef VLC_MODULES_H_
#define VLC_MODULES_H_ 1

#include <vlc_common.h>

#ifdef __cplusplus
extern "C" {
#endif

struct module_t {
    const char *psz_object_name;
    const char *psz_shortname;
    const char *psz_longname;
    const char *psz_help;
    const char *psz_capability;
    int i_score;
};

VLC_API module_t *module_need(vlc_object_t *, const char *, const char *, bool);
VLC_API void module_unneed(vlc_object_t *, module_t *);
VLC_API bool module_exists(const char *);
VLC_API module_t *module_find(const char *);
VLC_API module_t **module_list_get(size_t *);
VLC_API void module_list_free(module_t **);
VLC_API bool module_provides(const module_t *, const char *);
VLC_API const char *module_get_object(const module_t *);
VLC_API const char *module_get_name(const module_t *, bool long_name);
VLC_API const char *module_GetLongName(const module_t *);
VLC_API const char *module_get_help(const module_t *);
VLC_API const char *module_get_capability(const module_t *);
VLC_API int module_get_score(const module_t *);
VLC_API module_t *module_get_main(void);
VLC_API module_config_t *module_config_get(const module_t *, unsigned *);
VLC_API void module_config_free(module_config_t *);
VLC_API bool module_is_main(const module_t *);

#define module_need(a,b,c,d) module_need(VLC_OBJECT(a), b, c, d)
#define module_unneed(a,b)   module_unneed(VLC_OBJECT(a), b)
#define module_GetName(m,l)  module_get_name(m,l)

#ifdef __cplusplus
}
#endif

#endif
