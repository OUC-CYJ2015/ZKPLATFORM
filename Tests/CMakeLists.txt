add_subdirectory(unit)

option(ZK_BUILD_RENDER_PROBES "Build isolated F01-03-03 window diagnostics" OFF)
if(ZK_BUILD_RENDER_PROBES)
    add_subdirectory(probes)
endif()
