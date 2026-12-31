add_executable(ZKSceneBenchmark SceneBenchmark.cpp
    "${CMAKE_CURRENT_SOURCE_DIR}/../../Platform/ZKRender/SceneBatch.cpp")
target_link_libraries(ZKSceneBenchmark PRIVATE ZKRender vsg::vsg)
if(WIN32)
    target_link_libraries(ZKSceneBenchmark PRIVATE psapi user32 gdi32)
endif()
file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/SceneBenchmark-$<CONFIG>.txt"
     CONTENT "$<TARGET_FILE:ZKSceneBenchmark>")
foreach(pattern IN ITEMS array mixed)
    add_test(NAME ZKBenchmark_${pattern} COMMAND ZKSceneBenchmark --count 1000 --pattern ${pattern})
    set_tests_properties(ZKBenchmark_${pattern} PROPERTIES TIMEOUT 60)
endforeach()

add_executable(ZKViewportRayTests ViewportRayTests.cpp
    "${CMAKE_CURRENT_SOURCE_DIR}/../../Platform/ZKRender/SceneBatch.cpp")
target_link_libraries(ZKViewportRayTests PRIVATE ZKRender vsg::vsg)
add_test(NAME ZKViewportRayTests COMMAND ZKViewportRayTests)
set_tests_properties(ZKViewportRayTests PROPERTIES TIMEOUT 120)

add_executable(ZKChunkTests ChunkTests.cpp
    "${CMAKE_CURRENT_SOURCE_DIR}/../../Platform/ZKRender/SceneBatch.cpp")
target_link_libraries(ZKChunkTests PRIVATE ZKRender vsg::vsg)
add_test(NAME ZKChunkTests COMMAND ZKChunkTests)
set_tests_properties(ZKChunkTests PROPERTIES TIMEOUT 30)

if(TARGET ZKViewportIntegrationTests)
    add_test(NAME ZKChunkIntegrationTests COMMAND ZKViewportIntegrationTests --project-scale 10000)
    set_tests_properties(ZKChunkIntegrationTests PROPERTIES TIMEOUT 120)
    file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/ChunkIntegration-$<CONFIG>.txt"
         CONTENT "$<TARGET_FILE:ZKViewportIntegrationTests>")
endif()

add_executable(ZKInstanceTests InstanceTests.cpp
    "${CMAKE_CURRENT_SOURCE_DIR}/../../Platform/ZKRender/SceneBatch.cpp")
target_link_libraries(ZKInstanceTests PRIVATE ZKRender vsg::vsg)
add_test(NAME ZKInstanceTests COMMAND ZKInstanceTests)
set_tests_properties(ZKInstanceTests PROPERTIES TIMEOUT 120)

if(ZK_TEST_VULKAN_DEVICE OR ZK_TEST_VULKAN_VIEW)
    add_executable(ZKInstanceDeviceTests InstanceDeviceTests.cpp
        "${CMAKE_CURRENT_SOURCE_DIR}/../../Platform/ZKRender/SceneBatch.cpp")
    target_link_libraries(ZKInstanceDeviceTests PRIVATE ZKRender vsg::vsg)
    file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/InstanceDevice-$<CONFIG>.txt"
         CONTENT "$<TARGET_FILE:ZKInstanceDeviceTests>")
    add_test(NAME ZKQualityDeviceTests COMMAND ZKInstanceDeviceTests --quality)
    set_tests_properties(ZKQualityDeviceTests PROPERTIES TIMEOUT 60)
    add_test(NAME ZKInstanceDeviceTests COMMAND ZKInstanceDeviceTests)
    set_tests_properties(ZKInstanceDeviceTests PROPERTIES TIMEOUT 60)
endif()

if(ZK_TEST_VULKAN_VIEW)
    add_test(NAME ZKStartupPairTests COMMAND ZKSceneBenchmark --count 1000 --pattern array --views 1 --startup-pair)
    set_tests_properties(ZKStartupPairTests PROPERTIES TIMEOUT 90)
endif()

if(ZK_TEST_VULKAN_DEVICE OR ZK_TEST_VULKAN_VIEW)
    add_test(NAME ZKSharedGeometryTests COMMAND ZKInstanceDeviceTests --sharing)
    set_tests_properties(ZKSharedGeometryTests PROPERTIES TIMEOUT 180)
endif()
if(ZK_TEST_VULKAN_VIEW)
    add_test(NAME ZKSharedWindowTests COMMAND ZKSceneBenchmark --count 1000 --pattern mixed --views 3 --frames 5 --reopen 50)
    set_tests_properties(ZKSharedWindowTests PROPERTIES TIMEOUT 240
        ENVIRONMENT "ZK_RENDER_SHARE_GEOMETRY=1;ZK_RENDER_INSTANCING=1")
endif()

add_executable(ZKBvhTests BvhTests.cpp
    "${CMAKE_CURRENT_SOURCE_DIR}/../../Platform/ZKRender/SceneBatch.cpp")
target_link_libraries(ZKBvhTests PRIVATE ZKRender vsg::vsg)
if(WIN32)
    target_link_libraries(ZKBvhTests PRIVATE psapi)
endif()
file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/Bvh-$<CONFIG>.txt"
     CONTENT "$<TARGET_FILE:ZKBvhTests>")
add_test(NAME ZKBvhTests COMMAND ZKBvhTests)
set_tests_properties(ZKBvhTests PROPERTIES TIMEOUT 180)

add_executable(ZKVisibilityTests VisibilityTests.cpp
    "${CMAKE_CURRENT_SOURCE_DIR}/../../Platform/ZKRender/SceneBatch.cpp")
target_link_libraries(ZKVisibilityTests PRIVATE ZKRender vsg::vsg)
add_test(NAME ZKVisibilityTests COMMAND ZKVisibilityTests)
set_tests_properties(ZKVisibilityTests PROPERTIES TIMEOUT 90)
if(TARGET ZKInstanceDeviceTests)
    add_test(NAME ZKVisibilityDeviceTests COMMAND ZKInstanceDeviceTests --visibility)
    set_tests_properties(ZKVisibilityDeviceTests PROPERTIES TIMEOUT 60)
endif()
if(ZK_TEST_VULKAN_VIEW)
    add_test(NAME ZKVisibilityWindowTests COMMAND ZKSceneBenchmark --count 100000 --pattern mixed --views 1 --frames 5 --visibility)
    set_tests_properties(ZKVisibilityWindowTests PROPERTIES TIMEOUT 120
        ENVIRONMENT "ZK_RENDER_CULL=1;ZK_RENDER_LOD=1;ZK_RENDER_INSTANCING=1")
endif()
