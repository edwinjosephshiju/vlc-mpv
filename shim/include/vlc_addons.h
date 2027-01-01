#ifndef VLC_ADDONS_H_
#define VLC_ADDONS_H_ 1

#include <vlc_common.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum addon_type_t {
    ADDON_UNKNOWN = 0,
    ADDON_EXTENSION,
    ADDON_PLAYLIST_PARSER,
    ADDON_SERVICE_DISCOVERY,
    ADDON_SKIN2,
    ADDON_PLUGIN,
    ADDON_INTERFACE,
    ADDON_META,
    ADDON_OTHER,
    ADDON_TYPE_COUNT
} addon_type_t;

typedef enum addon_state_t {
    ADDON_NOTINSTALLED = 0,
    ADDON_INSTALLING,
    ADDON_INSTALLED,
    ADDON_UNINSTALLING,
} addon_state_t;

typedef uint8_t addon_uuid_t[16];

typedef struct addon_file_t {
    addon_type_t e_filetype;
    char *psz_filename;
    char *psz_download_uri;
} addon_file_t;

typedef struct addon_entry_t {
    addon_uuid_t uuid;
    addon_type_t e_type;
    addon_state_t e_state;
    int i_flags;
    int e_flags;
    char *psz_name;
    char *psz_summary;
    char *psz_description;
    char *psz_author;
    char *psz_source_uri;
    char *psz_image_data;
    char *psz_source_module;
    char *psz_version;
    unsigned long i_downloads;
    int i_score;
    struct {
        int i_alloc;
        int i_size;
        addon_file_t **p_elems;
    } files;
    vlc_mutex_t lock;
} addon_entry_t;

#define ADDON_MANAGEABLE 1
#define ADDON_BROKEN     2
#define ADDON_UPDATABLE  4
#define ADDON_MAX_SCORE  5

struct addons_manager_owner {
    void *sys;
    void (*pf_addon_found)(struct addons_manager_t *, addon_entry_t *);
    void (*pf_discovery_ended)(struct addons_manager_t *);
    void (*pf_addon_changed)(struct addons_manager_t *, addon_entry_t *);
};

struct addons_manager_t {
    struct addons_manager_owner owner;
};

static inline addon_entry_t *addon_entry_Hold(addon_entry_t *e) { return e; }
static inline void addon_entry_Release(addon_entry_t *e) { (void)e; }
static inline char *addons_uuid_to_psz(const addon_uuid_t *u) { (void)u; return strdup(""); }
static inline addons_manager_t *addons_manager_New(vlc_object_t *o, const struct addons_manager_owner *own) { (void)o;(void)own; return NULL; }
static inline void addons_manager_Delete(addons_manager_t *m) { (void)m; }
static inline int addons_manager_Gather(addons_manager_t *m, const char *u) { (void)m;(void)u; return VLC_EGENERIC; }
static inline int addons_manager_LoadCatalog(addons_manager_t *m) { (void)m; return VLC_EGENERIC; }
static inline int addons_manager_Install(addons_manager_t *m, const addon_uuid_t u) { (void)m;(void)u; return VLC_EGENERIC; }
static inline int addons_manager_Remove(addons_manager_t *m, const addon_uuid_t u) { (void)m;(void)u; return VLC_EGENERIC; }

#ifdef __cplusplus
}
#endif

#endif
