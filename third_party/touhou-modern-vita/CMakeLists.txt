cmake_minimum_required(VERSION 3.16)
project(touhou_vita_gxm LANGUAGES CXX)
add_library(touhou_vita_gxm STATIC GxmRenderer.cpp CoreRuntime.cpp)
target_include_directories(touhou_vita_gxm PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(touhou_vita_gxm PUBLIC cxx_std_17)
target_compile_options(touhou_vita_gxm PUBLIC -fno-short-enums)
target_link_options(touhou_vita_gxm INTERFACE -Wl,--defsym=__sce_headroom=0x10000)
target_link_options(touhou_vita_gxm INTERFACE -Wl,--wrap=sceKernelCreateThread)
target_compile_options(touhou_vita_gxm PRIVATE -O2 -ffp-contract=off -Wall -Wextra)
target_link_libraries(touhou_vita_gxm PUBLIC vita2d SceGxm_stub SceDisplay_stub
    SceSysmodule_stub SceAppMgr_stub SceCommonDialog_stub
    SceKernelThreadMgr_stub SceKernelDmacMgr_stub SceSysmem_stub m)
