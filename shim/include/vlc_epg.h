#ifndef VLC_EPG_H_
#define VLC_EPG_H_ 1

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VLC_EPG_RATING_UNKNOWN 0

struct vlc_epg_event_t {
    int64_t i_start;
    int i_duration;
    uint16_t i_id;
    char *psz_name;
    char *psz_short_description;
    char *psz_description;
    int i_description_items;
    struct {
        char *psz_key;
        char *psz_value;
    } *description_items;
    uint8_t i_rating;
};

struct vlc_epg_t {
    char *psz_name;
    uint16_t i_id;
    uint16_t i_source_id;
    int i_event;
    vlc_epg_event_t **pp_event;
    bool b_present;
    const vlc_epg_event_t *p_current;
};

static inline void vlc_epg_Delete(vlc_epg_t *p) { (void)p; }
static inline vlc_epg_t *vlc_epg_Duplicate(const vlc_epg_t *p) { (void)p; return NULL; }

#ifdef __cplusplus
}
#endif

#endif
