cmake_minimum_required(VERSION 3.13)

include(${ROOTDIR}/environment/pico_sdk.cmake)

project(comx35)

pico_sdk_init()

option(USE_DEBUG "Build with debug support" ON)
if (USE_DEBUG)
 add_definitions(-DDEBUG)
endif()

add_subdirectory(${ROOTDIR}/library rp2350pc)

file(GLOB APP_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/app/*.c")
add_executable(comx35 main.c ${APP_SOURCES})
target_include_directories(comx35 PRIVATE ${CMAKE_CURRENT_LIST_DIR}/include)

target_link_libraries(comx35 PUBLIC rp2350pc)

pico_add_linker_script_override_path(comx35 ${CMAKE_CURRENT_LIST_DIR}/linker)     # CPU and display read only data in RAM
pico_add_extra_outputs(comx35)
