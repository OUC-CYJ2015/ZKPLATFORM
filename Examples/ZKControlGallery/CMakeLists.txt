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
