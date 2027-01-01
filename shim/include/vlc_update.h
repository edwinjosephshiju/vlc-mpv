#ifndef VLC_UPDATE_H_
#define VLC_UPDATE_H_ 1

#include <vlc_common.h>

typedef struct update_t update_t;

typedef struct update_release_t {
    int i_major, i_minor, i_revision, i_extra;
    char *psz_url;
    char *psz_desc;
} update_release_t;

typedef enum {
    UPDATE_FAIL = 0,
    UPDATE_SUCCESS
} update_state_t;

#endif
