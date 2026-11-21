# Unified build output: executables/DLLs -> ${CMAKE_BINARY_DIR}/bin/<Config>, import libs -> lib/<Config>

function(zk_init_output_directories)
    set(ZK_OUTPUT_ROOT "${CMAKE_BINARY_DIR}" CACHE PATH "Root directory for unified CMake build outputs")

    set(_bin_root "${ZK_OUTPUT_ROOT}/bin")
    set(_lib_root "${ZK_OUTPUT_ROOT}/lib")

    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${_bin_root}" PARENT_SCOPE)
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${_bin_root}" PARENT_SCOPE)
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${_lib_root}" PARENT_SCOPE)

    foreach(_cfg IN ITEMS Debug Release RelWithDebInfo MinSizeRel)
        string(TOUPPER "${_cfg}" _ucfg)
        set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${_ucfg} "${_bin_root}/${_cfg}" PARENT_SCOPE)
        set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_${_ucfg} "${_bin_root}/${_cfg}" PARENT_SCOPE)
        set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_${_ucfg} "${_lib_root}/${_cfg}" PARENT_SCOPE)
    endforeach()

    message(STATUS "ZK output: RUNTIME -> ${_bin_root}/<Config>, ARCHIVE -> ${_lib_root}/<Config>")
endfunction()

function(zk_runtime_output_dir _out_config)
    if(CMAKE_CONFIGURATION_TYPES)
        set(${_out_config} "${CMAKE_BINARY_DIR}/bin/$<CONFIG>" PARENT_SCOPE)
    elseif(CMAKE_BUILD_TYPE)
        set(${_out_config} "${CMAKE_BINARY_DIR}/bin/${CMAKE_BUILD_TYPE}" PARENT_SCOPE)
    else()
        set(${_out_config} "${CMAKE_BINARY_DIR}/bin" PARENT_SCOPE)
    endif()
endfunction()
