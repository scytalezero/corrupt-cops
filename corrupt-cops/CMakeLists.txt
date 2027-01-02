cmake_minimum_required(VERSION 3.21)
project(CorruptCops CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "ViceHook plugins are x64 only")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # no VC++ redist needed

# The ViceHook SDK shared by this plugin. It must be the same version as the installed
# ViceHook.dll, or older (now 0.37.0).
set(VICEHOOK_SDK "${CMAKE_SOURCE_DIR}/../sdk/vicehook-0.37.0" CACHE PATH "ViceHook SDK folder (inc/ and lib/)")

# Kerosene's addon interface: a single header, so the mod has its page in the Kerosene menu.
set(KEROSENE_ADDON "${CMAKE_SOURCE_DIR}/../sdk/kerosene-addon-1.4" CACHE PATH "Folder with kerosene_addon.h")

add_library(CorruptCops SHARED src/plugin.cpp src/json.cpp src/locations.cpp src/policy.cpp src/survey.cpp src/presence.cpp src/lock.cpp)
set_target_properties(CorruptCops PROPERTIES SUFFIX ".asi")
target_include_directories(CorruptCops PRIVATE "${VICEHOOK_SDK}/inc" "${KEROSENE_ADDON}")
target_link_libraries(CorruptCops PRIVATE "${VICEHOOK_SDK}/lib/ViceHook.lib")
target_compile_definitions(CorruptCops PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(CorruptCops PRIVATE /W4 /WX /utf-8)
