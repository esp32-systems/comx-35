# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      CMakeLists.txt
#       Purpose :   RP2350PC library
#
# *******************************************************************************************
# *******************************************************************************************
#
#       The whole library is a single Pico SDK style INTERFACE library, rp2350pc, so its
#       sources are compiled into the application using the application's settings
#       (DEBUG, RUNTIME, board, platform). This is the same approach as libdvi and the
#       SDK's own libraries.
#
#       Usage, from an application's CMakeLists.txt, after pico_sdk_init() :
#
#           add_subdirectory(<path>/library rp2350pc)
#           target_link_libraries(myapp rp2350pc)
#
# *******************************************************************************************

cmake_minimum_required(VERSION 3.13)

if (NOT TARGET pico_stdlib)
    message(FATAL_ERROR "rp2350pc library: call pico_sdk_init() before add_subdirectory() of this library")
endif()

#
#       PicoDVI is downloaded automatically, once, into <repository>/build/picodvi-<version>.
#       To use another copy instead, configure with -DRP2350PC_LIBDVI_DIR=<path>/software/libdvi.
#
set(PICODVI_VERSION dccd738bfa9af75badcb32acde3e41bd6a3fa30a CACHE STRING "PicoDVI version (git commit, tag or branch) to download")

if (NOT RP2350PC_LIBDVI_DIR)
    include(${CMAKE_CURRENT_LIST_DIR}/../environment/download.cmake)
    rp2350pc_download(_picodvi_dir picodvi https://github.com/Wren6991/PicoDVI.git ${PICODVI_VERSION})
    set(RP2350PC_LIBDVI_DIR "${_picodvi_dir}/software/libdvi")
endif()

if (NOT TARGET libdvi)
    add_subdirectory(${RP2350PC_LIBDVI_DIR} libdvi)
endif()

#
#       The library's parts, each in <part>/include and <part>/src.
#
set(RP2350PC_PARTS common dvi usb psram keyboard hid sound cpu1802)

add_library(rp2350pc INTERFACE)

foreach(part ${RP2350PC_PARTS})
    file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/${part}/src/*.[csS]")
    target_sources(rp2350pc INTERFACE ${sources})
    target_include_directories(rp2350pc INTERFACE ${CMAKE_CURRENT_LIST_DIR}/${part}/include)
endforeach()
#
#       The CDP1802 debugger (F6), only in applications that ask for it : CPU_DEBUGGER = 1 in
#       the application's Makefile, which passes -DCPU_DEBUGGER=ON to CMake.
#
option(CPU_DEBUGGER "Include the CDP1802 debugger" OFF)
target_include_directories(rp2350pc INTERFACE ${CMAKE_CURRENT_LIST_DIR}/cpu1802/debugger)
if (CPU_DEBUGGER)
    file(GLOB debugger CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/cpu1802/debugger/*.c")
    target_sources(rp2350pc INTERFACE ${debugger})
    target_compile_definitions(rp2350pc INTERFACE CPU_DEBUGGER)
endif()
target_include_directories(rp2350pc INTERFACE ${CMAKE_CURRENT_LIST_DIR}/include)          # rp2350pc.h

target_compile_definitions(rp2350pc INTERFACE
    DVI_USE_SIO_TMDS_ENCODER=0
    DVI_VERTICAL_REPEAT=2
    DVI_N_TMDS_BUFFERS=8
    DVI_1BPP_BIT_REVERSE=1
)

target_link_libraries(rp2350pc INTERFACE
    pico_stdlib
    pico_multicore
    pico_util
    pico_sync
    hardware_dma
    hardware_pwm
    libdvi
    tinyusb_host
    tinyusb_board
)
