add_executable(ZKSceneLayersTests SceneLayersTests.cpp)
target_include_directories(ZKSceneLayersTests PRIVATE "${PROJECT_SOURCE_DIR}/Platform/ZKRender")
target_link_libraries(ZKSceneLayersTests PRIVATE vsg::vsg)
add_test(NAME ZKSceneLayersTests COMMAND ZKSceneLayersTests)

add_executable(ZKFrameSchedulerTests FrameSchedulerTests.cpp)
target_include_directories(ZKFrameSchedulerTests PRIVATE "${PROJECT_SOURCE_DIR}/Platform/ZKRender")
target_link_libraries(ZKFrameSchedulerTests PRIVATE Qt6::Core)
add_test(NAME ZKFrameSchedulerTests COMMAND ZKFrameSchedulerTests)
set_tests_properties(ZKFrameSchedulerTests PROPERTIES TIMEOUT 5)

option(ZK_TEST_VULKAN_VIEW "Run windowed Qt/Vulkan viewport tests" OFF)
option(ZK_TEST_VULKAN_DEVICE "Run Vulkan device tests without a desktop" OFF)
if(ZK_TEST_VULKAN_DEVICE OR ZK_TEST_VULKAN_VIEW)
    add_executable(ZKRenderDeviceTests RenderDeviceTests.cpp)
    target_include_directories(ZKRenderDeviceTests PRIVATE "${PROJECT_SOURCE_DIR}/Platform/ZKRender")
    target_link_libraries(ZKRenderDeviceTests PRIVATE vsg::vsg)
    add_test(NAME ZKRenderDeviceTests COMMAND ZKRenderDeviceTests)
    set_tests_properties(ZKRenderDeviceTests PROPERTIES TIMEOUT 30)
endif()

if(ZK_TEST_VULKAN_VIEW)
    add_executable(ZKRenderViewTests RenderViewTests.cpp)
    target_link_libraries(ZKRenderViewTests PRIVATE ZKRender vsg::vsg)
    add_test(NAME ZKRenderViewTests COMMAND ZKRenderViewTests)
    set_tests_properties(ZKRenderViewTests PROPERTIES TIMEOUT 30 ENVIRONMENT "ZK_RENDER_TRACE=1;QT_FORCE_STDERR_LOGGING=1")
endif()

if(NOT TARGET ZKApp OR NOT EXISTS "${PROJECT_SOURCE_DIR}/Platform/ZKAppTests/main.cpp")
    return()
endif()

add_executable(ZKAppRuntimeTests "${PROJECT_SOURCE_DIR}/Platform/ZKAppTests/main.cpp")
add_executable(ZK::ZKAppRuntimeTests ALIAS ZKAppRuntimeTests)

zk_configure_target(ZKAppRuntimeTests)

target_link_libraries(ZKAppRuntimeTests PRIVATE Qt6::Core ZKApp)
target_include_directories(ZKAppRuntimeTests PRIVATE "${PROJECT_SOURCE_DIR}/Platform/ZKApp")

add_test(NAME ZKAppRuntimeTests COMMAND ZKAppRuntimeTests)
