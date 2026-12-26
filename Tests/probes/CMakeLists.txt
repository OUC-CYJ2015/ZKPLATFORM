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
