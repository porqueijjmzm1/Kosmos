cmake_minimum_required(VERSION 3.21)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# iOS is arm64 only; Macs get both Apple silicon and Intel
if ("${CMAKE_SYSTEM_NAME}" STREQUAL "iOS" OR IOS)
    set(CMAKE_OSX_ARCHITECTURES "arm64")
else()
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64")
endif()

project(SpamBuffer VERSION 1.0.0)

add_library(${PROJECT_NAME} SHARED src/main.cpp)

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Unable to find Geode SDK! Please define GEODE_SDK environment variable to point to Geode")
endif()

add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)

# Geode's iOS bindings define the FMOD functions the game has built in without including
# FMOD's header (the same workaround as Kosmos)
if ((GEODE_TARGET_PLATFORM STREQUAL "iOS" OR IOS OR CMAKE_SYSTEM_NAME STREQUAL "iOS") AND TARGET GeodeBindings)
    target_compile_options(GeodeBindings PRIVATE "SHELL:-include fmod.h")
endif()

setup_geode_mod(${PROJECT_NAME})
