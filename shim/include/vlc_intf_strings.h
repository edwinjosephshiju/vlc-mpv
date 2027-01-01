#ifndef VLC_INTF_STRINGS_H
#define VLC_INTF_STRINGS_H 1

#if defined( _WIN32 ) || defined(__APPLE__)
# define I_DIR_OR_FOLDER( dir, folder ) folder
#else
# define I_DIR_OR_FOLDER( dir, folder ) dir
#endif

#define I_OP_OPF        N_("&Open File...")
#define I_OP_ADVOP      N_("&Advanced Open...")
#define I_OP_OPDIR I_DIR_OR_FOLDER( N_("Open D&irectory..."), N_("Open &Folder...") )
#define I_OP_SEL_FILES  N_("Select one or more files to open")
#define I_OP_SEL_DIR   I_DIR_OR_FOLDER( N_("Select Directory"), N_("Select Folder") )

#define I_MENU_INFO  N_("Media &Information")
#define I_MENU_CODECINFO  N_("&Codec Information")
#define I_MENU_MSG   N_("&Messages")
#define I_MENU_GOTOTIME N_("Jump to Specific &Time")
#define I_MENU_BOOKMARK N_("Custom &Bookmarks")
#define I_MENU_VLM N_("&VLM Configuration")
#define I_MENU_ABOUT N_("&About")

#define I_POP_PLAY N_("Play")
#define I_POP_DEL N_("Remove Selected")
#define I_POP_INFO N_("Information...")
#define I_POP_NEWFOLDER I_DIR_OR_FOLDER( N_("Create Directory..."), N_("Create Folder...") )
#define I_POP_RENAMEFOLDER I_DIR_OR_FOLDER( N_("Rename Directory..."), N_("Rename Folder...") )
#define I_POP_EXPLORE I_DIR_OR_FOLDER( N_("Show Containing Directory..."), N_("Show Containing Folder...") )
#define I_POP_STREAM N_("Stream...")
#define I_POP_SAVE N_("Save...")

#define I_PL_LOOP       N_("Repeat All")
#define I_PL_REPEAT     N_("Repeat One")
#define I_PL_RANDOM     N_("Random")
#define I_PL_NORANDOM   N_("Random Off")
#define I_PL_ADDPL      N_("Add to Playlist")
#define I_PL_ADDF       N_("Add File...")
#define I_PL_ADDDIR     I_DIR_OR_FOLDER( N_("Add Directory..."), N_("Add Folder...") )
#define I_PL_SAVE       N_("Save Playlist to &File...")
#define I_PL_SEARCH     N_("Search")

#define I_WAVE      N_("Waves")
#define I_LONGHELP N_("<html><body><h2>VLC-mpv Media Player</h2><p>VLC 3.x Qt user interface powered by the libmpv playback engine.</p></body></html>")

#endif
