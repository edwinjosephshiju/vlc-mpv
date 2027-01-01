#ifndef VLC_AOUT_H_
#define VLC_AOUT_H_ 1

#include <vlc_common.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AOUT_VOLUME_DEFAULT 256
#define AOUT_VOLUME_MAX     512
#define AOUT_VAR_CHAN_UNSET  0
#define AOUT_VAR_CHAN_STEREO 1
#define AOUT_VAR_CHAN_RSTEREO 2
#define AOUT_VAR_CHAN_LEFT   3
#define AOUT_VAR_CHAN_RIGHT  4
#define AOUT_VAR_CHAN_DOLBYS 5

struct audio_output {
    VLC_COMMON_MEMBERS
};

VLC_API char *aout_DeviceGet(audio_output_t *);
VLC_API int   aout_DeviceSet(audio_output_t *, const char *);
VLC_API int   aout_DevicesList(audio_output_t *, char ***, char ***);
VLC_API float aout_VolumeGet(audio_output_t *);
VLC_API int   aout_VolumeSet(audio_output_t *, float);
VLC_API int   aout_MuteGet(audio_output_t *);
VLC_API int   aout_MuteSet(audio_output_t *, bool);
VLC_API void  aout_EnableFilter(audio_output_t *, const char *, bool);

#ifdef __cplusplus
}
#endif

#endif
