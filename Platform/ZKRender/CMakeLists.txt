zk_collect_sources(ZKRender_SOURCES BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

add_library(ZKRender ${ZKRender_SOURCES})
add_library(ZK::ZKRender ALIAS ZKRender)

zk_configure_target(ZKRender)

target_compile_definitions(ZKRender PRIVATE ZKRENDER_LIB)
target_link_libraries(ZKRender PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets)
target_link_libraries(ZKRender PRIVATE vsg::vsg vsgQt::vsgQt)

target_include_directories(
    ZKRender
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/SDK/Include/ZKRender>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/ZKRender>"
)

install(
    TARGETS ZKRender
    EXPORT ZKPlatformTargets
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
)

install(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/ZKRender"
    FILES_MATCHING
        PATTERN "*.h"
        PATTERN "*.hpp"
        PATTERN "*_p.h" EXCLUDE
)
