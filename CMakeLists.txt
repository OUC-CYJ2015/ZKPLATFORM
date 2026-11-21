cmake_minimum_required(VERSION 3.16)

project(
    ZKPlatform
    VERSION 0.1.0
    DESCRIPTION "ZK platform build driven by CMake and Qt 6.5.3"
    LANGUAGES CXX
)

option(ZK_BUILD_TESTS "Build automated tests" ON)
option(ZK_BUILD_EXAMPLES "Build examples" ON)
option(ZK_BUILD_DOCS "Build documentation targets" OFF)
option(ZK_BUILD_APPLICATION "Build application layer targets" ON)
option(ZK_USE_FETCHCONTENT "Use FetchContent for optional dependencies" OFF)
option(ZK_BUILD_SHARED_LIBS "Build shared libraries instead of static libraries" OFF)

set(BUILD_SHARED_LIBS "${ZK_BUILD_SHARED_LIBS}")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include(GNUInstallDirs)
include(ZKFunctions)
include(ZKOutputDirectories)
include(ZKCompilerFlags)
include(ZKDependencies)

zk_init_output_directories()

include(ZKPackage)

if(NOT ZK_BUILD_SHARED_LIBS)
    add_compile_definitions(BUILD_STATIC)
endif()

add_subdirectory(Public)
add_subdirectory(Platform)

if(ZK_BUILD_EXAMPLES)
    add_subdirectory(Examples)
endif()

if(ZK_BUILD_TESTS)
    enable_testing()
    add_subdirectory(Tests)
endif()

install(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/SDK/Include/"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    FILES_MATCHING
        PATTERN "*.h"
        PATTERN "*.hpp"
)

install(
    EXPORT ZKPlatformTargets
    FILE ZKPlatformTargets.cmake
    NAMESPACE ZK::
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/ZKPlatform"
)

zk_enable_sdk_packaging()
