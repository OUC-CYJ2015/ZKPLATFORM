add_executable(ZKControlGallery main.cpp)
zk_configure_target(ZKControlGallery)
target_link_libraries(ZKControlGallery PRIVATE ZK::ZKUIControls)

if(ZK_BUILD_TESTS)
    add_test(NAME ZKGallerySmoke COMMAND ZKControlGallery --smoke $<BOOL:${ZK_ENABLE_FLUENT_UI}>)
    set_tests_properties(ZKGallerySmoke PROPERTIES TIMEOUT 20 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

if(WIN32 AND ZK_UI_ONLY AND ZK_BUILD_SHARED_LIBS)
    add_custom_command(TARGET ZKControlGallery POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:ZKUIControls>" "$<TARGET_FILE_DIR:ZKControlGallery>"
        VERBATIM)
endif()

if(ZK_BUILD_TESTS)
    set(gui_dir "${PROJECT_SOURCE_DIR}/Platform/ZKGui")
    add_executable(ZKViewCubeDialogTests ViewCubeDialogTests.cpp
                   "${gui_dir}/ViewCubeSettingsDialog.cpp")
    zk_configure_target(ZKViewCubeDialogTests)
    target_include_directories(ZKViewCubeDialogTests PRIVATE "${gui_dir}")
    target_link_libraries(ZKViewCubeDialogTests PRIVATE ZK::ZKUIControls)
    add_test(NAME ZKViewCubeDialogTests COMMAND ZKViewCubeDialogTests)
    set_tests_properties(ZKViewCubeDialogTests PROPERTIES TIMEOUT 20 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    if(WIN32 AND ZK_UI_ONLY AND ZK_BUILD_SHARED_LIBS)
        add_custom_command(TARGET ZKViewCubeDialogTests POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "$<TARGET_FILE:ZKUIControls>" "$<TARGET_FILE_DIR:ZKViewCubeDialogTests>"
            VERBATIM)
    endif()
endif()
