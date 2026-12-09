#
#       To add a module, add it to include_directories and non bottom tier interface libraries
#       Could 'appify' this with a skeleton ?
#
cmake_minimum_required(VERSION 3.13)
project(runtime)

option(SDL_LOCATION "Use a specific location" OFF)
#
#       This forces RUNTIME compilation, which stops Pico libraries etc. being
#       installed.
#
add_compile_definitions(RUNTIME)
add_compile_definitions(DEBUG)
#
#       The CDP1802 debugger (library/cpu1802/debugger), as on the board, only if the
#       application asks for it (CPU_DEBUGGER = 1 in its Makefile). It runs normally
#       (F6 stops it) ; -debug starts it stopped, in the debugger.
#
option(CPU_DEBUGGER "Include the CDP1802 debugger" OFF)
if (CPU_DEBUGGER)
    add_compile_definitions(CPU_DEBUGGER)
endif()
#
#       BACKSLASH=1 makes file names use \ instead of / (Windows). The makefiles pass it;
#       if not given, it is set from the platform.
#
if (NOT DEFINED BACKSLASH)
    if (WIN32)
        set(BACKSLASH 1)
    else()
        set(BACKSLASH 0)
    endif()
endif()
add_compile_definitions(BACKSLASH=${BACKSLASH})
#
#       Compile options
#
add_compile_options(-Wall -Wno-unused-variable -Wno-unused-function -Werror -Wno-char-subscripts)
#
#       Include directory, one for each module.
#
include_directories(include)
set(LIBDIR ${ROOTDIR}/library)
include_directories(${LIBDIR}/include)
include_directories(${LIBDIR}/common/include)
include_directories(${LIBDIR}/dvi/include)
include_directories(${LIBDIR}/usb/include)
include_directories(${LIBDIR}/psram/include)
include_directories(${LIBDIR}/keyboard/include)
include_directories(${LIBDIR}/hid/include)
include_directories(${LIBDIR}/cpu1802/include)
include_directories(${LIBDIR}/cpu1802/debugger)
include_directories(${LIBDIR}/sound/include)
#
#       Add the SDL3 stuff
#
if(SDL_LOCATION)
    add_subdirectory(somewhere.sdl3.is EXCLUDE_FROM_ALL)
else()
    find_package(SDL3 REQUIRED CONFIG COMPONENTS SDL3)
endif()
#
#       Runtime source.
#
file(GLOB_RECURSE RUNTIME_SOURCES "source/*.c")
#
#       The module/app that one wishes to actually run.
#
file(GLOB APP_TOP_SOURCES "${APPDIR}/*.[csS]")
file(GLOB_RECURSE APP_SOURCES "${APPDIR}/app/*.[csS]")
file(GLOB_RECURSE APP_LIBRARY "${APPDIR}/library/*.[csS]")
include_directories(${APPDIR}/include)

#
#       Libraries out of the bottom interface tier than are required.
#
file(GLOB_RECURSE INPUT_LIB "${LIBDIR}/keyboard/src/*.[csS]" "${LIBDIR}/hid/src/*.[csS]")
file(GLOB_RECURSE CPU_LIB "${LIBDIR}/cpu1802/src/*.[csS]")
if (CPU_DEBUGGER)
    file(GLOB_RECURSE DEBUGGER_LIB "${LIBDIR}/cpu1802/debugger/*.[csS]")
    list(APPEND CPU_LIB ${DEBUGGER_LIB})
endif()
file(GLOB_RECURSE SOUND_LIB "${LIBDIR}/sound/src/*.[csS]")

add_executable(runtime 
    ${APP_TOP_SOURCES} ${APP_SOURCES} ${APP_LIBRARY} ${RUNTIME_SOURCES}
    ${LIBDIR}/dvi/src/dvi_driver.c
    ${LIBDIR}/usb/src/fileio/changedir.c
    ${INPUT_LIB} ${CPU_LIB} ${SOUND_LIB} ${MODES_LIB} ${PSRAM_LIB}
)

target_link_libraries(runtime PRIVATE SDL3::SDL3 m)
