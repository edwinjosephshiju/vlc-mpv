#ifndef VLC_INTERFACE_H_
#define VLC_INTERFACE_H_ 1

#include <vlc_common.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct intf_dialog_args_t {
    int i_arg;
    char *psz_title;
    char *psz_extensions;
    char **psz_results;
    int i_results;
    bool b_save;
    void *p_arg;
    void (*pf_callback)(struct intf_dialog_args_t *);
} intf_dialog_args_t;

struct intf_thread_t {
    VLC_COMMON_MEMBERS
    module_t *p_module;
    intf_sys_t *p_sys;
    void (*pf_show_dialog)(intf_thread_t *, int i_dialog, int i_arg, intf_dialog_args_t *);
    struct input_thread_t *p_input;
    const char *psz_intf;
    vlc_object_t *p_cfg;
};

enum {
    INTF_DIALOG_FILE_SIMPLE = 1,
    INTF_DIALOG_FILE,
    INTF_DIALOG_FILE_GENERIC,
    INTF_DIALOG_DISC,
    INTF_DIALOG_NET,
    INTF_DIALOG_CAPTURE,
    INTF_DIALOG_SAT,
    INTF_DIALOG_DIRECTORY,
    INTF_DIALOG_STREAMWIZARD,
    INTF_DIALOG_WIZARD,
    INTF_DIALOG_PLAYLIST,
    INTF_DIALOG_MESSAGES,
    INTF_DIALOG_FILEINFO,
    INTF_DIALOG_PREFS,
    INTF_DIALOG_BOOKMARKS,
    INTF_DIALOG_EXTENDED,
    INTF_DIALOG_POPUPMENU,
    INTF_DIALOG_AUDIOPOPUPMENU,
    INTF_DIALOG_VIDEOPOPUPMENU,
    INTF_DIALOG_MISCPOPUPMENU,
    INTF_DIALOG_AUDIODELAY,
    INTF_DIALOG_SUBSDELAY,
    INTF_DIALOG_RENDERER,
    INTF_DIALOG_SENDKEY,
    INTF_DIALOG_UPDATEVLC,
    INTF_DIALOG_VLM,
    INTF_DIALOG_EXIT = 99
};

#define EXTENSIONS_AUDIO "*.mp3;*.flac;*.wav;*.ogg;*.opus;*.m4a;*.aac;*.wma;*.ac3;*.dts;*.mka"
#define EXTENSIONS_VIDEO "*.mp4;*.mkv;*.avi;*.mov;*.wmv;*.flv;*.webm;*.ts;*.m2ts;*.mpg;*.mpeg;*.vob;*.ogv"
#define EXTENSIONS_PLAYLIST "*.m3u;*.m3u8;*.pls;*.xspf;*.asx"
#define EXTENSIONS_SUBTITLE "*.srt;*.ass;*.ssa;*.sub;*.vtt;*.idx;*.sup"
#define EXTENSIONS_MEDIA EXTENSIONS_VIDEO ";" EXTENSIONS_AUDIO ";" EXTENSIONS_PLAYLIST

VLC_API int intf_Create(libvlc_int_t *, const char *);
VLC_API int intf_Eject(vlc_object_t *, const char *);
#define intf_Eject(a, b) intf_Eject(VLC_OBJECT(a), b)

/* Console helpers */
static inline int intf_UserStringInput(vlc_object_t *o, const char *t, const char *m, char **r) { (void)o;(void)t;(void)m;(void)r; return VLC_EGENERIC; }

#ifdef __cplusplus
}
#endif

#endif
