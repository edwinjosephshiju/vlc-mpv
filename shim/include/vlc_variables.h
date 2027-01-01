#ifndef VLC_VARIABLES_H_
#define VLC_VARIABLES_H_ 1

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VLC_VAR_VOID      0x0010
#define VLC_VAR_BOOL      0x0020
#define VLC_VAR_INTEGER   0x0030
#define VLC_VAR_STRING    0x0040
#define VLC_VAR_FLOAT     0x0050
#define VLC_VAR_ADDRESS   0x0070
#define VLC_VAR_COORDS    0x00A0
#define VLC_VAR_TYPE      0x00FF
#define VLC_VAR_CLASS     0x00F0

#define VLC_VAR_HASCHOICE 0x0100
#define VLC_VAR_ISCOMMAND 0x2000
#define VLC_VAR_DOINHERIT 0x8000

#define VLC_VAR_SETMIN         0x0010
#define VLC_VAR_SETMAX         0x0011
#define VLC_VAR_SETSTEP        0x0012
#define VLC_VAR_GETMIN         0x0013
#define VLC_VAR_GETMAX         0x0014
#define VLC_VAR_GETSTEP        0x0015
#define VLC_VAR_ADDCHOICE      0x0020
#define VLC_VAR_DELCHOICE      0x0021
#define VLC_VAR_CLEARCHOICES   0x0022
#define VLC_VAR_SETVALUE       0x0023
#define VLC_VAR_GETCHOICES     0x0024
#define VLC_VAR_CHOICESCOUNT   0x0026
#define VLC_VAR_SETTEXT        0x0027
#define VLC_VAR_GETTEXT        0x0028
#define VLC_VAR_SETMINMAX      0x0029

#define VLC_VAR_FREELIST       0x0025

typedef int (*vlc_callback_t)(vlc_object_t *, char const *, vlc_value_t, vlc_value_t, void *);
typedef int (*vlc_list_callback_t)(vlc_object_t *, char const *, int, vlc_value_t *, void *);

VLC_API int var_Create(vlc_object_t *, const char *, int);
VLC_API void var_Destroy(vlc_object_t *, const char *);
VLC_API int var_Change(vlc_object_t *, const char *, int, vlc_value_t *, vlc_value_t *);
VLC_API int var_Type(vlc_object_t *, const char *);
VLC_API int var_Set(vlc_object_t *, const char *, vlc_value_t);
VLC_API int var_Get(vlc_object_t *, const char *, vlc_value_t *);
VLC_API int var_SetChecked(vlc_object_t *, const char *, int, vlc_value_t);
VLC_API int var_GetChecked(vlc_object_t *, const char *, int, vlc_value_t *);
VLC_API int var_GetAndSet(vlc_object_t *, const char *, int, vlc_value_t *);
VLC_API int var_Inherit(vlc_object_t *, const char *, int, vlc_value_t *);

VLC_API void var_AddCallback(vlc_object_t *, const char *, vlc_callback_t, void *);
VLC_API void var_DelCallback(vlc_object_t *, const char *, vlc_callback_t, void *);
VLC_API void var_TriggerCallback(vlc_object_t *, const char *);
VLC_API void var_AddListCallback(vlc_object_t *, const char *, vlc_list_callback_t, void *);
VLC_API void var_DelListCallback(vlc_object_t *, const char *, vlc_list_callback_t, void *);
VLC_API int  var_FreeList(vlc_value_t *, vlc_value_t *);
VLC_API int  var_LocationParse(vlc_object_t *, const char *, const char *);

static inline int var_SetInteger(vlc_object_t *p, const char *n, int64_t i)
{ vlc_value_t v; v.i_int = i; return var_SetChecked(p, n, VLC_VAR_INTEGER, v); }
static inline int var_SetBool(vlc_object_t *p, const char *n, bool b)
{ vlc_value_t v; v.b_bool = b; return var_SetChecked(p, n, VLC_VAR_BOOL, v); }
static inline int var_SetFloat(vlc_object_t *p, const char *n, float f)
{ vlc_value_t v; v.f_float = f; return var_SetChecked(p, n, VLC_VAR_FLOAT, v); }
static inline int var_SetString(vlc_object_t *p, const char *n, const char *s)
{ vlc_value_t v; v.psz_string = (char *)s; return var_SetChecked(p, n, VLC_VAR_STRING, v); }
static inline int var_SetAddress(vlc_object_t *p, const char *n, void *a)
{ vlc_value_t v; v.p_address = a; return var_SetChecked(p, n, VLC_VAR_ADDRESS, v); }

static inline int64_t var_GetInteger(vlc_object_t *p, const char *n)
{ vlc_value_t v; v.i_int = 0; return var_GetChecked(p, n, VLC_VAR_INTEGER, &v) ? 0 : v.i_int; }
static inline bool var_GetBool(vlc_object_t *p, const char *n)
{ vlc_value_t v; v.b_bool = false; return var_GetChecked(p, n, VLC_VAR_BOOL, &v) ? false : v.b_bool; }
static inline float var_GetFloat(vlc_object_t *p, const char *n)
{ vlc_value_t v; v.f_float = 0.0f; return var_GetChecked(p, n, VLC_VAR_FLOAT, &v) ? 0.0f : v.f_float; }
static inline char *var_GetString(vlc_object_t *p, const char *n)
{ vlc_value_t v; v.psz_string = NULL; return var_GetChecked(p, n, VLC_VAR_STRING, &v) ? NULL : v.psz_string; }
static inline char *var_GetNonEmptyString(vlc_object_t *p, const char *n)
{
    char *s = var_GetString(p, n);
    if (s && !s[0]) { free(s); return NULL; }
    return s;
}
static inline void *var_GetAddress(vlc_object_t *p, const char *n)
{ vlc_value_t v; v.p_address = NULL; return var_GetChecked(p, n, VLC_VAR_ADDRESS, &v) ? NULL : v.p_address; }

static inline int64_t var_InheritInteger(vlc_object_t *p, const char *n)
{ vlc_value_t v; v.i_int = 0; return var_Inherit(p, n, VLC_VAR_INTEGER, &v) ? 0 : v.i_int; }
static inline bool var_InheritBool(vlc_object_t *p, const char *n)
{ vlc_value_t v; v.b_bool = false; return var_Inherit(p, n, VLC_VAR_BOOL, &v) ? false : v.b_bool; }
static inline float var_InheritFloat(vlc_object_t *p, const char *n)
{ vlc_value_t v; v.f_float = 0.0f; return var_Inherit(p, n, VLC_VAR_FLOAT, &v) ? 0.0f : v.f_float; }
static inline char *var_InheritString(vlc_object_t *p, const char *n)
{ vlc_value_t v; v.psz_string = NULL; return var_Inherit(p, n, VLC_VAR_STRING, &v) ? NULL : v.psz_string; }
static inline void *var_InheritAddress(vlc_object_t *p, const char *n)
{ vlc_value_t v; v.p_address = NULL; return var_Inherit(p, n, VLC_VAR_ADDRESS, &v) ? NULL : v.p_address; }

static inline bool var_ToggleBool(vlc_object_t *p, const char *n)
{
    vlc_value_t v;
    v.b_bool = !var_GetBool(p, n);
    var_SetBool(p, n, v.b_bool);
    return v.b_bool;
}
static inline int64_t var_IncInteger(vlc_object_t *p, const char *n)
{ int64_t r = var_GetInteger(p, n) + 1; var_SetInteger(p, n, r); return r; }
static inline int64_t var_DecInteger(vlc_object_t *p, const char *n)
{ int64_t r = var_GetInteger(p, n) - 1; var_SetInteger(p, n, r); return r; }
static inline int var_CountChoices(vlc_object_t *p, const char *n)
{ vlc_value_t count; count.i_int = 0; if (var_Change(p, n, VLC_VAR_CHOICESCOUNT, &count, NULL)) return 0; return (int)count.i_int; }

static inline int var_CreateGetInteger(vlc_object_t *p, const char *n) { var_Create(p, n, VLC_VAR_INTEGER | VLC_VAR_DOINHERIT); return (int)var_GetInteger(p, n); }
static inline bool var_CreateGetBool(vlc_object_t *p, const char *n) { var_Create(p, n, VLC_VAR_BOOL | VLC_VAR_DOINHERIT); return var_GetBool(p, n); }
static inline float var_CreateGetFloat(vlc_object_t *p, const char *n) { var_Create(p, n, VLC_VAR_FLOAT | VLC_VAR_DOINHERIT); return var_GetFloat(p, n); }
static inline char *var_CreateGetString(vlc_object_t *p, const char *n) { var_Create(p, n, VLC_VAR_STRING | VLC_VAR_DOINHERIT); return var_GetString(p, n); }
static inline char *var_CreateGetNonEmptyString(vlc_object_t *p, const char *n) { var_Create(p, n, VLC_VAR_STRING | VLC_VAR_DOINHERIT); return var_GetNonEmptyString(p, n); }

static inline int var_CreateGetIntegerCommand(vlc_object_t *p, const char *n) { var_Create(p, n, VLC_VAR_INTEGER | VLC_VAR_DOINHERIT | VLC_VAR_ISCOMMAND); return (int)var_GetInteger(p, n); }
static inline bool var_CreateGetBoolCommand(vlc_object_t *p, const char *n) { var_Create(p, n, VLC_VAR_BOOL | VLC_VAR_DOINHERIT | VLC_VAR_ISCOMMAND); return var_GetBool(p, n); }
static inline float var_CreateGetFloatCommand(vlc_object_t *p, const char *n) { var_Create(p, n, VLC_VAR_FLOAT | VLC_VAR_DOINHERIT | VLC_VAR_ISCOMMAND); return var_GetFloat(p, n); }
static inline char *var_CreateGetStringCommand(vlc_object_t *p, const char *n) { var_Create(p, n, VLC_VAR_STRING | VLC_VAR_DOINHERIT | VLC_VAR_ISCOMMAND); return var_GetString(p, n); }

/* Convenience macros converting first arg to vlc_object_t* */
#define var_Create(a, b, c)        var_Create(VLC_OBJECT(a), b, c)
#define var_Destroy(a, b)          var_Destroy(VLC_OBJECT(a), b)
#define var_Change(a, b, c, d, e)  var_Change(VLC_OBJECT(a), b, c, d, e)
#define var_Type(a, b)             var_Type(VLC_OBJECT(a), b)
#define var_Set(a, b, c)           var_Set(VLC_OBJECT(a), b, c)
#define var_Get(a, b, c)           var_Get(VLC_OBJECT(a), b, c)
#define var_SetInteger(a, b, c)    var_SetInteger(VLC_OBJECT(a), b, c)
#define var_SetBool(a, b, c)       var_SetBool(VLC_OBJECT(a), b, c)
#define var_SetFloat(a, b, c)      var_SetFloat(VLC_OBJECT(a), b, c)
#define var_SetString(a, b, c)     var_SetString(VLC_OBJECT(a), b, c)
#define var_SetAddress(a, b, c)    var_SetAddress(VLC_OBJECT(a), b, c)
#define var_GetInteger(a, b)       var_GetInteger(VLC_OBJECT(a), b)
#define var_GetBool(a, b)          var_GetBool(VLC_OBJECT(a), b)
#define var_GetFloat(a, b)         var_GetFloat(VLC_OBJECT(a), b)
#define var_GetString(a, b)        var_GetString(VLC_OBJECT(a), b)
#define var_GetNonEmptyString(a,b) var_GetNonEmptyString(VLC_OBJECT(a), b)
#define var_GetAddress(a, b)       var_GetAddress(VLC_OBJECT(a), b)
#define var_InheritInteger(a, b)   var_InheritInteger(VLC_OBJECT(a), b)
#define var_InheritBool(a, b)      var_InheritBool(VLC_OBJECT(a), b)
#define var_InheritFloat(a, b)     var_InheritFloat(VLC_OBJECT(a), b)
#define var_InheritString(a, b)    var_InheritString(VLC_OBJECT(a), b)
#define var_InheritAddress(a, b)   var_InheritAddress(VLC_OBJECT(a), b)
#define var_AddCallback(a,b,c,d)   var_AddCallback(VLC_OBJECT(a), b, c, d)
#define var_DelCallback(a,b,c,d)   var_DelCallback(VLC_OBJECT(a), b, c, d)
#define var_TriggerCallback(a, b)  var_TriggerCallback(VLC_OBJECT(a), b)
#define var_AddListCallback(a,b,c,d) var_AddListCallback(VLC_OBJECT(a), b, c, d)
#define var_DelListCallback(a,b,c,d) var_DelListCallback(VLC_OBJECT(a), b, c, d)
#define var_ToggleBool(a, b)       var_ToggleBool(VLC_OBJECT(a), b)
#define var_IncInteger(a, b)       var_IncInteger(VLC_OBJECT(a), b)
#define var_DecInteger(a, b)       var_DecInteger(VLC_OBJECT(a), b)
#define var_CountChoices(a, b)     var_CountChoices(VLC_OBJECT(a), b)
#define var_CreateGetInteger(a, b) var_CreateGetInteger(VLC_OBJECT(a), b)
#define var_CreateGetBool(a, b)    var_CreateGetBool(VLC_OBJECT(a), b)
#define var_CreateGetFloat(a, b)   var_CreateGetFloat(VLC_OBJECT(a), b)
#define var_CreateGetString(a, b)  var_CreateGetString(VLC_OBJECT(a), b)
#define var_CreateGetNonEmptyString(a,b) var_CreateGetNonEmptyString(VLC_OBJECT(a), b)
#define var_CreateGetIntegerCommand(a, b) var_CreateGetIntegerCommand(VLC_OBJECT(a), b)
#define var_CreateGetBoolCommand(a, b)    var_CreateGetBoolCommand(VLC_OBJECT(a), b)
#define var_CreateGetFloatCommand(a, b)   var_CreateGetFloatCommand(VLC_OBJECT(a), b)
#define var_CreateGetStringCommand(a, b)  var_CreateGetStringCommand(VLC_OBJECT(a), b)
#define var_GetAndSet(a, b, c, d)  var_GetAndSet(VLC_OBJECT(a), b, c, d)
#define var_Inherit(a, b, c, d)    var_Inherit(VLC_OBJECT(a), b, c, d)
#define var_SetChecked(a, b, c, d) var_SetChecked(VLC_OBJECT(a), b, c, d)
#define var_GetChecked(a, b, c, d) var_GetChecked(VLC_OBJECT(a), b, c, d)

#ifdef __cplusplus
}
#endif

#endif
