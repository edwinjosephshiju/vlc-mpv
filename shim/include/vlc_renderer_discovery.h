#ifndef VLC_RENDERER_DISCOVERY_H_
#define VLC_RENDERER_DISCOVERY_H_ 1

#include <vlc_common.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VLC_RENDERER_CAN_AUDIO 0x0001
#define VLC_RENDERER_CAN_VIDEO 0x0002

struct vlc_renderer_item_t {
    char *psz_name;
    char *psz_type;
    char *psz_sout;
    char *psz_demux_filter;
    char *psz_icon_uri;
    int i_flags;
};

struct vlc_renderer_discovery_owner {
    void *sys;
    void (*item_added)(struct vlc_renderer_discovery_t *, struct vlc_renderer_item_t *);
    void (*item_removed)(struct vlc_renderer_discovery_t *, struct vlc_renderer_item_t *);
};

struct vlc_renderer_discovery_t {
    VLC_COMMON_MEMBERS
    struct vlc_renderer_discovery_owner owner;
};

static inline vlc_renderer_item_t *vlc_renderer_item_hold(vlc_renderer_item_t *p) { return p; }
static inline void vlc_renderer_item_release(vlc_renderer_item_t *p) { (void)p; }
static inline const char *vlc_renderer_item_name(const vlc_renderer_item_t *p) { return p ? p->psz_name : ""; }
static inline const char *vlc_renderer_item_type(const vlc_renderer_item_t *p) { return p ? p->psz_type : ""; }
static inline const char *vlc_renderer_item_sout(const vlc_renderer_item_t *p) { return p ? p->psz_sout : ""; }
static inline const char *vlc_renderer_item_demux_filter(const vlc_renderer_item_t *p) { return p ? p->psz_demux_filter : ""; }
static inline const char *vlc_renderer_item_icon_uri(const vlc_renderer_item_t *p) { return p ? p->psz_icon_uri : ""; }
static inline int vlc_renderer_item_flags(const vlc_renderer_item_t *p) { return p ? p->i_flags : 0; }
static inline int vlc_rd_get_names(vlc_object_t *o, char ***n, char ***ln) { (void)o; if (n) *n = NULL; if (ln) *ln = NULL; return VLC_EGENERIC; }
#define vlc_rd_get_names(a,b,c) vlc_rd_get_names(VLC_OBJECT(a), b, c)
static inline vlc_renderer_discovery_t *vlc_rd_new(vlc_object_t *o, const char *n, const struct vlc_renderer_discovery_owner *own) { (void)o;(void)n;(void)own; return NULL; }
#define vlc_rd_new(a,b,c) vlc_rd_new(VLC_OBJECT(a), b, c)
static inline void vlc_rd_release(vlc_renderer_discovery_t *rd) { (void)rd; }

#ifdef __cplusplus
}
#endif

#endif
