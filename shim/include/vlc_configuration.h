#ifndef VLC_CONFIGURATION_H_
#define VLC_CONFIGURATION_H_

#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CONFIG_ITEM_STRING      0x0080
#define CONFIG_ITEM_PASSWORD    0x0081
#define CONFIG_ITEM_RGB         0x0082
#define CONFIG_ITEM_INTEGER     0x0060
#define CONFIG_ITEM_BOOL        0x0061
#define CONFIG_ITEM_FLOAT       0x0070
#define CONFIG_ITEM_LOADFILE    0x008C
#define CONFIG_ITEM_SAVEFILE    0x008D
#define CONFIG_ITEM_DIRECTORY   0x008E
#define CONFIG_ITEM_FONT        0x008F
#define CONFIG_ITEM_MODULE      0x0084
#define CONFIG_ITEM_MODULE_CAT  0x0085
#define CONFIG_ITEM_MODULE_LIST 0x0086
#define CONFIG_ITEM_MODULE_LIST_CAT 0x0087
#define CONFIG_ITEM_KEY         0x0088

#define CONFIG_CATEGORY         0x0002
#define CONFIG_SUBCATEGORY      0x0003
#define CONFIG_SECTION          0x0004
#define CONFIG_HINT_CATEGORY    0x0002
#define CONFIG_HINT_USAGE       0x0005

#define CONFIG_CLASS(x) ((x) & ~0x000F)
#define CONFIG_ITEM(x) (((x) & ~0x000F) != 0)
#define IsConfigStringType(type) (((type) & 0x00F0) == 0x0080)
#define IsConfigIntegerType(type) (((type) & 0x00F0) == 0x0060)
#define IsConfigFloatType(type)   (((type) & 0x00F0) == 0x0070)

typedef union {
    char *psz;
    int64_t i;
    float f;
} module_value_t;

typedef struct module_config_t {
    uint8_t i_type;
    char *psz_type;
    char *psz_name;
    char *psz_text;
    char *psz_longtext;
    module_value_t value;
    module_value_t orig;
    module_value_t min;
    module_value_t max;
    union {
        const char *const *psz;
        const int *i;
        const char *psz_cb;
        const char *i_cb;
    } list;
    const char *const *list_text;
    size_t list_count;
    bool b_internal;
    bool b_unsaveable;
    bool b_safe;
    bool b_removed;
    bool b_advanced;
} module_config_t;

VLC_API int     config_GetType(const char *);
VLC_API int64_t config_GetInt(vlc_object_t *, const char *);
VLC_API void    config_PutInt(vlc_object_t *, const char *, int64_t);
VLC_API float   config_GetFloat(vlc_object_t *, const char *);
VLC_API void    config_PutFloat(vlc_object_t *, const char *, float);
VLC_API char   *config_GetPsz(vlc_object_t *, const char *);
VLC_API void    config_PutPsz(vlc_object_t *, const char *, const char *);
VLC_API ssize_t config_GetIntChoices(vlc_object_t *, const char *, int64_t **, char ***);
VLC_API ssize_t config_GetPszChoices(vlc_object_t *, const char *, char ***, char ***);
VLC_API int     config_SaveConfigFile(vlc_object_t *);
VLC_API void    config_ResetAll(vlc_object_t *);
VLC_API module_config_t *config_FindConfig(const char *);
VLC_API int     config_ExistIntf(vlc_object_t *, const char *);
VLC_API void    config_AddIntf(vlc_object_t *, const char *);
VLC_API void    config_RemoveIntf(vlc_object_t *, const char *);
VLC_API const char *config_CategoryNameGet(int);
VLC_API const char *config_CategoryHelpGet(int);

static inline void config_ChainDestroy(void *c) { (void)c; }
static inline char *config_StringEscape(const char *s) { return s ? strdup(s) : NULL; }

#define config_GetInt(a, b)         config_GetInt(VLC_OBJECT(a), b)
#define config_PutInt(a, b, c)      config_PutInt(VLC_OBJECT(a), b, c)
#define config_GetFloat(a, b)       config_GetFloat(VLC_OBJECT(a), b)
#define config_PutFloat(a, b, c)    config_PutFloat(VLC_OBJECT(a), b, c)
#define config_GetPsz(a, b)         config_GetPsz(VLC_OBJECT(a), b)
#define config_PutPsz(a, b, c)      config_PutPsz(VLC_OBJECT(a), b, c)
#define config_GetIntChoices(a,b,c,d) config_GetIntChoices(VLC_OBJECT(a), b, c, d)
#define config_GetPszChoices(a,b,c,d) config_GetPszChoices(VLC_OBJECT(a), b, c, d)
#define config_SaveConfigFile(a)    config_SaveConfigFile(VLC_OBJECT(a))
#define config_ResetAll(a)          config_ResetAll(VLC_OBJECT(a))
#define config_ExistIntf(a, b)      config_ExistIntf(VLC_OBJECT(a), b)
#define config_AddIntf(a, b)        config_AddIntf(VLC_OBJECT(a), b)
#define config_RemoveIntf(a, b)     config_RemoveIntf(VLC_OBJECT(a), b)

#ifdef __cplusplus
}
#endif

#endif
