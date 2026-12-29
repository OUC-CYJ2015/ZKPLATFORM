zk_collect_sources(ZKPlugin_SOURCES BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

add_library(ZKPlugin ${ZKPlugin_SOURCES} PluginContext.h)
set_target_properties(ZKPlugin PROPERTIES AUTOMOC ON)
add_library(ZK::ZKPlugin ALIAS ZKPlugin)

zk_configure_target(ZKPlugin)

target_compile_definitions(ZKPlugin PRIVATE ZKPLUGIN_LIB)
target_link_libraries(ZKPlugin PUBLIC Qt6::Core)

target_include_directories(
    ZKPlugin
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/ZKPlugin>"
)

install(
    TARGETS ZKPlugin
    EXPORT ZKPlatformTargets
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
)

install(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/ZKPlugin"
    COMPONENT ZKPluginHeaders
    FILES_MATCHING
        PATTERN "*.h"
        PATTERN "*.hpp"
        PATTERN "stdafx.h" EXCLUDE
        PATTERN "*_p.h" EXCLUDE
)
