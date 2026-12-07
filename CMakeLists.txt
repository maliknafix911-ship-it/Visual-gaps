
cmake_minimum_required(VERSION 3.21)

project(VisualGaps VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

if ("${CMAKE_SYSTEM_NAME}" STREQUAL "iOS" OR IOS)
    set(CMAKE_OSX_ARCHITECTURES "arm64")
else()
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64")
endif()

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Unable to find Geode SDK!")
endif()

message(STATUS "Found Geode SDK: $ENV{GEODE_SDK}")

file(
    GLOB_RECURSE SOURCES
    CONFIGURE_DEPENDS
    src/*.cpp
)

if (NOT SOURCES)
    message(FATAL_ERROR "No source files found in src/")
endif()

add_library(${PROJECT_NAME} SHARED ${SOURCES})

add_subdirectory(
    $ENV{GEODE_SDK}
    ${CMAKE_CURRENT_BINARY_DIR}/geode
)

setup_geode_mod(${PROJECT_NAME})

# The vendored gd-levelgen simulator depends on strict IEEE floating-point
# operation ordering for parity with its Python reference implementation.
set(VG_GDSIM_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/third_party/gdlevelgen/gdsim.cpp")
if (MSVC)
    set_source_files_properties("${VG_GDSIM_SOURCE}" PROPERTIES COMPILE_OPTIONS "/fp:precise")
else()
    set_source_files_properties("${VG_GDSIM_SOURCE}" PROPERTIES COMPILE_OPTIONS "-ffp-contract=off;-fno-fast-math")
endif()
