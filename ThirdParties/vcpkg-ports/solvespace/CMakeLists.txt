cmake_minimum_required(VERSION 3.18)

project(solvespace VERSION 3.3 LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

find_package(Eigen3 CONFIG REQUIRED)
find_package(mimalloc CONFIG REQUIRED)

set(SLVS_SOURCES
    src/constrainteq.cpp
    src/entity.cpp
    src/expr.cpp
    src/platform/platformbase.cpp
    src/system.cpp
    src/util.cpp
    src/slvs/lib.cpp
)

add_library(slvs ${SLVS_SOURCES})
add_library(solvespace::slvs ALIAS slvs)

target_compile_features(slvs PUBLIC cxx_std_11)
target_compile_definitions(slvs PRIVATE LIBRARY)
target_include_directories(slvs
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_link_libraries(slvs
    PRIVATE
        Eigen3::Eigen
        $<IF:$<TARGET_EXISTS:mimalloc-static>,mimalloc-static,mimalloc>
)

if(WIN32)
    target_compile_definitions(slvs PRIVATE
        WIN32
        NOMINMAX
        _CRT_SECURE_NO_WARNINGS
        _USE_MATH_DEFINES
    )
endif()

if(BUILD_SHARED_LIBS)
    target_compile_definitions(slvs PRIVATE EXPORT_DLL)
else()
    target_compile_definitions(slvs PUBLIC STATIC_LIB)
endif()

set_target_properties(slvs PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    PUBLIC_HEADER "${CMAKE_CURRENT_SOURCE_DIR}/include/slvs.h"
    VERSION "${PROJECT_VERSION}"
    SOVERSION 1
)

install(
    TARGETS slvs
    EXPORT solvespaceTargets
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    PUBLIC_HEADER DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
)
install(
    EXPORT solvespaceTargets
    FILE solvespaceTargets.cmake
    NAMESPACE solvespace::
    DESTINATION share/solvespace
)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/solvespaceConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/solvespaceConfig.cmake"
    INSTALL_DESTINATION share/solvespace
)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/solvespaceConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}"
    COMPATIBILITY SameMajorVersion
)
install(
    FILES
        "${CMAKE_CURRENT_BINARY_DIR}/solvespaceConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/solvespaceConfigVersion.cmake"
    DESTINATION share/solvespace
)
