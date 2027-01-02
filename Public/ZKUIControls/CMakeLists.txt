zk_collect_sources(ZKUIControls_SOURCES BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

add_library(ZKUIControls ${ZKUIControls_SOURCES})
add_library(ZK::ZKUIControls ALIAS ZKUIControls)

zk_configure_target(ZKUIControls)

target_compile_definitions(ZKUIControls PRIVATE ZKUICONTROLS_LIB)
target_link_libraries(ZKUIControls PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets)
if(NOT ZK_BUILD_SHARED_LIBS)
    target_compile_definitions(ZKUIControls PUBLIC BUILD_STATIC)
endif()
if(ZK_ENABLE_FLUENT_UI)
    target_link_libraries(ZKUIControls PRIVATE FluentQt::FluentQt)
    target_compile_definitions(ZKUIControls PRIVATE ZK_USE_FLUENT_UI)
endif()

if(ZK_UI_ONLY)
    install(DIRECTORY "${PROJECT_SOURCE_DIR}/SDK/Include/ZKUIControls/"
            DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/ZKUIControls")
endif()

target_include_directories(
    ZKUIControls
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/SDK/Include/ZKUIControls>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/ZKUIControls>"
)

install(
    TARGETS ZKUIControls
    EXPORT ZKPlatformTargets
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
)

install(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/ZKUIControls"
    FILES_MATCHING
        PATTERN "*.h"
        PATTERN "*.hpp"
        PATTERN "stdafx.h" EXCLUDE
)
