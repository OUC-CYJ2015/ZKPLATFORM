# Diagnostic processes are not registered as acceptance tests.
add_executable(ZKRenderProbe RenderProbe.cpp ProbeTrace.h)
target_include_directories(ZKRenderProbe PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../unit")
target_link_libraries(ZKRenderProbe PRIVATE ZKRender Qt6::Widgets vsg::vsg vsgQt::vsgQt)
if(WIN32)
    target_link_libraries(ZKRenderProbe PRIVATE dbghelp)
endif()
if(MSVC)
    target_compile_options(ZKRenderProbe PRIVATE /Zi)
    target_link_options(ZKRenderProbe PRIVATE /DEBUG:FULL)
endif()

add_custom_target(ZKRunRenderProbes
    COMMAND "${CMAKE_COMMAND}" "-DPROBE=$<TARGET_FILE:ZKRenderProbe>"
            "-DREPORT_DIR=${CMAKE_BINARY_DIR}/Testing/F01-03-03/$<CONFIG>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/RunProbes.cmake"
    DEPENDS ZKRenderProbe
    USES_TERMINAL VERBATIM)

# Independent Qt control, no link to the renderer or Vulkan.
add_executable(ZKQtWindowProbe QtWindowProbe.cpp ProbeTrace.h)
target_include_directories(ZKQtWindowProbe PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../unit")
target_link_libraries(ZKQtWindowProbe PRIVATE Qt6::Widgets)
if(WIN32)
    target_link_libraries(ZKQtWindowProbe PRIVATE user32)
    target_link_libraries(ZKRenderProbe PRIVATE user32)
endif()
if(TARGET ZKRenderViewTests)
    add_custom_target(ZKWindowDiagnostics DEPENDS ZKQtWindowProbe ZKRenderProbe
        ZKSceneLayersTests ZKFrameSchedulerTests ZKRenderDeviceTests ZKRenderViewTests)
    file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/WindowDiagnostics-$<CONFIG>.txt"
        CONTENT "$<TARGET_FILE:ZKQtWindowProbe>\n$<TARGET_FILE:ZKRenderProbe>\n")
endif()
