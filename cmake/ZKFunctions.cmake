function(zk_collect_sources out_var)
    set(options "")
    set(oneValueArgs BASE_DIR)
    set(multiValueArgs "")
    cmake_parse_arguments(ZK "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    if(NOT ZK_BASE_DIR)
        message(FATAL_ERROR "zk_collect_sources requires BASE_DIR")
    endif()

    file(GLOB_RECURSE _sources
        "${ZK_BASE_DIR}/*.cpp"
        "${ZK_BASE_DIR}/*.c"
        "${ZK_BASE_DIR}/*.cc"
        "${ZK_BASE_DIR}/*.qrc"
    )
    list(FILTER _sources EXCLUDE REGEX "stdafx\\.cpp$")
    set(${out_var} "${_sources}" PARENT_SCOPE)
endfunction()

function(zk_configure_target target)
    if(NOT TARGET ${target})
        message(FATAL_ERROR "zk_configure_target: target '${target}' does not exist")
    endif()
    set_target_properties(${target} PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )
    if(MSVC)
        target_compile_options(${target} PRIVATE /utf-8)
    endif()
endfunction()
