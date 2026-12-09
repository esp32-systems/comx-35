# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      pico_sdk.cmake
#       Purpose :   Find, or download, the Pico SDK and initialise it.
#
# *******************************************************************************************
# *******************************************************************************************
#
#       Include this in an application's CMakeLists.txt *before* project() :
#
#           include(${ROOTDIR}/environment/pico_sdk.cmake)
#
#       The SDK is downloaded once, into <repository>/build/pico-sdk-<version>, and shared by
#       every application. Only the tinyusb submodule is fetched.
#
#       To use an installed copy instead, configure with -DPICO_SDK_PATH=<path>.
#
# *******************************************************************************************

set(PICO_SDK_VERSION 2.3.1 CACHE STRING "Pico SDK version (git tag) to download")

if (NOT PICO_SDK_PATH)
    include(${CMAKE_CURRENT_LIST_DIR}/download.cmake)
    rp2350pc_download(PICO_SDK_PATH pico-sdk https://github.com/raspberrypi/pico-sdk.git
                      ${PICO_SDK_VERSION} SUBMODULES lib/tinyusb)
endif()

include(${PICO_SDK_PATH}/pico_sdk_init.cmake)
