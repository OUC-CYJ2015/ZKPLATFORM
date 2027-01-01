add_subdirectory(unit)
add_subdirectory(selection)
add_subdirectory(geometry)

option(ZK_BUILD_RENDER_PROBES "Build isolated F01-03-03 window diagnostics" OFF)
if(ZK_BUILD_RENDER_PROBES)
    add_subdirectory(probes)
endif()

option(ZK_BUILD_RENDER_BENCHMARKS "Build isolated scene performance benchmarks" OFF)
if(ZK_BUILD_RENDER_BENCHMARKS)
    add_subdirectory(performance)
endif()
