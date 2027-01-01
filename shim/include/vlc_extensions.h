#ifndef VLC_EXTENSIONS_H_
#define VLC_EXTENSIONS_H_ 1

#include <vlc_common.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct extension_t {
    char *psz_name;
    char *psz_title;
    char *psz_author;
    char *psz_version;
    char *psz_url;
    char *psz_description;
    char *psz_shortdescription;
    char *p_icondata;
    int   i_icondata_size;
    void *p_sys;
} extension_t;

struct extensions_manager_t {
    VLC_COMMON_MEMBERS
    module_t *p_module;
    vlc_mutex_t lock;
    struct {
        int i_alloc;
        int i_size;
        extension_t **p_elems;
    } extensions;
    int (*pf_control)(extensions_manager_t *, int, va_list);
};

enum {
    EXTENSION_ACTIVATE = 0,
    EXTENSION_DEACTIVATE,
    EXTENSION_IS_ACTIVATED,
    EXTENSION_HAS_MENU,
    EXTENSION_GET_MENU,
    EXTENSION_TRIGGER_ONLY,
    EXTENSION_TRIGGER,
    EXTENSION_TRIGGER_MENU,
    EXTENSION_SET_INPUT,
    EXTENSION_PLAYING_CHANGED,
    EXTENSION_META_CHANGED,
};

typedef enum extension_dialog_widget_e {
    EXTENSION_WIDGET_LABEL = 0,
    EXTENSION_WIDGET_BUTTON,
    EXTENSION_WIDGET_IMAGE,
    EXTENSION_WIDGET_HTML,
    EXTENSION_WIDGET_TEXT_FIELD,
    EXTENSION_WIDGET_PASSWORD,
    EXTENSION_WIDGET_DROPDOWN,
    EXTENSION_WIDGET_LIST,
    EXTENSION_WIDGET_CHECK_BOX,
    EXTENSION_WIDGET_SPIN_ICON,
} extension_dialog_widget_e;

typedef struct extension_widget_t {
    extension_dialog_widget_e type;
    int id;
    char *psz_text;
    char *psz_name;
    int i_row, i_column, i_row_span, i_col_span;
    int i_horiz_span, i_vert_span;
    int i_spin_loops;
    int i_width, i_height;
    bool b_hide;
    bool b_checked;
    bool b_kill;
    bool b_update;
    void *p_sys_intf;
    struct extension_widget_value_t {
        int i_id;
        char *psz_text;
        bool b_selected;
        struct extension_widget_value_t *p_next;
    } *p_values;
    struct extension_dialog_t *p_dialog;
} extension_widget_t;

typedef struct extension_dialog_t {
    vlc_object_t *p_object;
    char *psz_title;
    int i_width, i_height;
    vlc_mutex_t lock;
    vlc_cond_t cond;
    bool b_hide;
    bool b_kill;
    struct {
        int i_alloc;
        int i_size;
        extension_widget_t **p_elems;
    } widgets;
    void *p_sys_intf;
} extension_dialog_t;

static inline bool extension_IsActivated(extensions_manager_t *m, extension_t *e) { (void)m;(void)e; return false; }
static inline bool extension_TriggerOnly(extensions_manager_t *m, extension_t *e) { (void)m;(void)e; return false; }
static inline bool extension_HasMenu(extensions_manager_t *m, extension_t *e) { (void)m;(void)e; return false; }
static inline int  extension_GetMenu(extensions_manager_t *m, extension_t *e, char ***t, uint16_t **i) { (void)m;(void)e;(void)t;(void)i; return VLC_EGENERIC; }
static inline int  extension_Trigger(extensions_manager_t *m, extension_t *e) { (void)m;(void)e; return VLC_EGENERIC; }
static inline int  extension_Activate(extensions_manager_t *m, extension_t *e) { (void)m;(void)e; return VLC_EGENERIC; }
static inline int  extension_Deactivate(extensions_manager_t *m, extension_t *e) { (void)m;(void)e; return VLC_EGENERIC; }
static inline int  extension_TriggerMenu(extensions_manager_t *m, extension_t *e, uint16_t i) { (void)m;(void)e;(void)i; return VLC_EGENERIC; }
static inline int  extension_SetInput(extensions_manager_t *m, extension_t *e, input_thread_t *i) { (void)m;(void)e;(void)i; return VLC_EGENERIC; }
static inline int  extension_PlayingChanged(extensions_manager_t *m, extension_t *e, int s) { (void)m;(void)e;(void)s; return VLC_EGENERIC; }
static inline int  extension_MetaChanged(extensions_manager_t *m, extension_t *e) { (void)m;(void)e; return VLC_EGENERIC; }
static inline int  extension_WidgetClicked(extension_dialog_t *d, extension_widget_t *w) { (void)d;(void)w; return VLC_EGENERIC; }
static inline int  extension_DialogClosed(extension_dialog_t *d) { (void)d; return VLC_EGENERIC; }
static inline void vlc_ext_dialog_update(extension_dialog_t *d, extension_widget_t *w) { (void)d;(void)w; }

#ifdef __cplusplus
}
#endif

#endif
