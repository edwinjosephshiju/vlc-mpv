#ifndef VLC_PLAYLIST_H_
#define VLC_PLAYLIST_H_

#include <vlc_events.h>
#include <vlc_aout.h>
#include <vlc_input_item.h>
#include <vlc_input.h>

#ifdef __cplusplus
extern "C" {
#endif

TYPEDEF_ARRAY(playlist_item_t *, playlist_item_array_t)

typedef enum {
    PLAYLIST_DBL_FLAG          = 0x04,
    PLAYLIST_RO_FLAG           = 0x08,
    PLAYLIST_SUBITEM_STOP_FLAG = 0x40,
    PLAYLIST_NO_INHERIT_FLAG   = 0x80,
} playlist_item_flags_e;

struct playlist_item_t {
    input_item_t     *p_input;
    playlist_item_t **pp_children;
    playlist_item_t  *p_parent;
    int               i_children;
    unsigned          i_nb_played;
    int               i_id;
    uint8_t           i_flags;
};

typedef enum {
    PLAYLIST_STOPPED = 0,
    PLAYLIST_RUNNING,
    PLAYLIST_PAUSED
} playlist_status_t;

struct playlist_t {
    VLC_COMMON_MEMBERS
    playlist_item_array_t items;
    playlist_item_array_t current;
    int                   i_current_index;
    playlist_item_t      *p_root;
    playlist_item_t       root;
    playlist_item_t      *p_playing;
    playlist_item_t      *p_media_library;
};

#define PLAYLIST_INSERT     0x0001
#define PLAYLIST_APPEND     0x0002
#define PLAYLIST_GO         0x0004
#define PLAYLIST_PREPARSE   0x0008
#define PLAYLIST_SPREPARSE  0x0010
#define PLAYLIST_NO_REBUILD 0x0020
#define PLAYLIST_END        (-666)

#define PLAYLIST_SORT_ALPHA 0x01
#define PLAYLIST_SORT_TITLE_NODES_FIRST 0x02
#define PLAYLIST_SORT_ARTIST 0x03
#define PLAYLIST_SORT_ALBUM 0x04
#define PLAYLIST_SORT_DURATION 0x05
#define PLAYLIST_SORT_TRACK_NUMBER 0x06
#define PLAYLIST_SORT_DESC 0x07
#define PLAYLIST_SORT_URI 0x08
#define PLAYLIST_SORT_GENRE 0x09
#define PLAYLIST_SORT_DATE 0x0A
#define PLAYLIST_SORT_ID 0x0B
#define PLAYLIST_SORT_RATING 0x0C
#define PLAYLIST_SORT_TITLE 0x0D
#define PLAYLIST_SORT_TITLE_NUMERIC 0x0E

enum {
    SORT_ID = 0,
    SORT_TITLE,
    SORT_TITLE_NODES_FIRST,
    SORT_ARTIST,
    SORT_GENRE,
    SORT_RANDOM,
    SORT_DURATION,
    SORT_TITLE_NUMERIC,
    SORT_ALBUM,
    SORT_DESCRIPTION,
    SORT_RATING,
    SORT_DATE,
    SORT_URI,
    SORT_DISC_NUMBER,
    SORT_TRACK_NUMBER
};

#define ORDER_NORMAL 0
#define ORDER_REVERSE 1

#define SD_CAT_INTERNET 1
#define SD_CAT_DEVICES  2
#define SD_CAT_LAN      3
#define SD_CAT_MYCOMPUTER 4

#define pl_Get(a) (a)->p_sys->p_playlist

/* Locking */
VLC_API void playlist_Lock(playlist_t *);
VLC_API void playlist_Unlock(playlist_t *);

/* Playback control */
VLC_API void playlist_Play(playlist_t *);
VLC_API void playlist_Pause(playlist_t *);
VLC_API void playlist_TogglePause(playlist_t *);
VLC_API void playlist_Stop(playlist_t *);
VLC_API void playlist_Prev(playlist_t *);
VLC_API void playlist_Next(playlist_t *);
VLC_API void playlist_Skip(playlist_t *, int i_skips);
VLC_API int  playlist_Control(playlist_t *, int i_query, bool b_locked, ...);
VLC_API int  playlist_Status(playlist_t *);
VLC_API bool playlist_IsEmpty(playlist_t *);
VLC_API input_thread_t *playlist_CurrentInput(playlist_t *);
VLC_API input_item_t *playlist_CurrentInputItem(playlist_t *);
VLC_API playlist_item_t *playlist_CurrentPlayingItem(playlist_t *);
VLC_API int  playlist_CurrentSize(playlist_t *);

/* Volume */
VLC_API float playlist_VolumeGet(playlist_t *);
VLC_API int   playlist_VolumeSet(playlist_t *, float vol);
VLC_API int   playlist_VolumeUp(playlist_t *, int steps, float *volp);
static inline int playlist_VolumeDown(playlist_t *p, int steps, float *volp) { return playlist_VolumeUp(p, -steps, volp); }
VLC_API int   playlist_MuteGet(playlist_t *);
VLC_API int   playlist_MuteSet(playlist_t *, bool mute);
static inline int playlist_MuteToggle(playlist_t *p)
{
    int m = playlist_MuteGet(p);
    return m < 0 ? m : playlist_MuteSet(p, !m);
}
VLC_API audio_output_t *playlist_GetAout(playlist_t *);
VLC_API void playlist_EnableAudioFilter(playlist_t *, const char *name, bool enable);

/* Item management */
VLC_API playlist_item_t *playlist_ItemGetById(playlist_t *, int i_id);
VLC_API playlist_item_t *playlist_ItemGetByInput(playlist_t *, const input_item_t *);
VLC_API int playlist_Add(playlist_t *, const char *psz_uri, bool b_play_now);
VLC_API int playlist_AddExt(playlist_t *, const char *psz_uri, const char *psz_name, bool b_play_now, int i_options, const char *const *ppsz_options, unsigned i_option_flags, bool b_playlist);
VLC_API int playlist_AddInput(playlist_t *, input_item_t *, bool b_play_now, bool b_playlist);
VLC_API playlist_item_t *playlist_NodeAddInput(playlist_t *, input_item_t *, playlist_item_t *p_parent, int i_mode, int i_pos);
VLC_API int playlist_NodeAddCopy(playlist_t *, playlist_item_t *p_item, playlist_item_t *p_parent, int i_pos);
VLC_API playlist_item_t *playlist_NodeCreate(playlist_t *, const char *psz_name, playlist_item_t *p_parent, int i_pos, int i_flags);
VLC_API int playlist_NodeDelete(playlist_t *, playlist_item_t *);
VLC_API int playlist_DeleteFromInput(playlist_t *, input_item_t *, bool b_locked);
VLC_API int playlist_TreeMove(playlist_t *, playlist_item_t *, playlist_item_t *, int i_newpos);
VLC_API int playlist_TreeMoveMany(playlist_t *, int i_items, playlist_item_t **pp_items, playlist_item_t *p_target, int i_newpos);
VLC_API void playlist_Clear(playlist_t *, bool b_locked);
VLC_API int playlist_RecursiveNodeSort(playlist_t *, playlist_item_t *p_node, int i_mode, int i_type);
VLC_API int playlist_LiveSearchUpdate(playlist_t *, playlist_item_t *p_root, const char *psz_string, bool b_recursive);
VLC_API int playlist_Export(playlist_t *, const char *psz_name, bool b_export_all, const char *psz_type);
VLC_API int playlist_Import(playlist_t *, const char *psz_file);
VLC_API int playlist_ViewPlay(playlist_t *, playlist_item_t *p_view, playlist_item_t *p_item);
VLC_API void playlist_SetCurrentMedia(playlist_t *, playlist_item_t *p_item);

/* Playlist queries */
enum playlist_query_e {
    PLAYLIST_PLAY = 0,
    PLAYLIST_VIEWPLAY,
    PLAYLIST_TOGGLE_PAUSE,
    PLAYLIST_PAUSE,
    PLAYLIST_STOP,
    PLAYLIST_SKIP,
    PLAYLIST_NEXT,
    PLAYLIST_PREV,
    PLAYLIST_RESUME,
};

#define pl_Unlocked false
#define pl_Locked   true
#define PL_LOCK   playlist_Lock( THEPL )
#define PL_UNLOCK playlist_Unlock( THEPL )
#define PL_ASSERT_LOCKED playlist_AssertLocked( THEPL )

static inline int playlist_Resume(playlist_t *p) { playlist_Play(p); return VLC_SUCCESS; }
static inline mtime_t playlist_GetNodeDuration(playlist_item_t *p) { (void)p; return 0; }
static inline int playlist_SetRenderer(playlist_t *p, void *r) { (void)p;(void)r; return VLC_SUCCESS; }
static inline playlist_item_t *playlist_ChildSearchName(playlist_item_t *p, const char *n) { (void)p;(void)n; return NULL; }

/* Services discovery */
VLC_API int playlist_ServicesDiscoveryAdd(playlist_t *, const char *psz_name);
VLC_API int playlist_ServicesDiscoveryRemove(playlist_t *, const char *psz_name);
VLC_API bool playlist_IsServicesDiscoveryLoaded(playlist_t *, const char *psz_name);
VLC_API int playlist_ServicesDiscoveryControl(playlist_t *, const char *psz_name, int i_control, ...);

/* Compatibility macros */
#define playlist_AssertLocked(p) ((void)(p))

#ifdef __cplusplus
}
#endif

#endif
