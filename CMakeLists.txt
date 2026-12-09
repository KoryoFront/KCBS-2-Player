cmake_minimum_required(VERSION 3.16)
project(kcbs2-drm-player LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(KCBS2_WINDOWS OFF)
if(CMAKE_SYSTEM_NAME STREQUAL "Windows" OR MINGW OR WIN32)
    set(KCBS2_WINDOWS ON)
endif()

add_subdirectory(core)

if(KCBS2_WINDOWS)
    # ---------------------------------------------------------------- Windows
    # Static mingw-w64 build: every dependency is linked in, so the result is a
    # single self-contained .exe with no installer and no DLLs to ship.
    find_package(Threads REQUIRED)
    find_library(KCBS2_GLFW3 NAMES glfw3 REQUIRED)
    find_library(KCBS2_PORTAUDIO NAMES portaudio REQUIRED)
    find_library(KCBS2_FFTW3F NAMES fftw3f REQUIRED)
    find_package(OpenGL REQUIRED)

    add_library(kcbs2_imgui STATIC
        third_party/imgui/imgui.cpp
        third_party/imgui/imgui_draw.cpp
        third_party/imgui/imgui_tables.cpp
        third_party/imgui/imgui_widgets.cpp
        third_party/imgui/imgui_impl_glfw.cpp
        third_party/imgui/imgui_impl_opengl3.cpp
    )
    target_include_directories(kcbs2_imgui PUBLIC third_party/imgui $ENV{HOME}/win64/include)
    target_link_libraries(kcbs2_imgui PUBLIC ${KCBS2_GLFW3} OpenGL::GL)

    add_executable(kcbs2-drm-player WIN32
        src/main.cpp
        src/ui_app.cpp
        src/player_controller.cpp
        src/dsp_ddc.cpp
        src/fft_waterfall.cpp
        src/audio_out.cpp
        src/sources/iq_source.cpp
        src/sources/file_source.cpp
        src/sources/rtlsdr_source.cpp
        src/sources/uhd_source.cpp
        src/sources/airspyhf_source.cpp
        src/sources/hackrf_source.cpp
        src/sources/net_iq_source.cpp
    )
    target_include_directories(kcbs2-drm-player PRIVATE src ${CMAKE_SOURCE_DIR}/build-tools/win-include)
    target_compile_definitions(kcbs2-drm-player PRIVATE KCBS2_NO_TLS=1 NOMINMAX WIN32_LEAN_AND_MEAN)
    target_compile_options(kcbs2-drm-player PRIVATE -O2 -w)
    target_link_libraries(kcbs2-drm-player PRIVATE
        kcbs2_drm_core kcbs2_imgui
        ${KCBS2_GLFW3} ${KCBS2_PORTAUDIO} ${KCBS2_FFTW3F}
        OpenGL::GL
        ws2_32 winmm ole32 comdlg32 gdi32 user32 shell32 advapi32 setupapi uuid
        Threads::Threads
    )
    set_target_properties(kcbs2-drm-player PROPERTIES OUTPUT_NAME "KCBS-2-Player")
    # static runtime so no libstdc++/libgcc DLLs are needed
    target_link_options(kcbs2-drm-player PRIVATE
        -static -static-libgcc -static-libstdc++ -mwindows)

else()
    # ------------------------------------------------------------------ Linux
    find_package(PkgConfig REQUIRED)
    find_package(OpenGL REQUIRED)
    find_package(OpenSSL REQUIRED)
    find_package(Threads REQUIRED)

    pkg_check_modules(GLFW3 REQUIRED IMPORTED_TARGET glfw3)
    pkg_check_modules(PORTAUDIO REQUIRED IMPORTED_TARGET portaudio-2.0)
    pkg_check_modules(FFTW3F REQUIRED IMPORTED_TARGET fftw3f)

    add_library(kcbs2_imgui STATIC
        third_party/imgui/imgui.cpp
        third_party/imgui/imgui_draw.cpp
        third_party/imgui/imgui_tables.cpp
        third_party/imgui/imgui_widgets.cpp
        third_party/imgui/imgui_impl_glfw.cpp
        third_party/imgui/imgui_impl_opengl3.cpp
    )
    target_include_directories(kcbs2_imgui PUBLIC third_party/imgui)
    target_link_libraries(kcbs2_imgui PUBLIC PkgConfig::GLFW3 OpenGL::GL)

    add_executable(kcbs2-drm-player
        src/main.cpp
        src/ui_app.cpp
        src/player_controller.cpp
        src/dsp_ddc.cpp
        src/fft_waterfall.cpp
        src/audio_out.cpp
        src/sources/iq_source.cpp
        src/sources/file_source.cpp
        src/sources/rtlsdr_source.cpp
        src/sources/uhd_source.cpp
        src/sources/airspyhf_source.cpp
        src/sources/hackrf_source.cpp
        src/sources/net_iq_source.cpp
    )
    target_include_directories(kcbs2-drm-player PRIVATE src)
    target_compile_options(kcbs2-drm-player PRIVATE -O2 -Wall -Wextra -Wno-unused-parameter)
    target_link_libraries(kcbs2-drm-player PRIVATE
        kcbs2_drm_core kcbs2_imgui
        OpenGL::GL
        PkgConfig::GLFW3 PkgConfig::PORTAUDIO PkgConfig::FFTW3F
        OpenSSL::SSL OpenSSL::Crypto
        Threads::Threads
        ${CMAKE_DL_LIBS}
    )
endif()
