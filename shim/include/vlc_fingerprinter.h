#ifndef VLC_FINGERPRINTER_H_
#define VLC_FINGERPRINTER_H_ 1

#include <vlc_common.h>
#include <vlc_input_item.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct fingerprint_request_t {
    input_item_t *p_item;
    unsigned int i_duration;
    struct {
        vlc_array_t metas_array;
    } results;
} fingerprint_request_t;

typedef struct fingerprinter_thread_t {
    VLC_COMMON_MEMBERS
    int (*pf_enqueue)(struct fingerprinter_thread_t *, fingerprint_request_t *);
    fingerprint_request_t *(*pf_getresults)(struct fingerprinter_thread_t *);
    void (*pf_apply)(fingerprint_request_t *, size_t);
} fingerprinter_thread_t;

static inline fingerprint_request_t *fingerprint_request_New(input_item_t *p) { (void)p; return NULL; }
static inline void fingerprint_request_Delete(fingerprint_request_t *p) { (void)p; }
static inline fingerprinter_thread_t *fingerprinter_Create(vlc_object_t *o) { (void)o; return NULL; }
static inline void fingerprinter_Destroy(fingerprinter_thread_t *f) { (void)f; }

#ifdef __cplusplus
}
#endif

#endif
