#ifndef VLC_INPUT_H
#define VLC_INPUT_H 1

#include <vlc_es.h>
#include <vlc_meta.h>
#include <vlc_epg.h>
#include <vlc_events.h>
#include <vlc_input_item.h>
#include <vlc_vout.h>
#include <vlc_vout_osd.h>

#ifdef __cplusplus
extern "C" {
#endif

struct seekpoint_t {
    int64_t i_time_offset;
    char *psz_name;
};

static inline seekpoint_t *vlc_seekpoint_New(void)
{
    seekpoint_t *p = (seekpoint_t *)calloc(1, sizeof(seekpoint_t));
    if (p) p->i_time_offset = -1;
    return p;
}
static inline void vlc_seekpoint_Delete(seekpoint_t *p)
{
    if (!p) return;
    free(p->psz_name);
    free(p);
}

#define INPUT_TITLE_MENU         0x01
#define INPUT_TITLE_INTERACTIVE  0x02

typedef struct input_title_t {
    char *psz_name;
    int64_t i_length;
    unsigned i_flags;
    int i_seekpoint;
    seekpoint_t **seekpoint;
} input_title_t;

static inline input_title_t *vlc_input_title_New(void)
{
    return (input_title_t *)calloc(1, sizeof(input_title_t));
}
static inline void vlc_input_title_Delete(input_title_t *t)
{
    if (!t) return;
    free(t->psz_name);
    for (int i = 0; i < t->i_seekpoint; i++)
        vlc_seekpoint_Delete(t->seekpoint[i]);
    free(t->seekpoint);
    free(t);
}

typedef enum input_state_e {
    INIT_S = 0,
    OPENING_S,
    PLAYING_S,
    PAUSE_S,
    END_S,
    ERROR_S
} input_state_e;

#define INPUT_RATE_DEFAULT  1000
#define INPUT_RATE_MIN      32
#define INPUT_RATE_MAX      32000

typedef enum input_event_type_e {
    INPUT_EVENT_STATE = 0,
    INPUT_EVENT_DEAD,
    INPUT_EVENT_RATE,
    INPUT_EVENT_CAPABILITIES,
    INPUT_EVENT_POSITION,
    INPUT_EVENT_LENGTH,
    INPUT_EVENT_TITLE,
    INPUT_EVENT_CHAPTER,
    INPUT_EVENT_PROGRAM,
    INPUT_EVENT_ES,
    INPUT_EVENT_TELETEXT,
    INPUT_EVENT_RECORD,
    INPUT_EVENT_ITEM_META,
    INPUT_EVENT_ITEM_INFO,
    INPUT_EVENT_ITEM_NAME,
    INPUT_EVENT_ITEM_EPG,
    INPUT_EVENT_STATISTICS,
    INPUT_EVENT_SIGNAL,
    INPUT_EVENT_AUDIO_DELAY,
    INPUT_EVENT_SUBTITLE_DELAY,
    INPUT_EVENT_BOOKMARK,
    INPUT_EVENT_AOUT,
    INPUT_EVENT_VOUT,
    INPUT_EVENT_CACHE,
    INPUT_EVENT_ABORT,
    INPUT_EVENT_TIMES,
} input_event_type_e;

typedef enum input_query_e {
    INPUT_GET_POSITION = 0,
    INPUT_SET_POSITION,
    INPUT_GET_LENGTH,
    INPUT_GET_STATE,
    INPUT_GET_TIME,
    INPUT_SET_TIME,
    INPUT_GET_RATE,
    INPUT_SET_RATE,
    INPUT_GET_CAPABILITIES,
    INPUT_GET_TITLE_INFO,
    INPUT_GET_FULL_TITLE_INFO,
    INPUT_GET_SEEKPOINTS,
    INPUT_GET_BOOKMARK,
    INPUT_GET_BOOKMARKS,
    INPUT_CHANGE_BOOKMARK,
    INPUT_ADD_BOOKMARK,
    INPUT_DEL_BOOKMARK,
    INPUT_SET_BOOKMARK,
    INPUT_CLEAR_BOOKMARKS,
    INPUT_ADD_OPTION,
    INPUT_ADD_INFO,
    INPUT_REPLACE_INFOS,
    INPUT_MERGE_INFOS,
    INPUT_GET_VOUTS,
    INPUT_GET_AOUT,
    INPUT_GET_ES_OBJECTS,
    INPUT_GET_ATTACHMENTS,
    INPUT_GET_ATTACHMENT,
    INPUT_ADD_SLAVE,
    INPUT_ADD_SUBTITLE,
    INPUT_SET_RECORD_STATE,
    INPUT_GET_PCR_SYSTEM,
    INPUT_MODIFY_PCR_SYSTEM,
    INPUT_RESTART_ES,
} input_query_e;

#define INPUT_CAPABILITIES_SEEKABLE    (1 << 0)
#define INPUT_CAPABILITIES_PAUSEABLE   (1 << 1)
#define INPUT_CAPABILITIES_CHANGE_RATE (1 << 2)
#define INPUT_CAPABILITIES_REWINDABLE  (1 << 3)
#define INPUT_CAPABILITIES_RECORDABLE  (1 << 4)

typedef enum input_slave_type_e {
    SLAVE_TYPE_SPU = 0,
    SLAVE_TYPE_AUDIO,
} input_slave_type_e;

struct input_thread_t {
    VLC_COMMON_MEMBERS
    bool b_dead;
    bool b_eof;
    bool b_error;
};

VLC_API input_item_t *input_GetItem(input_thread_t *);
VLC_API int input_Control(input_thread_t *, int i_query, ...);
VLC_API vout_thread_t *input_GetVout(input_thread_t *);
VLC_API audio_output_t *input_GetAout(input_thread_t *);
VLC_API int input_GetEsObjects(input_thread_t *, int i_id, vlc_object_t **pp_decoder, vout_thread_t **pp_vout, audio_output_t **pp_aout);
VLC_API int input_AddSlave(input_thread_t *, enum input_slave_type_e, const char *psz_uri, bool b_forced, bool b_notify, bool b_check_ext);

#define INPUT_UPDATE_TITLE      0x0010
#define INPUT_UPDATE_SEEKPOINT  0x0020
#define INPUT_UPDATE_META       0x0040
#define INPUT_UPDATE_TITLE_LIST 0x0100

#define SUBPIC_TITLE  "Subtitle"
#define INPUT_TITLE   "Title"

#ifdef __cplusplus
}
#endif

#endif
