zk_collect_sources(ZKRibbon_SOURCES BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

add_library(ZKRibbon ${ZKRibbon_SOURCES})
add_library(ZK::ZKRibbon ALIAS ZKRibbon)

zk_configure_target(ZKRibbon)

target_compile_definitions(
    ZKRibbon
    PRIVATE
        ZKRIBBON_LIB
        ZKRIBBON_USE_3RDPARTY_FRAMELESSHELPER=0
        ZKRIBBON_ENABLE_SNAP_LAYOUT=0
)

target_link_libraries(ZKRibbon PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets)

target_include_directories(
    ZKRibbon
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/SDK/Include/ZKRibbon>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/ZKRibbon>"
)

install(
    TARGETS ZKRibbon
    EXPORT ZKPlatformTargets
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
)

install(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/ZKRibbon"
    FILES_MATCHING
        PATTERN "*.h"
        PATTERN "*.hpp"
        PATTERN "x64" EXCLUDE
)
