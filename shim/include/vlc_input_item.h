#ifndef VLC_INPUT_ITEM_H_
#define VLC_INPUT_ITEM_H_ 1

#include <vlc_meta.h>
#include <vlc_epg.h>
#include <vlc_events.h>
#include <vlc_es.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct info_t {
    char *psz_name;
    char *psz_value;
} info_t;

typedef struct info_category_t {
    char *psz_name;
    int i_infos;
    struct info_t **pp_infos;
} info_category_t;

enum input_item_type_e {
    ITEM_TYPE_UNKNOWN,
    ITEM_TYPE_FILE,
    ITEM_TYPE_DIRECTORY,
    ITEM_TYPE_DISC,
    ITEM_TYPE_CARD,
    ITEM_TYPE_STREAM,
    ITEM_TYPE_PLAYLIST,
    ITEM_TYPE_NODE,
    ITEM_TYPE_NUMBER
};

enum input_item_net_type {
    ITEM_NET_UNKNOWN,
    ITEM_NET,
    ITEM_LOCAL
};

enum input_item_option_e {
    VLC_INPUT_OPTION_TRUSTED = 0x2,
    VLC_INPUT_OPTION_UNIQUE  = 0x100,
};

#define VLC_INPUT_OPTION_NONE 0

struct input_stats_t {
    vlc_mutex_t lock;
    int64_t i_read_packets;
    int64_t i_read_bytes;
    float   f_input_bitrate;
    float   f_average_input_bitrate;
    int64_t i_demux_read_packets;
    int64_t i_demux_read_bytes;
    float   f_demux_bitrate;
    float   f_average_demux_bitrate;
    int64_t i_demux_corrupted;
    int64_t i_demux_discontinuity;
    int64_t i_decoded_audio;
    int64_t i_decoded_video;
    int64_t i_displayed_pictures;
    int64_t i_lost_pictures;
    int64_t i_played_abuffers;
    int64_t i_lost_abuffers;
    int64_t i_sent_packets;
    int64_t i_sent_bytes;
    float   f_send_bitrate;
};

struct input_item_t {
    char *psz_name;
    char *psz_uri;
    int i_options;
    char **ppsz_options;
    uint8_t *optflagv;
    unsigned optflagc;
    mtime_t i_duration;
    int i_categories;
    info_category_t **pp_categories;
    int i_es;
    es_format_t **es;
    input_stats_t *p_stats;
    vlc_meta_t *p_meta;
    int i_epg;
    vlc_epg_t **pp_epg;
    int64_t i_epg_time;
    const vlc_epg_t *p_epg_table;
    vlc_event_manager_t event_manager;
    vlc_mutex_t lock;
    uint8_t i_type;
    bool b_net;
    bool b_error_when_reading;
    int i_preparsed_status;
    int i_refcount;
};

struct input_item_node_t {
    input_item_t *p_item;
    int i_children;
    input_item_node_t **pp_children;
};

typedef enum input_item_meta_request_option_t {
    META_REQUEST_OPTION_NONE = 0x00,
    META_REQUEST_OPTION_SCOPE_LOCAL = 0x01,
    META_REQUEST_OPTION_SCOPE_NETWORK = 0x02,
    META_REQUEST_OPTION_SCOPE_ANY = 0x03,
    META_REQUEST_OPTION_DO_INTERACT = 0x04,
} input_item_meta_request_option_t;

typedef enum input_item_preparsed_status_t {
    ITEM_PREPARSED_STATUS_NONE = 0,
    ITEM_PREPARSED_STATUS_FAILED = 1,
    ITEM_PREPARSED_STATUS_TIMEOUT = 2,
    ITEM_PREPARSED_STATUS_DONE = 3,
} input_item_preparsed_status_t;

VLC_API input_item_t *input_item_NewExt(const char *psz_uri, const char *psz_name, mtime_t i_duration, int type, enum input_item_net_type i_net);
#define input_item_New(a, b) input_item_NewExt(a, b, -1, ITEM_TYPE_UNKNOWN, ITEM_NET_UNKNOWN)
VLC_API input_item_t *input_item_Hold(input_item_t *);
VLC_API void input_item_Release(input_item_t *);
VLC_API input_item_t *input_item_Copy(input_item_t *);
VLC_API void input_item_CopyOptions(input_item_t *p_child, input_item_t *p_parent);
VLC_API int input_item_AddOption(input_item_t *, const char *, unsigned i_flags);
VLC_API int input_item_AddOptions(input_item_t *, int i_options, const char *const *ppsz_options, unsigned i_flags);
VLC_API int input_item_AddInfo(input_item_t *p_i, const char *psz_cat, const char *psz_name, const char *psz_format, ...);
VLC_API char *input_item_GetInfo(input_item_t *p_i, const char *psz_cat, const char *psz_name);
VLC_API bool input_item_IsPreparsed(input_item_t *);
VLC_API bool input_item_IsArtFetched(input_item_t *);
VLC_API bool input_item_HasErrorWhenReading(input_item_t *);
VLC_API mtime_t input_item_GetDuration(input_item_t *);
VLC_API void input_item_SetDuration(input_item_t *, mtime_t);
VLC_API char *input_item_GetName(input_item_t *);
VLC_API void input_item_SetName(input_item_t *, const char *);
VLC_API char *input_item_GetURI(input_item_t *);
VLC_API void input_item_SetURI(input_item_t *, const char *);
VLC_API char *input_item_GetMeta(input_item_t *, vlc_meta_type_t);
VLC_API void input_item_SetMeta(input_item_t *, vlc_meta_type_t, const char *);
VLC_API char *input_item_GetTitleFbName(input_item_t *);
VLC_API char *input_item_GetNowPlayingFb(input_item_t *);
VLC_API int input_item_WriteMeta(vlc_object_t *, input_item_t *);
VLC_API int input_item_AddSlave(input_item_t *, void *, int);
VLC_API int libvlc_MetaRequest(libvlc_int_t *, input_item_t *, input_item_meta_request_option_t, int, void *);
VLC_API int libvlc_ArtRequest(libvlc_int_t *, input_item_t *, input_item_meta_request_option_t);

#define input_item_GetTitle(i)       input_item_GetMeta(i, vlc_meta_Title)
#define input_item_GetArtist(i)      input_item_GetMeta(i, vlc_meta_Artist)
#define input_item_GetGenre(i)       input_item_GetMeta(i, vlc_meta_Genre)
#define input_item_GetCopyright(i)   input_item_GetMeta(i, vlc_meta_Copyright)
#define input_item_GetAlbum(i)       input_item_GetMeta(i, vlc_meta_Album)
#define input_item_GetTrackNum(i)    input_item_GetMeta(i, vlc_meta_TrackNumber)
#define input_item_GetDescription(i) input_item_GetMeta(i, vlc_meta_Description)
#define input_item_GetRating(i)      input_item_GetMeta(i, vlc_meta_Rating)
#define input_item_GetDate(i)        input_item_GetMeta(i, vlc_meta_Date)
#define input_item_GetSetting(i)     input_item_GetMeta(i, vlc_meta_Setting)
#define input_item_GetURL(i)         input_item_GetMeta(i, vlc_meta_URL)
#define input_item_GetLanguage(i)    input_item_GetMeta(i, vlc_meta_Language)
#define input_item_GetNowPlaying(i)  input_item_GetMeta(i, vlc_meta_NowPlaying)
#define input_item_GetPublisher(i)   input_item_GetMeta(i, vlc_meta_Publisher)
#define input_item_GetEncodedBy(i)   input_item_GetMeta(i, vlc_meta_EncodedBy)
#define input_item_GetArtURL(i)      input_item_GetMeta(i, vlc_meta_ArtworkURL)
#define input_item_GetArtworkURL(i)  input_item_GetMeta(i, vlc_meta_ArtworkURL)
#define input_item_GetTrackID(i)     input_item_GetMeta(i, vlc_meta_TrackID)
#define input_item_GetTrackTotal(i)  input_item_GetMeta(i, vlc_meta_TrackTotal)
#define input_item_GetDiscNumber(i)  input_item_GetMeta(i, vlc_meta_DiscNumber)

#define input_item_SetTitle(i, v)       input_item_SetMeta(i, vlc_meta_Title, v)
#define input_item_SetArtist(i, v)      input_item_SetMeta(i, vlc_meta_Artist, v)
#define input_item_SetGenre(i, v)       input_item_SetMeta(i, vlc_meta_Genre, v)
#define input_item_SetCopyright(i, v)   input_item_SetMeta(i, vlc_meta_Copyright, v)
#define input_item_SetAlbum(i, v)       input_item_SetMeta(i, vlc_meta_Album, v)
#define input_item_SetTrackNum(i, v)    input_item_SetMeta(i, vlc_meta_TrackNumber, v)
#define input_item_SetDescription(i, v) input_item_SetMeta(i, vlc_meta_Description, v)
#define input_item_SetRating(i, v)      input_item_SetMeta(i, vlc_meta_Rating, v)
#define input_item_SetDate(i, v)        input_item_SetMeta(i, vlc_meta_Date, v)
#define input_item_SetSetting(i, v)     input_item_SetMeta(i, vlc_meta_Setting, v)
#define input_item_SetURL(i, v)         input_item_SetMeta(i, vlc_meta_URL, v)
#define input_item_SetLanguage(i, v)    input_item_SetMeta(i, vlc_meta_Language, v)
#define input_item_SetNowPlaying(i, v)  input_item_SetMeta(i, vlc_meta_NowPlaying, v)
#define input_item_SetPublisher(i, v)   input_item_SetMeta(i, vlc_meta_Publisher, v)
#define input_item_SetEncodedBy(i, v)   input_item_SetMeta(i, vlc_meta_EncodedBy, v)
#define input_item_SetArtURL(i, v)      input_item_SetMeta(i, vlc_meta_ArtworkURL, v)
#define input_item_SetTrackID(i, v)     input_item_SetMeta(i, vlc_meta_TrackID, v)
#define input_item_SetTrackTotal(i, v)  input_item_SetMeta(i, vlc_meta_TrackTotal, v)
#define input_item_SetDiscNumber(i, v)  input_item_SetMeta(i, vlc_meta_DiscNumber, v)

static inline int input_item_node_RemoveNode(input_item_node_t *p, input_item_node_t *c) { (void)p; (void)c; return 0; }
static inline void input_item_node_Delete(input_item_node_t *p) { (void)p; }

static inline bool input_item_ShouldPreparseSubItems(input_item_t *p) { (void)p; return false; }

/* Stats helper */
VLC_API void input_stats_Compute(input_stats_t *, input_stats_t *);

#define libvlc_MetadataRequest(a, b, c, d, e) libvlc_MetaRequest(a, b, c, d, e)

#ifdef __cplusplus
}
#endif

#endif
