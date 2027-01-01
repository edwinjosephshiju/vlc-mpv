cmake_minimum_required(VERSION 3.16)
project(vlc-mpv LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt5 REQUIRED COMPONENTS Core Gui Widgets Svg)
find_path(MPV_INCLUDE_DIR mpv/client.h HINTS "C:/msys64/ucrt64/include" "${CMAKE_CURRENT_SOURCE_DIR}/../mpv/include" REQUIRED)
find_library(MPV_LIBRARY NAMES mpv libmpv HINTS "C:/msys64/ucrt64/lib" REQUIRED)

# Generate VLC-style ui/<name>.h headers from all 21 .ui files without altering VLC sources
file(GLOB VLC_UI_FILES "${CMAKE_CURRENT_SOURCE_DIR}/ui/ui/*.ui")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/ui")
set(VLC_UI_HEADERS "")
foreach(ui_file ${VLC_UI_FILES})
    get_filename_component(ui_name "${ui_file}" NAME_WE)
    set(out_header "${CMAKE_CURRENT_BINARY_DIR}/ui/${ui_name}.h")
    add_custom_command(
        OUTPUT "${out_header}"
        COMMAND Qt5::uic "${ui_file}" -o "${out_header}"
        DEPENDS "${ui_file}"
        COMMENT "UIC ${ui_name}.ui -> ui/${ui_name}.h"
    )
    list(APPEND VLC_UI_HEADERS "${out_header}")
endforeach()

# Collect all copied VLC 3.0.x Qt UI sources (excluding qt.cpp plugin entry point)
file(GLOB_RECURSE VLC_QT_CPP "${CMAKE_CURRENT_SOURCE_DIR}/ui/*.cpp")
file(GLOB_RECURSE VLC_QT_HPP "${CMAKE_CURRENT_SOURCE_DIR}/ui/*.hpp")
list(FILTER VLC_QT_CPP EXCLUDE REGEX ".*/ui/qt\\.cpp$")
list(FILTER VLC_QT_CPP EXCLUDE REGEX ".*/ui/dialogs/vlm\\.cpp$")
list(FILTER VLC_QT_HPP EXCLUDE REGEX ".*/ui/dialogs/vlm\\.hpp$")

# Keep all copied UI files + shim + main entry point
add_executable(vlc-mpv WIN32
    src/main.cpp
    src/app_features.cpp
    src/app_features.hpp
    src/mpv_features_dialog.cpp
    src/mpv_features_dialog.hpp
    shim/src/vlc_core_shim.cpp
    shim/src/mpv_engine.cpp
    ${VLC_QT_CPP}
    ${VLC_QT_HPP}
    ${VLC_UI_HEADERS}
    ui/vlc.qrc
    src/vlc-mpv.rc
)

target_include_directories(vlc-mpv PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/shim/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/shim/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/ui"
    "${CMAKE_CURRENT_BINARY_DIR}"
    "${MPV_INCLUDE_DIR}"
)

target_compile_definitions(vlc-mpv PRIVATE
    HAVE_CONFIG_H
    QT_USE_QSTRINGBUILDER
    QT_NO_CAST_FROM_BYTEARRAY
    QT_GUI_PRIVATE
    _WIN32_WINNT=0x0601
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    UNICODE
    _UNICODE
)

# Check Qt5 Gui private headers (needed by interface_widgets.cpp for qplatformnativeinterface.h)
target_include_directories(vlc-mpv PRIVATE
    ${Qt5Gui_PRIVATE_INCLUDE_DIRS}
)

target_compile_options(vlc-mpv PRIVATE
    -Wno-deprecated-declarations
    -Wno-unused-parameter
    -Wno-sign-compare
    -Wno-missing-field-initializers
    -Wno-cast-function-type
    -Wno-overloaded-virtual
    -Wno-attributes
    -Wno-format-security
)

target_link_libraries(vlc-mpv PRIVATE
    Qt5::Core
    Qt5::Gui
    Qt5::Widgets
    Qt5::Svg
    "${MPV_LIBRARY}"
    comctl32
    uuid
    ole32
    shell32
    dwmapi
    dxgi
    gdi32
    user32
    ws2_32
)
