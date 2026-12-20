cmake_minimum_required(VERSION 3.21)
project(life VERSION 1.0 DESCRIPTION "Conway's Game of Life (SDL3 + Dear ImGui)" LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

get_property(multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT multi_config AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/SDL/CMakeLists.txt")
    message(FATAL_ERROR "Не найдены исходники SDL3 в third_party/SDL")
endif()
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(life_x11_extensions
        "XCURSOR=X11/Xcursor/Xcursor.h"
        "XDBE=X11/extensions/Xdbe.h"
        "XINPUT=X11/extensions/XInput2.h"
        "XFIXES=X11/extensions/Xfixes.h"
        "XSYNC=X11/extensions/sync.h"
        "XRANDR=X11/extensions/Xrandr.h"
        "XSCRNSAVER=X11/extensions/scrnsaver.h"
        "XSHAPE=X11/extensions/shape.h"
        "XTEST=X11/extensions/XTest.h")
    foreach(entry IN LISTS life_x11_extensions)
        string(REPLACE "=" ";" entry "${entry}")
        list(GET entry 0 name)
        list(GET entry 1 header)
        unset(LIFE_${name}_HEADER CACHE)
        find_file(LIFE_${name}_HEADER NAMES "${header}")
        if(LIFE_${name}_HEADER)
            unset(SDL_X11_${name} CACHE)
        else()
            set(SDL_X11_${name} OFF CACHE BOOL "" FORCE)
            message(STATUS "Нет ${header}: SDL соберётся без расширения X11 ${name}")
        endif()
    endforeach()
    if(NOT LIFE_XINPUT_HEADER)
        set(SDL_X11_XFIXES OFF CACHE BOOL "" FORCE)
    endif()
endif()

add_subdirectory(third_party/SDL EXCLUDE_FROM_ALL)

set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui")
add_library(imgui STATIC
    "${IMGUI_DIR}/imgui.cpp"
    "${IMGUI_DIR}/imgui_demo.cpp"
    "${IMGUI_DIR}/imgui_draw.cpp"
    "${IMGUI_DIR}/imgui_tables.cpp"
    "${IMGUI_DIR}/imgui_widgets.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_sdlrenderer3.cpp")
target_include_directories(imgui PUBLIC "${IMGUI_DIR}" "${IMGUI_DIR}/backends")
target_link_libraries(imgui PUBLIC SDL3::SDL3)

function(life_setup_target target)
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    if(MSVC)
        target_compile_options(${target} PRIVATE /utf-8 /W4 /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

add_library(life_core STATIC
    src/core/pattern.cpp
    src/core/rule.cpp
    src/core/world.cpp)
life_setup_target(life_core)

set(FONT_TTF "${IMGUI_DIR}/misc/fonts/Roboto-Medium.ttf")
set(FONT_CPP "${CMAKE_CURRENT_BINARY_DIR}/generated/font_roboto.cpp")
add_custom_command(
    OUTPUT "${FONT_CPP}"
    COMMAND "${CMAKE_COMMAND}" "-DINPUT=${FONT_TTF}" "-DOUTPUT=${FONT_CPP}" -DSYMBOL=kRobotoMediumTtf
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_file.cmake"
    DEPENDS "${FONT_TTF}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_file.cmake"
    COMMENT "Embedding Roboto font"
    VERBATIM)

add_executable(life WIN32
    src/main.cpp
    src/app.cpp
    "${FONT_CPP}")
life_setup_target(life)
target_link_libraries(life PRIVATE life_core imgui SDL3::SDL3)

enable_testing()
add_executable(life_tests tests/test_life.cpp)
life_setup_target(life_tests)
target_link_libraries(life_tests PRIVATE life_core)
add_test(NAME core COMMAND life_tests)

get_filename_component(LIFE_DIR_NAME "${CMAKE_CURRENT_SOURCE_DIR}" NAME)
get_filename_component(LIFE_PARENT_DIR "${CMAKE_CURRENT_SOURCE_DIR}" DIRECTORY)
add_custom_target(submission
    COMMAND "${CMAKE_COMMAND}" -E tar cf "${CMAKE_BINARY_DIR}/life-project.zip" --format=zip --
            "${LIFE_DIR_NAME}/CMakeLists.txt"
            "${LIFE_DIR_NAME}/README.md"
            "${LIFE_DIR_NAME}/cmake"
            "${LIFE_DIR_NAME}/docs"
            "${LIFE_DIR_NAME}/src"
            "${LIFE_DIR_NAME}/tests"
            "${LIFE_DIR_NAME}/third_party"
    WORKING_DIRECTORY "${LIFE_PARENT_DIR}"
    COMMENT "Packing project into life-project.zip"
    VERBATIM)
