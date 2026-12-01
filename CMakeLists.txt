cmake_minimum_required(VERSION 3.21)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(MediaPauseAtPercent VERSION 1.0.0)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)
add_library(${PROJECT_NAME} SHARED ${SOURCES})

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Unable to find Geode SDK! Please define GEODE_SDK environment variable to point to Geode")
else()
    message(STATUS "Found Geode: $ENV{GEODE_SDK}")
endif()

add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)

setup_geode_mod(${PROJECT_NAME})

if (WIN32)
    # The media code talks to Windows directly and doesn't need Geode's headers,
    # so keep Geode's precompiled header out of it to avoid macro clashes.
    set_source_files_properties(src/MediaControl.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    # WinRT runtime (Windows media session controls)
    target_link_libraries(${PROJECT_NAME} windowsapp)
endif()
