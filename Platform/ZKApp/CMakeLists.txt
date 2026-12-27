find_package(Qt6 6.5 REQUIRED COMPONENTS Sql)
zk_collect_sources(ZKApp_SOURCES BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

add_library(ZKApp ${ZKApp_SOURCES})
add_library(ZK::ZKApp ALIAS ZKApp)

zk_configure_target(ZKApp)

target_link_libraries(ZKApp PRIVATE Qt6::Sql)
target_compile_definitions(ZKApp PRIVATE ZKAPP_LIB)
target_link_libraries(ZKApp PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets)

target_include_directories(
    ZKApp
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/SDK/Include/ZKApp>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/ZKApp>"
)

install(
    TARGETS ZKApp
    EXPORT ZKPlatformTargets
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
)

install(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/ZKApp"
    FILES_MATCHING
        PATTERN "*.h"
        PATTERN "*.hpp"
        PATTERN "stdafx.h" EXCLUDE
)
