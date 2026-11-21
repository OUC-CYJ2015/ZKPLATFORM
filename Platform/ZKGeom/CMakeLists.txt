zk_collect_sources(ZKGeom_SOURCES BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

add_library(ZKGeom ${ZKGeom_SOURCES})
add_library(ZK::ZKGeom ALIAS ZKGeom)

zk_configure_target(ZKGeom)

target_compile_definitions(ZKGeom PRIVATE ZKGEOM_LIB)
target_link_libraries(ZKGeom PUBLIC Qt6::Core ZKBase)
target_link_libraries(ZKGeom PRIVATE solvespace::slvs)

target_include_directories(
    ZKGeom
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/SDK/Include/ZKGeom>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/ZKGeom>"
)

install(
    TARGETS ZKGeom
    EXPORT ZKPlatformTargets
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
)

install(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/ZKGeom"
    FILES_MATCHING
        PATTERN "*.h"
        PATTERN "*.hpp"
        PATTERN "stdafx.h" EXCLUDE
)
