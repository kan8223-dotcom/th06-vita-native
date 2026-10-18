cmake_minimum_required(VERSION 3.20)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  if(DEFINED ENV{VITASDK})
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "Vita toolchain")
  else()
    message(FATAL_ERROR "Set VITASDK to the VitaSDK directory")
  endif()
endif()
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
project(th06_vita_native LANGUAGES C CXX)
include("${VITASDK}/share/vita.cmake" REQUIRED)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(TH06_VITA_TITLEID "TH06NV000" CACHE STRING "Vita title ID")
set(TH06_VITA_VERSION "1.0.0")
set(TH06_SHARED "${CMAKE_CURRENT_SOURCE_DIR}/third_party/touhou-modern-vita")
set(TH06_TDLS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/touhou_dls_common")
# Keep build-machine paths out of the executable (__FILE__ in asserts).
add_compile_options("-ffile-prefix-map=${CMAKE_CURRENT_SOURCE_DIR}=.")

find_path(TH06_SDL_INCLUDE SDL2/SDL.h REQUIRED)
find_path(TH06_TTF_INCLUDE SDL2/SDL_ttf.h REQUIRED)
find_path(TH06_IMAGE_INCLUDE SDL2/SDL_image.h REQUIRED)
find_package(SDL2 CONFIG REQUIRED)
find_package(SDL2_image CONFIG REQUIRED)
find_package(SDL2_ttf CONFIG REQUIRED)
find_package(PNG REQUIRED)
find_package(JPEG REQUIRED)
find_package(BZip2 REQUIRED)
# These VitaSDK static packages omit some transitive dependency metadata.
set_property(TARGET Freetype::Freetype APPEND PROPERTY INTERFACE_LINK_LIBRARIES PNG::PNG BZip2::BZip2 ZLIB::ZLIB)
set_property(TARGET SDL2_image::SDL2_image-static APPEND PROPERTY INTERFACE_LINK_LIBRARIES PNG::PNG JPEG::JPEG)

# Game engine (GensokyoClub/th06 portable branch lineage) and the Vita platform layer.
file(GLOB TH06_ENGINE CONFIGURE_DEPENDS src/*.cpp src/pbg3/*.cpp src/thirdparty/*.cpp)
list(APPEND TH06_ENGINE src/midi/MidiDefault.cpp vita/Platform.cpp vita/Startup.cpp vita/BootScreen.cpp
  vita/ExeIcon.cpp vita/MidiBuild.cpp vita/MidiBuildGame.cpp)
add_library(th06_engine OBJECT ${TH06_ENGINE})
target_include_directories(th06_engine PUBLIC src vita ${TH06_SHARED} ${TH06_TDLS}/include
  ${TH06_SDL_INCLUDE} ${TH06_TTF_INCLUDE} ${TH06_IMAGE_INCLUDE})
target_compile_definitions(th06_engine PUBLIC TH06_VITA=1 TH06_DIAG=0 TH_LANG=TH_JP TH_BOMB_LANG=TH_JP SDL_MAIN_HANDLED=1
  TH06_VITA_TITLEID="${TH06_VITA_TITLEID}" TH06_VITA_VERSION="${TH06_VITA_VERSION}")
target_compile_options(th06_engine PUBLIC -O2 -fsigned-char -fno-short-enums -ffp-contract=off -fno-strict-aliasing
  -include ${CMAKE_CURRENT_SOURCE_DIR}/vita/NativeConfig.hpp)

# MIDI through the user's gm.dls (vita/VitaMidi.cpp + touhou_dls_common),
# built without the engine's forced include.
add_library(th06_vita_midi STATIC vita/VitaMidi.cpp
  ${TH06_TDLS}/src/blob.cpp ${TH06_TDLS}/src/synth_tables.cpp ${TH06_TDLS}/src/msgs_control.cpp ${TH06_TDLS}/src/synth.cpp
  ${TH06_TDLS}/src/zun_seq.cpp ${TH06_TDLS}/src/smf_scan.cpp ${TH06_TDLS}/src/subset.cpp ${TH06_TDLS}/src/dls.cpp
  ${TH06_TDLS}/src/manifest.cpp ${TH06_TDLS}/src/sha256.cpp)
target_include_directories(th06_vita_midi PRIVATE ${TH06_TDLS}/include)
target_compile_options(th06_vita_midi PRIVATE -O2 -fno-short-enums -fno-exceptions -fno-rtti -ffp-contract=off)

add_subdirectory(${TH06_SHARED} shared-gxm)
add_executable(th06 vita/GxmGfx.cpp vita/SurfaceCopy.cpp)
target_link_libraries(th06 PRIVATE th06_engine th06_vita_midi SDL2_ttf::SDL2_ttf-static
  SDL2_image::SDL2_image-static SDL2::SDL2-static touhou_vita_gxm
  -lvita2d -lfreetype -lpng16 -lbz2 -lz # libvita2d text (vita/BootScreen.cpp) needs FreeType after it
  -Wl,--whole-archive pthread -Wl,--no-whole-archive m
  SceAudio_stub SceCtrl_stub SceTouch_stub SceHid_stub SceMotion_stub
  SceSysmodule_stub SceAppMgr_stub SceAppUtil_stub SceCommonDialog_stub
  SceIme_stub ScePower_stub SceIofilemgr_stub SceKernelThreadMgr_stub SceProcessmgr_stub)
target_link_options(th06 PRIVATE -Wl,--wrap=fopen -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/th06.map
  # vita/SurfaceCopy.cpp: one cached texture per surface instead of a new one every frame
  -Wl,--wrap=_ZN10AnmManager27CopySurfaceRectToBackBufferEiiiiiii
  -Wl,--wrap=_ZN10AnmManager23CopySurfaceToBackBufferEiiiii
  -Wl,--wrap=_ZN10AnmManager11LoadSurfaceEiPKc -Wl,--wrap=_ZN10AnmManager14ReleaseSurfaceEi)
vita_create_self(th06.self th06 UNSAFE)

set(TH06_SHADERS ${TH06_SHARED}/shaders)
file(GLOB_RECURSE TH06_LICENSE_FILES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS licenses/*)
set(TH06_LICENSE_ARGS)
foreach(f ${TH06_LICENSE_FILES})
  list(APPEND TH06_LICENSE_ARGS ${f} ${f})
endforeach()
vita_create_vpk(th06-vita-native.vpk ${TH06_VITA_TITLEID} th06.self
  VERSION "01.00" NAME "Touhou 6 Native Vita"
  FILE assets/icon0.png sce_sys/icon0.png
  ${TH06_SHADERS}/draw_v.gxp shaders/draw_v.gxp
  ${TH06_SHADERS}/draw_f.gxp shaders/draw_f.gxp
  ${TH06_SHADERS}/proven_uniform_f.gxp shaders/proven_uniform_f.gxp
  ${TH06_SHADERS}/proven_diffuse_f.gxp shaders/proven_diffuse_f.gxp
  ${TH06_SHADERS}/proven_tint_f.gxp shaders/proven_tint_f.gxp
  assets/NotoSansJP-Regular.ttf NotoSansJP-Regular.ttf
  README.md README.md README_EN.md README_EN.md LICENSE LICENSE CREDITS.md CREDITS.md THIRD_PARTY.md THIRD_PARTY.md
  ${TH06_LICENSE_ARGS})
