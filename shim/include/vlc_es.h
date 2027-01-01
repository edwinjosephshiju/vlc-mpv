#ifndef VLC_ES_H_
#define VLC_ES_H_ 1

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum es_format_category_e {
    UNKNOWN_ES = 0x00,
    VIDEO_ES,
    AUDIO_ES,
    SPU_ES,
    DATA_ES
};

typedef struct video_format_t {
    vlc_fourcc_t i_chroma;
    unsigned int i_width;
    unsigned int i_height;
    unsigned int i_visible_width;
    unsigned int i_visible_height;
    unsigned int i_x_offset;
    unsigned int i_y_offset;
    unsigned int i_sar_num;
    unsigned int i_sar_den;
    unsigned int i_frame_rate;
    unsigned int i_frame_rate_base;
} video_format_t;

typedef struct audio_format_t {
    vlc_fourcc_t i_format;
    unsigned int i_rate;
    uint16_t i_physical_channels;
    uint16_t i_chan_mode;
    unsigned int i_bitspersample;
    unsigned int i_channels;
} audio_format_t;

typedef struct es_format_t {
    enum es_format_category_e i_cat;
    vlc_fourcc_t i_codec;
    int i_id;
    int i_group;
    int i_priority;
    char *psz_language;
    char *psz_description;
    unsigned int i_bitrate;
    video_format_t video;
    audio_format_t audio;
} es_format_t;

#ifdef __cplusplus
}
#endif

#endif
