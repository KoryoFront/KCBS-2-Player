cmake_minimum_required(VERSION 3.16)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(KCBS2_THIRD_PARTY ${CMAKE_CURRENT_SOURCE_DIR}/../third_party)

if(NOT TARGET fdk-aac)
    set(BUILD_SHARED_LIBS OFF)
    add_subdirectory(${KCBS2_THIRD_PARTY}/fdk-aac ${CMAKE_CURRENT_BINARY_DIR}/fdk-aac EXCLUDE_FROM_ALL)
endif()

file(GLOB_RECURSE DRM_FDK_HEADERS ${KCBS2_THIRD_PARTY}/fdk-aac/*/include/*.h)
foreach(header IN LISTS DRM_FDK_HEADERS)
    get_filename_component(name ${header} NAME)
    configure_file(${header} ${CMAKE_CURRENT_BINARY_DIR}/include/fdk-aac/${name} COPYONLY)
endforeach()

include(${KCBS2_THIRD_PARTY}/dream/sources.cmake)

file(GLOB EVS_COM_SOURCES CONFIGURE_DEPENDS ${KCBS2_THIRD_PARTY}/evs/lib_com/*.c)
file(GLOB EVS_DEC_SOURCES CONFIGURE_DEPENDS ${KCBS2_THIRD_PARTY}/evs/lib_dec/*.c)
add_library(kcbs2_evs_dec STATIC
    ${EVS_COM_SOURCES}
    ${EVS_DEC_SOURCES}
    ${KCBS2_THIRD_PARTY}/evs/lib_enc/ACcontextMapping_enc.c
    ${KCBS2_THIRD_PARTY}/evs/lib_enc/ari_enc.c
)
target_include_directories(kcbs2_evs_dec PUBLIC
    ${KCBS2_THIRD_PARTY}/evs/lib_com
    ${KCBS2_THIRD_PARTY}/evs/lib_dec
    ${KCBS2_THIRD_PARTY}/evs/lib_enc
    ${CMAKE_CURRENT_SOURCE_DIR}/../build-tools/win-include
    $ENV{HOME}/win64/shim
)
target_compile_definitions(kcbs2_evs_dec PRIVATE
    exp2x_tab_long=evs_exp2x_tab_long
    exp2w_tab_long=evs_exp2w_tab_long
    exp2_tab_long=evs_exp2_tab_long
)
if(KCBS2_WINDOWS)
    # typedef.h picks its Word16/Flag definitions from a platform list that has no
    # mingw entry; __unix__ selects the plain 32-bit ones we already validate on Linux.
    target_compile_definitions(kcbs2_evs_dec PRIVATE __unix__)
endif()
target_compile_options(kcbs2_evs_dec PRIVATE -O2 -w)
if(CMAKE_C_COMPILER_ID MATCHES "^(AppleClang|Clang|GNU)$")
    target_compile_options(kcbs2_evs_dec PRIVATE -ffp-contract=off)
endif()

find_package(Threads REQUIRED)
if(KCBS2_WINDOWS)
    find_library(KCBS2_FFTW3 NAMES fftw3 REQUIRED)
    find_library(KCBS2_ZLIB  NAMES z REQUIRED)
    set(DRM_FFTW_TARGET ${KCBS2_FFTW3})
    set(DRM_ZLIB_TARGET ${KCBS2_ZLIB})
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(DRM_FFTW REQUIRED IMPORTED_TARGET fftw3)
    find_package(ZLIB REQUIRED)
    set(DRM_FFTW_TARGET PkgConfig::DRM_FFTW)
    set(DRM_ZLIB_TARGET ZLIB::ZLIB)
endif()

add_library(kcbs2_drm_core STATIC
    ${DREAM_SOURCES}
    ${KCBS2_THIRD_PARTY}/speexdsp/libspeexdsp/resample.c
    engine.cpp
    dprk_evs.cpp
    dprk_acelp_rt.cpp
    dprk_tcx_rt.cpp
    dprk_hq_rt.cpp
    dprk_text_keys.cpp
)

if(NOT APPLE)
    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/include/speexdsp_config_types.h
        "#ifndef KCBS2_SPEEXDSP_CONFIG_TYPES_H\n#define KCBS2_SPEEXDSP_CONFIG_TYPES_H\n#include <stdint.h>\ntypedef int16_t spx_int16_t;\ntypedef uint16_t spx_uint16_t;\ntypedef int32_t spx_int32_t;\ntypedef uint32_t spx_uint32_t;\n#endif\n")
endif()

if(KCBS2_WINDOWS)
    target_include_directories(kcbs2_drm_core PUBLIC $ENV{HOME}/win64/include)
    # Dream predates C++17: `using namespace std;` plus C++17's std::byte collides with
    # the Windows `byte` typedef in rpcndr.h, so compile those sources as C++14.
    # Only Dream's sources need the Winsock/byte-order shim: winsock2.h defines NO_DATA,
    # which collides with an EVS enum, so the EVS headers must not see it.
    set_source_files_properties(${DREAM_SOURCES} PROPERTIES COMPILE_FLAGS
        "-std=gnu++14 -include${CMAKE_CURRENT_SOURCE_DIR}/../build-tools/win-include/win_compat.h")
    # Dream tests `#ifdef WIN32` for its platform includes; mingw only defines _WIN32.
    # __unix__ selects the EVS Word16/Flag typedefs (see typedef.h) in the C++ solvers.
    target_compile_definitions(kcbs2_drm_core PRIVATE WIN32=1 __unix__ KCBS2_NO_DRM_SOUND=1)
endif()

target_include_directories(kcbs2_drm_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${KCBS2_THIRD_PARTY}/dream
    ${KCBS2_THIRD_PARTY}/dream/src
    ${KCBS2_THIRD_PARTY}/speexdsp/include
    ${CMAKE_CURRENT_BINARY_DIR}/include
)
target_compile_definitions(kcbs2_drm_core PRIVATE
    SDRPP_DRM_SPEEX_RESAMPLE
    HAVE_LIBFDK_AAC
    HAVE_USAC
    HAVE_LIBZ
    HAVE_STDINT_H
    FLOATING_POINT
    EXPORT=
    EXECUTABLE_NAME=\"kcbs2-drm-player\"
)
target_compile_options(kcbs2_drm_core PRIVATE -O2 -Wno-deprecated-declarations -Wno-write-strings)
target_link_libraries(kcbs2_drm_core PUBLIC
    fdk-aac
    kcbs2_evs_dec
    ${DRM_FFTW_TARGET}
    ${DRM_ZLIB_TARGET}
    Threads::Threads
)
