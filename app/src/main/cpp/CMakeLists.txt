cmake_minimum_required(VERSION 3.22.1)
project(deskbox LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui)

add_library(deskbox SHARED
    src/jni_bridge.cpp
    src/theme.cpp
    src/ui_boot.cpp
    src/ui_home.cpp
    src/ui_desktops.cpp
    src/ui_packages.cpp
    src/ui_exe_manager.cpp
    src/ui_controls_logs.cpp
    src/ui_live_desktop.cpp
    src/desktop_os.cpp
    src/vnc_client.cpp
    src/re_analyzer.cpp
    src/main_engine.cpp
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)

target_include_directories(deskbox PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
)

target_compile_definitions(deskbox PRIVATE
    IMGUI_IMPL_OPENGL_ES3
)

target_compile_options(deskbox PRIVATE
    -O3
    -Wno-unused-parameter
    -Wno-missing-field-initializers
)

target_link_options(deskbox PRIVATE
    -Wl,-z,max-page-size=16384
)

target_link_libraries(deskbox
    GLESv3
    EGL
    android
    log
)
