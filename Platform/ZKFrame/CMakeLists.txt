if(WIN32)
    add_executable(ZKFrame WIN32 main.cpp)
else()
    add_executable(ZKFrame main.cpp)
endif()
add_executable(ZK::ZKFrame ALIAS ZKFrame)

zk_configure_target(ZKFrame)
target_sources(ZKFrame PRIVATE PluginHostServices.cpp PluginHostServices.h PluginViewport.cpp)
target_link_libraries(ZKFrame PRIVATE ZKPlugin)

target_link_libraries(
    ZKFrame
    PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        ZKApp
        ZKGui
        ZKRes
        ZKI18n
        ZKRender
        ZKRibbon
)

add_dependencies(ZKFrame zk_i18n_qm)

foreach(_qm_name IN LISTS ZK_I18N_QM_BASENAMES)
    add_custom_command(
        TARGET ZKFrame POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ZKFrame>/translations"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${ZK_I18N_QM_DIR}/${_qm_name}"
            "$<TARGET_FILE_DIR:ZKFrame>/translations/${_qm_name}"
        COMMENT "Deploy translation ${_qm_name}"
        VERBATIM
    )
endforeach()

install(
    TARGETS ZKFrame
    EXPORT ZKPlatformTargets
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    BUNDLE DESTINATION "${CMAKE_INSTALL_BINDIR}"
)

# Hint for IDE / launch.json: ZKFrame.exe lands in ${CMAKE_BINARY_DIR}/bin/<Config>/
set(
    ZK_FRAME_RUNTIME_OUTPUT_DIR
    "${CMAKE_BINARY_DIR}/bin/$<CONFIG>"
    CACHE INTERNAL "Directory containing ZKFrame.exe after build"
)
zk_attach_plugin_host(ZKFrame)
