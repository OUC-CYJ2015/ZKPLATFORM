# Invoked by zk_deploy_<Config> / sdk_package. Requires:
#   WINDEPLOYQT_EXECUTABLE, ZK_DEPLOY_BIN_DIR, ZK_DEPLOY_CONFIG, ZK_DEPLOY_TARGET (executable name)

if(NOT WINDEPLOYQT_EXECUTABLE)
    message(FATAL_ERROR "WINDEPLOYQT_EXECUTABLE is not set")
endif()
if(NOT ZK_DEPLOY_BIN_DIR)
    message(FATAL_ERROR "ZK_DEPLOY_BIN_DIR is not set")
endif()
if(NOT ZK_DEPLOY_CONFIG)
    message(FATAL_ERROR "ZK_DEPLOY_CONFIG is not set (Debug, Release, ...)")
endif()
if(NOT ZK_DEPLOY_TARGET)
    set(ZK_DEPLOY_TARGET "ZKFrame")
endif()

set(_exe "${ZK_DEPLOY_BIN_DIR}/${ZK_DEPLOY_TARGET}.exe")
if(NOT EXISTS "${_exe}")
    message(FATAL_ERROR "Executable not found: ${_exe}")
endif()

set(_deploy_args "")
if(ZK_DEPLOY_CONFIG STREQUAL "Debug")
    list(APPEND _deploy_args --debug)
else()
    list(APPEND _deploy_args --release)
endif()

message(STATUS "windeployqt ${_deploy_args} ${_exe}")
execute_process(
    COMMAND "${WINDEPLOYQT_EXECUTABLE}" ${_deploy_args} "${_exe}"
    WORKING_DIRECTORY "${ZK_DEPLOY_BIN_DIR}"
    COMMAND_ECHO STDOUT
    RESULT_VARIABLE _result
)
if(NOT _result EQUAL 0)
    message(FATAL_ERROR "windeployqt failed with code ${_result}")
endif()
