#ifndef VLC_PLUGIN_H_
#define VLC_PLUGIN_H_ 1

#include <vlc_common.h>

/* No-op plugin descriptor macros since UI is linked directly into vlc-mpv.exe */
#define VLC_LICENSE_GPL_2_PLUS 1
#define vlc_module_begin()
#define vlc_module_end()
#define set_shortname(a)
#define set_description(a)
#define set_capability(a, b)
#define set_callbacks(a, b)
#define set_category(a)
#define set_subcategory(a)
#define set_section(a, b)
#define add_submodule()
#define add_shortcut(a)
#define add_bool(a,b,c,d,e)
#define add_integer(a,b,c,d,e)
#define add_integer_with_range(a,b,c,d,e,f,g)
#define add_float(a,b,c,d,e)
#define add_float_with_range(a,b,c,d,e,f,g)
#define add_string(a,b,c,d,e)
#define add_password(a,b,c,d,e)
#define add_loadfile(a,b,c,d,e)
#define add_savefile(a,b,c,d,e)
#define add_directory(a,b,c,d,e)
#define add_obsolete_bool(a)
#define add_obsolete_integer(a)
#define add_obsolete_string(a)
#define change_integer_list(a, b)
#define change_string_list(a, b)
#define change_safe()
#define cannot_unload_broken_library()
#define set_text_domain(a)

#endif
