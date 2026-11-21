if(NOT TARGET ZKApp)
    return()
endif()

add_executable(ZKAppRuntimeTests "${PROJECT_SOURCE_DIR}/Platform/ZKAppTests/main.cpp")
add_executable(ZK::ZKAppRuntimeTests ALIAS ZKAppRuntimeTests)

zk_configure_target(ZKAppRuntimeTests)

target_link_libraries(ZKAppRuntimeTests PRIVATE Qt6::Core ZKApp)
target_include_directories(ZKAppRuntimeTests PRIVATE "${PROJECT_SOURCE_DIR}/Platform/ZKApp")

add_test(NAME ZKAppRuntimeTests COMMAND ZKAppRuntimeTests)
