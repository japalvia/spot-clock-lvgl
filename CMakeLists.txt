cmake_minimum_required(VERSION 3.12)
project(spot_clock_lvgl C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Raspberry Pi (armv7) cross build vs. host build.
# CMAKE_CROSSCOMPILING is set by CMake when a toolchain file is used.
if(CMAKE_CROSSCOMPILING)
    # Selects the fbdev/evdev display+input drivers in lv_conf.h.
    add_compile_definitions(SPOT_CLOCK_PI)
endif()

# --- LVGL -------------------------------------------------------------------
# Point LVGL at our vendored lv_conf.h (kept inside third_party/lvgl).
set(LV_BUILD_CONF_PATH
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lvgl/lv_conf.h"
    CACHE PATH "Path to lv_conf.h" FORCE)
set(LV_BUILD_INSTALL OFF CACHE BOOL "" FORCE)
set(LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
# ThorVG (vector graphics) is unused here and would drag in a C++ build that
# needs the sysroot multiarch headers; keep it off.  Matches LV_USE_THORVG 0.
set(CONFIG_LV_USE_THORVG OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/lvgl)

# --- Application ------------------------------------------------------------
add_executable(spot-clock
    src/main.c
    third_party/cJSON/cJSON.c
)

target_include_directories(spot-clock PRIVATE
    src
    third_party/cJSON
)

target_link_libraries(spot-clock PRIVATE lvgl)

if(CMAKE_CROSSCOMPILING)
    # libcurl is provided by the sysroot; dynamic linking only needs -lcurl.
    target_link_libraries(spot-clock PRIVATE curl)
else()
    # Host build: SDL2 window + libcurl.
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL2 REQUIRED sdl2)
    pkg_check_modules(CURL REQUIRED libcurl)

    target_link_libraries(spot-clock PRIVATE
        ${SDL2_LIBRARIES}
        ${CURL_LIBRARIES}
    )
    target_include_directories(spot-clock PRIVATE
        ${SDL2_INCLUDE_DIRS}
        ${CURL_INCLUDE_DIRS}
    )
    target_compile_options(spot-clock PRIVATE
        ${SDL2_CFLAGS_OTHER}
        ${CURL_CFLAGS_OTHER}
    )
endif()