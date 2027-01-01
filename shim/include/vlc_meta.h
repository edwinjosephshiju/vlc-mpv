#ifndef VLC_META_H_
#define VLC_META_H_ 1

#ifdef __cplusplus
extern "C" {
#endif

typedef enum vlc_meta_type_t {
    vlc_meta_Title,
    vlc_meta_Artist,
    vlc_meta_Genre,
    vlc_meta_Copyright,
    vlc_meta_Album,
    vlc_meta_TrackNumber,
    vlc_meta_Description,
    vlc_meta_Rating,
    vlc_meta_Date,
    vlc_meta_Setting,
    vlc_meta_URL,
    vlc_meta_Language,
    vlc_meta_NowPlaying,
    vlc_meta_ESNowPlaying,
    vlc_meta_Publisher,
    vlc_meta_EncodedBy,
    vlc_meta_ArtworkURL,
    vlc_meta_TrackID,
    vlc_meta_TrackTotal,
    vlc_meta_Director,
    vlc_meta_Season,
    vlc_meta_Episode,
    vlc_meta_ShowName,
    vlc_meta_Actors,
    vlc_meta_AlbumArtist,
    vlc_meta_DiscNumber,
    vlc_meta_DiscTotal
} vlc_meta_type_t;

#define VLC_META_TYPE_COUNT 27

#define VLC_META_TITLE       "Title"
#define VLC_META_ARTIST      "Artist"
#define VLC_META_GENRE       "Genre"
#define VLC_META_COPYRIGHT   "Copyright"
#define VLC_META_ALBUM       "Album"
#define VLC_META_TRACK_NUMBER "Track number"
#define VLC_META_DESCRIPTION "Description"
#define VLC_META_RATING      "Rating"
#define VLC_META_DATE        "Date"
#define VLC_META_SETTING     "Setting"
#define VLC_META_URL         "URL"
#define VLC_META_LANGUAGE    "Language"
#define VLC_META_NOW_PLAYING "Now Playing"
#define VLC_META_PUBLISHER   "Publisher"
#define VLC_META_ENCODED_BY  "Encoded by"
#define VLC_META_ARTWORK_URL "Artwork URL"
#define VLC_META_TRACK_ID    "Track ID"
#define VLC_META_DISCNUMBER  "Disc number"
#define VLC_META_EXTRA_MB_ALBUMID "MusicBrainz Album ID"

#define ITEM_ART_FETCHED 1
#define ITEM_ART_NOTFOUND 2

typedef enum vlc_meta_status_t {
    ITEM_PREPARSED = 1,
    ITEM_ART_FETCHED_STATUS = 2,
} vlc_meta_status_t;

struct vlc_meta_t;

VLC_API vlc_meta_t *vlc_meta_New(void);
VLC_API void vlc_meta_Delete(vlc_meta_t *m);
VLC_API void vlc_meta_Set(vlc_meta_t *p_meta, vlc_meta_type_t meta_type, const char *psz_val);
VLC_API const char *vlc_meta_Get(const vlc_meta_t *p_meta, vlc_meta_type_t meta_type);
VLC_API void vlc_meta_AddExtra(vlc_meta_t *m, const char *psz_name, const char *psz_value);
VLC_API const char *vlc_meta_GetExtra(const vlc_meta_t *m, const char *psz_name);
VLC_API char **vlc_meta_CopyExtraNames(const vlc_meta_t *m);
VLC_API const char *vlc_meta_TypeToLocalizedString(vlc_meta_type_t meta_type);
VLC_API int vlc_meta_GetStatus(vlc_meta_t *m);
VLC_API void vlc_meta_SetStatus(vlc_meta_t *m, int status);
VLC_API void vlc_meta_Merge(vlc_meta_t *dst, const vlc_meta_t *src);

#define vlc_meta_SetTitle(m, b)        vlc_meta_Set(m, vlc_meta_Title, b)
#define vlc_meta_SetArtist(m, b)       vlc_meta_Set(m, vlc_meta_Artist, b)
#define vlc_meta_SetGenre(m, b)        vlc_meta_Set(m, vlc_meta_Genre, b)
#define vlc_meta_SetCopyright(m, b)    vlc_meta_Set(m, vlc_meta_Copyright, b)
#define vlc_meta_SetAlbum(m, b)        vlc_meta_Set(m, vlc_meta_Album, b)
#define vlc_meta_SetTrackNum(m, b)     vlc_meta_Set(m, vlc_meta_TrackNumber, b)
#define vlc_meta_SetDescription(m, b)  vlc_meta_Set(m, vlc_meta_Description, b)
#define vlc_meta_SetRating(m, b)       vlc_meta_Set(m, vlc_meta_Rating, b)
#define vlc_meta_SetDate(m, b)         vlc_meta_Set(m, vlc_meta_Date, b)
#define vlc_meta_SetSetting(m, b)      vlc_meta_Set(m, vlc_meta_Setting, b)
#define vlc_meta_SetURL(m, b)          vlc_meta_Set(m, vlc_meta_URL, b)
#define vlc_meta_SetLanguage(m, b)     vlc_meta_Set(m, vlc_meta_Language, b)
#define vlc_meta_SetNowPlaying(m, b)   vlc_meta_Set(m, vlc_meta_NowPlaying, b)
#define vlc_meta_SetPublisher(m, b)    vlc_meta_Set(m, vlc_meta_Publisher, b)
#define vlc_meta_SetEncodedBy(m, b)    vlc_meta_Set(m, vlc_meta_EncodedBy, b)
#define vlc_meta_SetArtURL(m, b)       vlc_meta_Set(m, vlc_meta_ArtworkURL, b)
#define vlc_meta_SetTrackID(m, b)      vlc_meta_Set(m, vlc_meta_TrackID, b)
#define vlc_meta_SetAlbumArtist(m, b)  vlc_meta_Set(m, vlc_meta_AlbumArtist, b)

#ifdef __cplusplus
}
#endif

#endif
