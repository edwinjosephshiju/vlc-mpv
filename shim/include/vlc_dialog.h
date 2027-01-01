#ifndef VLC_DIALOG_H_
#define VLC_DIALOG_H_ 1

#include <vlc_common.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct vlc_dialog_id vlc_dialog_id;

typedef enum vlc_dialog_question_type {
    VLC_DIALOG_QUESTION_NORMAL = 0,
    VLC_DIALOG_QUESTION_WARNING,
    VLC_DIALOG_QUESTION_CRITICAL,
} vlc_dialog_question_type;

typedef struct vlc_dialog_cbs {
    void (*pf_display_error)(void *p_data, const char *psz_title, const char *psz_text);
    void (*pf_display_login)(void *p_data, vlc_dialog_id *p_id, const char *psz_title, const char *psz_text, const char *psz_default_username, bool b_ask_store);
    void (*pf_display_question)(void *p_data, vlc_dialog_id *p_id, const char *psz_title, const char *psz_text, vlc_dialog_question_type i_type, const char *psz_cancel, const char *psz_action1, const char *psz_action2);
    void (*pf_display_progress)(void *p_data, vlc_dialog_id *p_id, const char *psz_title, const char *psz_text, bool b_indeterminate, float f_position, const char *psz_cancel);
    void (*pf_cancel)(void *p_data, vlc_dialog_id *p_id);
    void (*pf_update_progress)(void *p_data, vlc_dialog_id *p_id, float f_position, const char *psz_text);
} vlc_dialog_cbs;

struct extension_dialog_t;
VLC_API void vlc_dialog_provider_set_callbacks(vlc_object_t *, const vlc_dialog_cbs *, void *);
VLC_API void vlc_dialog_provider_set_ext_callback(vlc_object_t *, void (*)(struct extension_dialog_t *, void *), void *);
VLC_API void vlc_dialog_id_set_context(vlc_dialog_id *, void *);
VLC_API void *vlc_dialog_id_get_context(vlc_dialog_id *);
VLC_API int  vlc_dialog_id_post_login(vlc_dialog_id *, const char *, const char *, bool);
VLC_API int  vlc_dialog_id_post_action(vlc_dialog_id *, int);
VLC_API int  vlc_dialog_id_dismiss(vlc_dialog_id *);
VLC_API int  vlc_dialog_display_error(vlc_object_t *, const char *title, const char *fmt, ...);

#define vlc_dialog_provider_set_callbacks(a,b,c) vlc_dialog_provider_set_callbacks(VLC_OBJECT(a), b, c)
#define vlc_dialog_provider_set_ext_callback(a,b,c) vlc_dialog_provider_set_ext_callback(VLC_OBJECT(a), b, c)
#define vlc_dialog_display_error(a,b,...) vlc_dialog_display_error(VLC_OBJECT(a), b, __VA_ARGS__)

#ifdef __cplusplus
}
#endif

#endif
