include(CMakeParseArguments)

function(zk_find_windeployqt _out_var)
    if(NOT WIN32)
        set(${_out_var} "" PARENT_SCOPE)
        return()
    endif()
    if(TARGET Qt6::windeployqt)
        get_target_property(_qt_tool Qt6::windeployqt IMPORTED_LOCATION)
        if(_qt_tool)
            set(${_out_var} "${_qt_tool}" PARENT_SCOPE)
            return()
        endif()
    endif()
    find_program(
        _windeployqt
        NAMES windeployqt windeployqt.exe
        HINTS
            "${Qt6_DIR}/../../../bin"
            "${Qt6_DIR}/../../.."
            "$ENV{QTDIR}/bin"
    )
    set(${_out_var} "${_windeployqt}" PARENT_SCOPE)
endfunction()

function(zk_add_windeployqt_targets)
    set(options "")
    set(oneValueArgs TARGET)
    set(multiValueArgs CONFIGS)
    cmake_parse_arguments(ZK "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    if(NOT WIN32)
        return()
    endif()
    if(NOT ZK_TARGET)
        message(FATAL_ERROR "zk_add_windeployqt_targets requires TARGET")
    endif()
    if(NOT TARGET ${ZK_TARGET})
        message(FATAL_ERROR "Target '${ZK_TARGET}' does not exist")
    endif()

    zk_find_windeployqt(_windeployqt)
    if(NOT _windeployqt)
        message(WARNING "windeployqt not found; zk_deploy_* targets will not be created")
        return()
    endif()

    if(NOT ZK_CONFIGS)
        if(CMAKE_CONFIGURATION_TYPES)
            set(ZK_CONFIGS Debug Release RelWithDebInfo MinSizeRel)
        elseif(CMAKE_BUILD_TYPE)
            set(ZK_CONFIGS "${CMAKE_BUILD_TYPE}")
        else()
            set(ZK_CONFIGS Release)
        endif()
    endif()

    set(_deploy_targets "")
    foreach(_cfg IN LISTS ZK_CONFIGS)
        set(_target_name "zk_deploy_${ZK_TARGET}_${_cfg}")
        set(_bin_dir "${CMAKE_BINARY_DIR}/bin/${_cfg}")

        add_custom_target(
            ${_target_name}
            COMMAND
                ${CMAKE_COMMAND}
                -DWINDEPLOYQT_EXECUTABLE=${_windeployqt}
                -DZK_DEPLOY_BIN_DIR=${_bin_dir}
                -DZK_DEPLOY_CONFIG=${_cfg}
                -DZK_DEPLOY_TARGET=${ZK_TARGET}
                -P "${CMAKE_SOURCE_DIR}/cmake/zkRunWindeployqt.cmake"
            DEPENDS ${ZK_TARGET}
            COMMENT "Deploy Qt runtime for ${ZK_TARGET} (${_cfg}) -> ${_bin_dir}"
            VERBATIM
        )
        list(APPEND _deploy_targets ${_target_name})
    endforeach()

    if(_deploy_targets)
        add_custom_target(zk_deploy_${ZK_TARGET} DEPENDS ${_deploy_targets})
        set_property(TARGET zk_deploy_${ZK_TARGET} PROPERTY FOLDER "ZK/Deploy")
        foreach(_t IN LISTS _deploy_targets)
            set_property(TARGET ${_t} PROPERTY FOLDER "ZK/Deploy")
        endforeach()
    endif()
endfunction()

function(zk_enable_sdk_packaging)
    set(
        ZK_SDK_STAGING_DIR
        "${CMAKE_BINARY_DIR}/sdk/Windows/x64"
        CACHE PATH "Staging directory for sdk_package (bin/lib layout)"
    )

    if(NOT ZK_BUILD_APPLICATION OR NOT TARGET ZKFrame)
        return()
    endif()

    zk_add_windeployqt_targets(TARGET ZKFrame)

    if(TARGET zk_deploy_ZKFrame_Release)
        add_custom_target(zk_deploy DEPENDS zk_deploy_ZKFrame_Release)
        set_property(TARGET zk_deploy PROPERTY FOLDER "ZK/Deploy")
    elseif(TARGET zk_deploy_ZKFrame)
        add_custom_target(zk_deploy DEPENDS zk_deploy_ZKFrame)
        set_property(TARGET zk_deploy PROPERTY FOLDER "ZK/Deploy")
    endif()

    if(NOT WIN32)
        return()
    endif()

    zk_find_windeployqt(_windeployqt)
    if(NOT _windeployqt)
        message(WARNING "windeployqt not found; sdk_package target will not be created")
        return()
    endif()

    set(_sdk_bin "${ZK_SDK_STAGING_DIR}/bin")

    add_custom_target(
        sdk_package
        COMMAND ${CMAKE_COMMAND} -E rm -rf "${ZK_SDK_STAGING_DIR}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${_sdk_bin}"
        COMMAND
            ${CMAKE_COMMAND}
            --install "${CMAKE_BINARY_DIR}"
            --prefix "${ZK_SDK_STAGING_DIR}"
            --config Release
        COMMAND
            ${CMAKE_COMMAND}
            -DWINDEPLOYQT_EXECUTABLE=${_windeployqt}
            -DZK_DEPLOY_BIN_DIR=${_sdk_bin}
            -DZK_DEPLOY_CONFIG=Release
            -DZK_DEPLOY_TARGET=ZKFrame
            -P "${CMAKE_SOURCE_DIR}/cmake/zkRunWindeployqt.cmake"
        DEPENDS ZKFrame
        COMMENT "Stage SDK to ${ZK_SDK_STAGING_DIR} and deploy Qt DLLs into bin/"
        VERBATIM
    )
    set_property(TARGET sdk_package PROPERTY FOLDER "ZK/Deploy")
endfunction()
