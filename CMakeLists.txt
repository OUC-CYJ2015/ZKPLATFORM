cmake_minimum_required(VERSION 3.16)

project(
    ZKPlatform
    VERSION 0.1.0
    DESCRIPTION "ZK platform build driven by CMake and Qt 6.5.3"
    LANGUAGES CXX
)

option(ZK_UI_ONLY "Build controls without the CAD stack" OFF)
option(ZK_ENABLE_FLUENT_UI "Use an installed FluentQt Widgets SDK" OFF)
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
if(ZK_UI_ONLY)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets)
else()
    include(ZKOutputDirectories)
    include(ZKCompilerFlags)
    include(ZKDependencies)
    zk_init_output_directories()
    include(ZKPackage)
endif()

if(ZK_ENABLE_FLUENT_UI)
    find_package(FluentQt CONFIG REQUIRED)
endif()

if(NOT ZK_BUILD_SHARED_LIBS)
    add_compile_definitions(BUILD_STATIC)
endif()

if(ZK_BUILD_TESTS)
    enable_testing()
endif()

if(ZK_UI_ONLY)
    add_subdirectory(Public/ZKUIControls)
else()
    add_subdirectory(Public)
    add_subdirectory(Platform)
    if(ZK_BUILD_TESTS)
        add_subdirectory(Tests)
    endif()
    install(
        DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/SDK/Include/"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        FILES_MATCHING PATTERN "*.h" PATTERN "*.hpp"
    )
endif()

if(ZK_BUILD_EXAMPLES)
    add_subdirectory(Examples/ZKControlGallery)
endif()

if(ZK_UI_ONLY)
    set(zk_export_dir "${CMAKE_INSTALL_LIBDIR}/cmake/ZKUIControls")
else()
    set(zk_export_dir "${CMAKE_INSTALL_LIBDIR}/cmake/ZKPlatform")
endif()

install(
    EXPORT ZKPlatformTargets
    FILE ZKPlatformTargets.cmake
    NAMESPACE ZK::
    DESTINATION "${zk_export_dir}"
)

if(ZK_UI_ONLY)
    include(CMakePackageConfigHelpers)
    configure_package_config_file(
        cmake/ZKUIControlsConfig.cmake.in
        "${CMAKE_CURRENT_BINARY_DIR}/ZKUIControlsConfig.cmake"
        INSTALL_DESTINATION "${zk_export_dir}"
    )
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/ZKUIControlsConfig.cmake"
            DESTINATION "${zk_export_dir}")
else()
    zk_enable_sdk_packaging()
endif()
