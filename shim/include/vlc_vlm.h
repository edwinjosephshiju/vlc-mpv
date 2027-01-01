#ifndef VLC_VLM_H_
#define VLC_VLM_H_ 1

#include <vlc_common.h>

#ifdef __cplusplus
extern "C" {
#endif

struct vlm_message_t {
    char *psz_name;
    char *psz_value;
    int i_child;
    struct vlm_message_t **child;
};

struct vlm_t {
    VLC_COMMON_MEMBERS
};

typedef struct vlm_media_t {
    int64_t id;
    char *psz_name;
    bool b_enabled;
    bool b_vod;
    bool b_loop;
} vlm_media_t;

enum vlm_query_e {
    VLM_GET_MEDIAS = 0,
    VLM_GET_MEDIA_ID,
    VLM_GET_MEDIA_INSTANCE_TIME,
    VLM_GET_MEDIA_INSTANCE_LENGTH,
    VLM_GET_MEDIA_INSTANCE_POSITION,
    VLM_CLEAR_MEDIAS,
};

static inline vlm_t *vlm_New(vlc_object_t *o) { (void)o; return NULL; }
static inline void vlm_Delete(vlm_t *v) { (void)v; }
static inline int vlm_ExecuteCommand(vlm_t *v, const char *c, vlm_message_t **m) { (void)v;(void)c; if (m) *m = NULL; return VLC_EGENERIC; }
static inline void vlm_MessageDelete(vlm_message_t *m) { (void)m; }
static inline int vlm_Control(vlm_t *v, int q, ...) { (void)v;(void)q; return VLC_EGENERIC; }

#ifdef __cplusplus
}
#endif

#endif
