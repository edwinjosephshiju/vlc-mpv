; mpv for VideoLAN (vlc-mpv) - VLC-style Windows Installer (NSIS MUI2)
; Repository: https://github.com/edwinjosephshiju/vlc-mpv

!define PRODUCT_NAME       "mpv for VideoLAN"
!define PRODUCT_SHORTNAME  "vlc-mpv"
!ifndef PRODUCT_VERSION
  !define PRODUCT_VERSION    "1.0.0"
!endif
!define PRODUCT_PUBLISHER  "Edwin Joseph (vlc-mpv)"
!define PRODUCT_WEB_SITE   "https://github.com/edwinjosephshiju/vlc-mpv"
!define PRODUCT_EXE        "vlc-mpv.exe"
!define UNINST_KEY         "Software\Microsoft\Windows\CurrentVersion\Uninstall\${PRODUCT_SHORTNAME}"
!define APP_PATHS_KEY      "Software\Microsoft\Windows\CurrentVersion\App Paths\${PRODUCT_EXE}"

!ifndef DIST_DIR
  !define DIST_DIR "..\dist"
!endif
!ifndef OUT_FILE
  !define OUT_FILE "output\vlc-mpv-${PRODUCT_VERSION}-win64.exe"
!endif

SetCompressor /SOLID lzma
SetCompressorDictSize 64
Unicode True
ManifestDPIAware true

!include "MUI2.nsh"
!include "x64.nsh"
!include "FileFunc.nsh"
!include "LogicLib.nsh"

Name "${PRODUCT_NAME} ${PRODUCT_VERSION}"
OutFile "${OUT_FILE}"
InstallDir "$PROGRAMFILES64\${PRODUCT_SHORTNAME}"
InstallDirRegKey HKLM "Software\${PRODUCT_SHORTNAME}" "InstallDir"
RequestExecutionLevel admin
ShowInstDetails show
ShowUnInstDetails show

BrandingText "${PRODUCT_NAME} ${PRODUCT_VERSION} — VLC 3.x UI + libmpv"

; Icons & custom purple-cone MUI2 bitmaps
!define MUI_ICON "..\share\icons\vlc-mpv.ico"
!define MUI_UNICON "..\share\icons\vlc-mpv.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP "assets\sidebar.bmp"
!define MUI_UNWELCOMEFINISHPAGE_BITMAP "assets\sidebar.bmp"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_BITMAP "assets\header.bmp"
!define MUI_HEADERIMAGE_RIGHT
!define MUI_ABORTWARNING

; Welcome / License / Components / Directory / Install / Finish
!define MUI_WELCOMEPAGE_TITLE "Welcome to ${PRODUCT_NAME} Setup"
!define MUI_WELCOMEPAGE_TEXT "This wizard will guide you through installing ${PRODUCT_NAME} ${PRODUCT_VERSION}.$\r$\n$\r$\n${PRODUCT_NAME} pairs the classic VLC 3.x Qt interface with the libmpv playback engine, automatic NVIDIA RTX Video Super Resolution, GLSL shader support, native mpv OSD bars, and Continue Watching.$\r$\n$\r$\nClick Next to continue."
!insertmacro MUI_PAGE_WELCOME

!insertmacro MUI_PAGE_LICENSE "LICENSE.txt"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES

!define MUI_FINISHPAGE_RUN "$INSTDIR\${PRODUCT_EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "Run ${PRODUCT_NAME}"
!define MUI_FINISHPAGE_LINK "Visit GitHub Repository"
!define MUI_FINISHPAGE_LINK_LOCATION "${PRODUCT_WEB_SITE}"
!insertmacro MUI_PAGE_FINISH

; Uninstaller pages
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_COMPONENTS
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

; Helper macro: Register file extension under OpenWithProgids + progid
!macro RegisterExt EXT DESC
  WriteRegStr HKLM "Software\Classes\vlc-mpv${EXT}" "" "${DESC}"
  WriteRegStr HKLM "Software\Classes\vlc-mpv${EXT}\DefaultIcon" "" '"$INSTDIR\${PRODUCT_EXE}",0'
  WriteRegStr HKLM "Software\Classes\vlc-mpv${EXT}\shell\open\command" "" '"$INSTDIR\${PRODUCT_EXE}" "%1"'
  WriteRegStr HKLM "Software\Classes\${EXT}\OpenWithProgids" "vlc-mpv${EXT}" ""
!macroend

!macro UnregisterExt EXT
  DeleteRegValue HKLM "Software\Classes\${EXT}\OpenWithProgids" "vlc-mpv${EXT}"
  DeleteRegKey HKLM "Software\Classes\vlc-mpv${EXT}"
!macroend

Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_OK|MB_ICONSTOP "${PRODUCT_NAME} requires 64-bit Windows."
    Abort
  ${EndIf}
  ; Show VLC-style language selection popup if additional languages are added later
  SetRegView 64
FunctionEnd

Function un.onInit
  SetRegView 64
FunctionEnd

; ==================== Installer Sections ====================

Section "!Media Player (required)" SecCore
  SectionIn RO
  SetOutPath "$INSTDIR"

  ; Close running instance if upgrading
  DetailPrint "Installing ${PRODUCT_NAME} runtime files..."
  File /r "${DIST_DIR}\*.*"

  ; Create uninstaller
  WriteUninstaller "$INSTDIR\uninstall.exe"

  ; Registry: install dir & App Paths
  WriteRegStr HKLM "Software\${PRODUCT_SHORTNAME}" "InstallDir" "$INSTDIR"
  WriteRegStr HKLM "Software\${PRODUCT_SHORTNAME}" "Version" "${PRODUCT_VERSION}"
  WriteRegStr HKLM "${APP_PATHS_KEY}" "" "$INSTDIR\${PRODUCT_EXE}"
  WriteRegStr HKLM "${APP_PATHS_KEY}" "Path" "$INSTDIR"

  ; Add/Remove Programs metadata
  ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
  IntFmt $0 "0x%08X" $0
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayName" "${PRODUCT_NAME}"
  WriteRegStr HKLM "${UNINST_KEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr HKLM "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\uninstall.exe" /S'
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayIcon" '"$INSTDIR\${PRODUCT_EXE}",0'
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayVersion" "${PRODUCT_VERSION}"
  WriteRegStr HKLM "${UNINST_KEY}" "Publisher" "${PRODUCT_PUBLISHER}"
  WriteRegStr HKLM "${UNINST_KEY}" "URLInfoAbout" "${PRODUCT_WEB_SITE}"
  WriteRegStr HKLM "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoRepair" 1
  WriteRegDWORD HKLM "${UNINST_KEY}" "EstimatedSize" "$0"
SectionEnd

Section "Start Menu Shortcut" SecStartMenu
  CreateDirectory "$SMPROGRAMS\${PRODUCT_NAME}"
  CreateShortCut "$SMPROGRAMS\${PRODUCT_NAME}\${PRODUCT_NAME}.lnk" "$INSTDIR\${PRODUCT_EXE}" "" "$INSTDIR\${PRODUCT_EXE}" 0
  CreateShortCut "$SMPROGRAMS\${PRODUCT_NAME}\Uninstall ${PRODUCT_NAME}.lnk" "$INSTDIR\uninstall.exe" "" "$INSTDIR\uninstall.exe" 0
SectionEnd

Section "Desktop Shortcut" SecDesktop
  CreateShortCut "$DESKTOP\${PRODUCT_NAME}.lnk" "$INSTDIR\${PRODUCT_EXE}" "" "$INSTDIR\${PRODUCT_EXE}" 0
SectionEnd

Section "Explorer Context Menu" SecContext
  WriteRegStr HKLM "Software\Classes\Directory\shell\vlc-mpv" "" "Play with ${PRODUCT_NAME}"
  WriteRegStr HKLM "Software\Classes\Directory\shell\vlc-mpv" "Icon" '"$INSTDIR\${PRODUCT_EXE}",0'
  WriteRegStr HKLM "Software\Classes\Directory\shell\vlc-mpv\command" "" '"$INSTDIR\${PRODUCT_EXE}" "%1"'

  WriteRegStr HKLM "Software\Classes\SystemFileAssociations\video\shell\vlc-mpv" "" "Play with ${PRODUCT_NAME}"
  WriteRegStr HKLM "Software\Classes\SystemFileAssociations\video\shell\vlc-mpv" "Icon" '"$INSTDIR\${PRODUCT_EXE}",0'
  WriteRegStr HKLM "Software\Classes\SystemFileAssociations\video\shell\vlc-mpv\command" "" '"$INSTDIR\${PRODUCT_EXE}" "%1"'

  WriteRegStr HKLM "Software\Classes\SystemFileAssociations\audio\shell\vlc-mpv" "" "Play with ${PRODUCT_NAME}"
  WriteRegStr HKLM "Software\Classes\SystemFileAssociations\audio\shell\vlc-mpv" "Icon" '"$INSTDIR\${PRODUCT_EXE}",0'
  WriteRegStr HKLM "Software\Classes\SystemFileAssociations\audio\shell\vlc-mpv\command" "" '"$INSTDIR\${PRODUCT_EXE}" "%1"'
SectionEnd

SectionGroup "File Type Associations" SecAssoc
  Section "Video Files" SecAssocVideo
    !insertmacro RegisterExt ".mkv"  "Matroska Video (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".mp4"  "MPEG-4 Video (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".m4v"  "MPEG-4 Video (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".avi"  "AVI Video (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".mov"  "QuickTime Movie (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".wmv"  "Windows Media Video (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".flv"  "Flash Video (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".webm" "WebM Video (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".ts"   "MPEG-TS Video (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".m2ts" "Blu-ray Video Stream (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".mpg"  "MPEG Video (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".mpeg" "MPEG Video (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".ogv"  "Ogg Video (${PRODUCT_NAME})"
  SectionEnd

  Section "Audio Files" SecAssocAudio
    !insertmacro RegisterExt ".mp3"  "MP3 Audio (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".flac" "FLAC Audio (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".wav"  "WAV Audio (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".ogg"  "Ogg Audio (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".opus" "Opus Audio (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".m4a"  "MPEG-4 Audio (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".aac"  "AAC Audio (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".wma"  "Windows Media Audio (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".alac" "ALAC Audio (${PRODUCT_NAME})"
  SectionEnd

  Section "Playlist Files" SecAssocPlaylist
    !insertmacro RegisterExt ".m3u"  "M3U Playlist (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".m3u8" "M3U8 Playlist (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".pls"  "PLS Playlist (${PRODUCT_NAME})"
    !insertmacro RegisterExt ".xspf" "XSPF Playlist (${PRODUCT_NAME})"
  SectionEnd
SectionGroupEnd

Section "-NotifyShell"
  System::Call 'shell32.dll::SHChangeNotify(i 0x08000000, i 0, i 0, i 0)'
SectionEnd

; Component descriptions
!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SecCore} "Core player executable, libmpv engine, Qt5 runtime libraries, plugins, and GLSL shaders folder."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecStartMenu} "Adds shortcuts for ${PRODUCT_NAME} and its uninstaller to the Start Menu."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecDesktop} "Adds a shortcut for ${PRODUCT_NAME} to your Desktop."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecContext} "Adds 'Play with ${PRODUCT_NAME}' to Explorer's right-click menu for media files and folders."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecAssoc} "Registers ${PRODUCT_NAME} in Windows 'Open with' for common media formats without overriding your current default player."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecAssocVideo} "Video formats: MKV, MP4, M4V, AVI, MOV, WMV, FLV, WebM, TS, M2TS, MPG, MPEG, OGV."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecAssocAudio} "Audio formats: MP3, FLAC, WAV, OGG, Opus, M4A, AAC, WMA, ALAC."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecAssocPlaylist} "Playlist formats: M3U, M3U8, PLS, XSPF."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

; ==================== Uninstaller Sections ====================

Section "un.Program Files" UnSecCore
  SectionIn RO

  ; Remove shortcuts
  Delete "$DESKTOP\${PRODUCT_NAME}.lnk"
  RMDir /r "$SMPROGRAMS\${PRODUCT_NAME}"

  ; Remove context menus
  DeleteRegKey HKLM "Software\Classes\Directory\shell\vlc-mpv"
  DeleteRegKey HKLM "Software\Classes\SystemFileAssociations\video\shell\vlc-mpv"
  DeleteRegKey HKLM "Software\Classes\SystemFileAssociations\audio\shell\vlc-mpv"

  ; Remove file associations
  !insertmacro UnregisterExt ".mkv"
  !insertmacro UnregisterExt ".mp4"
  !insertmacro UnregisterExt ".m4v"
  !insertmacro UnregisterExt ".avi"
  !insertmacro UnregisterExt ".mov"
  !insertmacro UnregisterExt ".wmv"
  !insertmacro UnregisterExt ".flv"
  !insertmacro UnregisterExt ".webm"
  !insertmacro UnregisterExt ".ts"
  !insertmacro UnregisterExt ".m2ts"
  !insertmacro UnregisterExt ".mpg"
  !insertmacro UnregisterExt ".mpeg"
  !insertmacro UnregisterExt ".ogv"
  !insertmacro UnregisterExt ".mp3"
  !insertmacro UnregisterExt ".flac"
  !insertmacro UnregisterExt ".wav"
  !insertmacro UnregisterExt ".ogg"
  !insertmacro UnregisterExt ".opus"
  !insertmacro UnregisterExt ".m4a"
  !insertmacro UnregisterExt ".aac"
  !insertmacro UnregisterExt ".wma"
  !insertmacro UnregisterExt ".alac"
  !insertmacro UnregisterExt ".m3u"
  !insertmacro UnregisterExt ".m3u8"
  !insertmacro UnregisterExt ".pls"
  !insertmacro UnregisterExt ".xspf"

  ; Remove app registry keys
  DeleteRegKey HKLM "${UNINST_KEY}"
  DeleteRegKey HKLM "${APP_PATHS_KEY}"
  DeleteRegKey HKLM "Software\${PRODUCT_SHORTNAME}"

  ; Remove installed files
  RMDir /r "$INSTDIR"
  System::Call 'shell32.dll::SHChangeNotify(i 0x08000000, i 0, i 0, i 0)'
SectionEnd

Section /o "un.Delete Preferences, Continue Watching & Shaders" UnSecPrefs
  RMDir /r "$APPDATA\${PRODUCT_SHORTNAME}"
SectionEnd

!insertmacro MUI_UNFUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${UnSecCore} "Removes ${PRODUCT_NAME}, shortcuts, context menus, and file associations."
  !insertmacro MUI_DESCRIPTION_TEXT ${UnSecPrefs} "Also deletes saved settings, Continue Watching history, mpv.conf, and user GLSL shaders in AppData."
!insertmacro MUI_UNFUNCTION_DESCRIPTION_END
