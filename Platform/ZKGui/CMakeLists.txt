zk_collect_sources(ZKGui_SOURCES BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

add_library(ZKGui ${ZKGui_SOURCES})
add_library(ZK::ZKGui ALIAS ZKGui)

zk_configure_target(ZKGui)

target_compile_definitions(ZKGui PRIVATE ZKGUI_LIB)
target_link_libraries(ZKGui PRIVATE ZKGeom vsg::vsg ZK::ZKUIControls)
target_link_libraries(
    ZKGui
    PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        ZKApp
        ZKRes
        ZKI18n
        ZKRender
        ZKRibbon
)

target_include_directories(
    ZKGui
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/SDK/Include/ZKGui>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/ZKGui>"
)

install(
    TARGETS ZKGui
    EXPORT ZKPlatformTargets
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
)

install(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/ZKGui"
    FILES_MATCHING
        PATTERN "*.h"
        PATTERN "*.hpp"
        PATTERN "stdafx.h" EXCLUDE
        PATTERN "*WorkPlane_p.h" EXCLUDE
        PATTERN "*Snap*_p.h" EXCLUDE
        PATTERN "Cad*_p.h" EXCLUDE
)
