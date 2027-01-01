#ifndef VLC_ARRAYS_H_
#define VLC_ARRAYS_H_

#include <stdlib.h>
#include <string.h>

#define TAB_INIT(count, tab) \
    do { (count) = 0; (tab) = NULL; } while (0)

#define TAB_CLEAN(count, tab) \
    do { free(tab); (count) = 0; (tab) = NULL; } while (0)

#define TAB_APPEND_CAST(cast, count, tab, p) \
    do { \
        if ((count) > 0) \
            (tab) = cast realloc((tab), sizeof(*(tab)) * ((count) + 1)); \
        else \
            (tab) = cast malloc(sizeof(*(tab))); \
        (tab)[(count)] = (p); \
        (count)++; \
    } while (0)

#define TAB_APPEND(count, tab, p) \
    do { \
        if ((count) > 0) \
            (tab) = (decltype(tab))realloc((tab), sizeof(*(tab)) * ((count) + 1)); \
        else \
            (tab) = (decltype(tab))malloc(sizeof(*(tab))); \
        (tab)[(count)] = (p); \
        (count)++; \
    } while (0)

#define TAB_REMOVE(count, tab, p) \
    do { \
        int i_index = -1; \
        for (int i_i = 0; i_i < (count); i_i++) { \
            if ((tab)[i_i] == (p)) { i_index = i_i; break; } \
        } \
        if (i_index >= 0) { \
            memmove(&(tab)[i_index], &(tab)[i_index + 1], ((count) - i_index - 1) * sizeof(*(tab))); \
            (count)--; \
        } \
        if ((count) == 0) { free(tab); (tab) = NULL; } \
    } while (0)

#define TYPEDEF_ARRAY(type, name) \
    typedef struct { \
        int i_alloc; \
        int i_size; \
        type *p_elems; \
    } name;

#define ARRAY_INIT(array) \
    do { (array).i_alloc = 0; (array).i_size = 0; (array).p_elems = NULL; } while (0)

#define ARRAY_RESET(array) \
    do { (array).i_alloc = 0; (array).i_size = 0; free((array).p_elems); (array).p_elems = NULL; } while (0)

#define ARRAY_APPEND(array, elem) \
    do { \
        if ((array).i_size >= (array).i_alloc) { \
            int _na = (array).i_alloc ? (array).i_alloc * 2 : 8; \
            (array).p_elems = (decltype((array).p_elems))realloc((array).p_elems, _na * sizeof(*(array).p_elems)); \
            (array).i_alloc = _na; \
        } \
        (array).p_elems[(array).i_size++] = (elem); \
    } while (0)

#define ARRAY_VAL(array, pos) ((array).p_elems[pos])
#define ARRAY_SIZE_OF(array) ((array).i_size)
#define FOREACH_ARRAY(item, array) \
    for (int fe_idx = 0; fe_idx < (array).i_size; fe_idx++) { \
        item = (array).p_elems[fe_idx];
#define FOREACH_END() }

struct vlc_dictionary_entry_t {
    char *psz_key;
    void *p_value;
    struct vlc_dictionary_entry_t *p_next;
};

struct vlc_dictionary_t {
    int i_size;
    struct vlc_dictionary_entry_t **p_entries;
};

static inline void vlc_dictionary_init(vlc_dictionary_t *d, int i_size)
{
    d->i_size = i_size > 0 ? i_size : 1;
    d->p_entries = (struct vlc_dictionary_entry_t **)calloc(d->i_size, sizeof(*d->p_entries));
}
static inline void vlc_dictionary_clear(vlc_dictionary_t *d, void (*pf_free)(void *, void *), void *p_obj)
{
    (void)pf_free; (void)p_obj;
    if (d && d->p_entries) free(d->p_entries);
    if (d) { d->p_entries = NULL; d->i_size = 0; }
}
static inline void *vlc_dictionary_value_for_key(const vlc_dictionary_t *d, const char *key)
{
    (void)d; (void)key; return NULL;
}
static inline char **vlc_dictionary_all_keys(const vlc_dictionary_t *d)
{
    (void)d;
    char **ret = (char **)calloc(1, sizeof(char *));
    return ret;
}
static const void *kVLCDictionaryNotFound = (const void *)0xdeadbeef;

typedef struct vlc_array_t {
    size_t i_count;
    void **pp_elems;
} vlc_array_t;

static inline void vlc_array_init(vlc_array_t *a) { a->i_count = 0; a->pp_elems = NULL; }
static inline void vlc_array_clear(vlc_array_t *a) { free(a->pp_elems); a->pp_elems = NULL; a->i_count = 0; }
static inline size_t vlc_array_count(const vlc_array_t *a) { return a ? a->i_count : 0; }
static inline void *vlc_array_item_at_index(const vlc_array_t *a, size_t i) { return (a && i < a->i_count) ? a->pp_elems[i] : NULL; }

#endif
