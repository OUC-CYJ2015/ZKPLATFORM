add_executable(ZKControlGallery main.cpp)
zk_configure_target(ZKControlGallery)
target_link_libraries(ZKControlGallery PRIVATE ZK::ZKUIControls)

if(ZK_BUILD_TESTS)
    add_test(NAME ZKGallerySmoke COMMAND ZKControlGallery --smoke $<BOOL:${ZK_ENABLE_FLUENT_UI}>)
    set_tests_properties(ZKGallerySmoke PROPERTIES TIMEOUT 20 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
