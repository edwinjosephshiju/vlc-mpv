#ifndef VLC_EVENTS_H_
#define VLC_EVENTS_H_ 1

#include <stdint.h>
#include <vlc_meta.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum vlc_event_type_t {
    vlc_InputItemMetaChanged = 0,
    vlc_InputItemSubItemAdded,
    vlc_InputItemSubItemTreeAdded,
    vlc_InputItemDurationChanged,
    vlc_InputItemPreparsedChanged,
    vlc_InputItemNameChanged,
    vlc_InputItemInfoChanged,
    vlc_InputItemErrorWhenReadingChanged,
    vlc_ServicesDiscoveryItemAdded,
    vlc_ServicesDiscoveryItemRemoved,
    vlc_ServicesDiscoveryEnded,
} vlc_event_type_t;

typedef struct vlc_event_t {
    vlc_event_type_t type;
    void *p_obj;
    union {
        struct { vlc_meta_type_t meta_type; } input_item_meta_changed;
        struct { input_item_t *p_new_child; } input_item_subitem_added;
        struct { input_item_node_t *p_root; } input_item_subitem_tree_added;
        struct { mtime_t new_duration; } input_item_duration_changed;
        struct { int new_status; } input_item_preparsed_changed;
        struct { const char *new_name; } input_item_name_changed;
        struct { void *unused; } input_item_info_changed;
        struct { bool new_value; } input_item_error_when_reading_changed;
        struct { input_item_t *p_new_item; const char *psz_category; } services_discovery_item_added;
        struct { input_item_t *p_item; } services_discovery_item_removed;
    } u;
} vlc_event_t;

typedef void (*vlc_event_callback_t)(const vlc_event_t *, void *);

struct vlc_event_manager_t {
    void *p_obj;
    void *p_priv;
};

VLC_API void vlc_event_manager_init(vlc_event_manager_t *p_em, void *p_obj);
VLC_API void vlc_event_manager_fini(vlc_event_manager_t *p_em);
VLC_API int  vlc_event_attach(vlc_event_manager_t *p_em, vlc_event_type_t event_type, vlc_event_callback_t pf_callback, void *p_user_data);
VLC_API void vlc_event_detach(vlc_event_manager_t *p_em, vlc_event_type_t event_type, vlc_event_callback_t pf_callback, void *p_user_data);
VLC_API void vlc_event_send(vlc_event_manager_t *p_em, vlc_event_t *p_event);

#ifdef __cplusplus
}
#endif

#endif
