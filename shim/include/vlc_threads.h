#ifndef VLC_THREADS_H_
#define VLC_THREADS_H_

#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>

#ifdef _WIN32
# ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
# endif
# include <windows.h>

typedef struct vlc_mutex_t {
    CRITICAL_SECTION cs;
    bool initialized;
    DWORD owner;
    int depth;
} vlc_mutex_t;

#define VLC_STATIC_MUTEX { {0}, false, 0, 0 }

typedef struct vlc_cond_t {
    CONDITION_VARIABLE cv;
    bool initialized;
} vlc_cond_t;

#define VLC_STATIC_COND { CONDITION_VARIABLE_INIT, true }

typedef struct vlc_thread *vlc_thread_t;

#ifdef __cplusplus
extern "C" {
#endif

void vlc_mutex_init(vlc_mutex_t *);
void vlc_mutex_init_recursive(vlc_mutex_t *);
void vlc_mutex_destroy(vlc_mutex_t *);
void vlc_mutex_lock(vlc_mutex_t *);
int  vlc_mutex_trylock(vlc_mutex_t *);
void vlc_mutex_unlock(vlc_mutex_t *);
static inline void vlc_mutex_assert(vlc_mutex_t *m) { (void)m; }

void vlc_cond_init(vlc_cond_t *);
void vlc_cond_destroy(vlc_cond_t *);
void vlc_cond_signal(vlc_cond_t *);
void vlc_cond_broadcast(vlc_cond_t *);
void vlc_cond_wait(vlc_cond_t *, vlc_mutex_t *);
int  vlc_cond_timedwait(vlc_cond_t *, vlc_mutex_t *, int64_t deadline);

int  vlc_clone(vlc_thread_t *th, void *(*entry)(void *), void *data, int priority);
void vlc_join(vlc_thread_t th, void **result);
void vlc_cancel(vlc_thread_t th);
int  vlc_savecancel(void);
void vlc_restorecancel(int state);
void vlc_testcancel(void);

#define VLC_THREAD_PRIORITY_LOW 0
#define VLC_THREAD_PRIORITY_INPUT 0
#define VLC_THREAD_PRIORITY_AUDIO 0
#define VLC_THREAD_PRIORITY_VIDEO 0
#define VLC_THREAD_PRIORITY_OUTPUT 0
#define VLC_THREAD_PRIORITY_HIGHEST 0

#ifdef __cplusplus
}

class vlc_mutex_locker
{
private:
    vlc_mutex_t *lock;
public:
    vlc_mutex_locker(vlc_mutex_t *m) : lock(m) { vlc_mutex_lock(lock); }
    ~vlc_mutex_locker() { vlc_mutex_unlock(lock); }
    vlc_mutex_locker(const vlc_mutex_locker &) = delete;
    vlc_mutex_locker &operator=(const vlc_mutex_locker &) = delete;
};
#endif

static inline void msleep(int64_t delay_us)
{
    if (delay_us > 0)
        Sleep((DWORD)((delay_us + 999) / 1000));
}

#endif /* _WIN32 */

#endif
