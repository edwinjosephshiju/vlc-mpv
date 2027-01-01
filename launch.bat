@echo off
setlocal
set "PATH=C:\msys64\ucrt64\bin;%PATH%"
set "QT_PLUGIN_PATH=C:\msys64\ucrt64\share\qt5\plugins"
start "" "%~dp0build\vlc-mpv.exe" %*
