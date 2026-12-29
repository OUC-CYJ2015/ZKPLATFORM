add_library(ZKContractFixture MODULE Fixture.cpp)
set_target_properties(ZKContractFixture PROPERTIES AUTOMOC ON)
target_link_libraries(ZKContractFixture PRIVATE Qt6::Core)
target_include_directories(ZKContractFixture PRIVATE "$<TARGET_PROPERTY:ZKPlugin,INTERFACE_INCLUDE_DIRECTORIES>")

add_executable(ZKPluginContractTests ContractTests.cpp)
target_link_libraries(ZKPluginContractTests PRIVATE ZKPlugin)
add_dependencies(ZKPluginContractTests ZKContractFixture)
add_test(NAME ZKPluginContractTests COMMAND ZKPluginContractTests "$<TARGET_FILE:ZKContractFixture>")
set_tests_properties(ZKPluginContractTests PROPERTIES TIMEOUT 30)

add_executable(ZKPluginDiscoveryTests DiscoveryTests.cpp)
target_link_libraries(ZKPluginDiscoveryTests PRIVATE ZKPlugin)
add_dependencies(ZKPluginDiscoveryTests ZKContractFixture)
add_test(NAME ZKPluginDiscoveryTests COMMAND ZKPluginDiscoveryTests "$<TARGET_FILE:ZKContractFixture>")
set_tests_properties(ZKPluginDiscoveryTests PROPERTIES TIMEOUT 30)

# A real dependency chain, with each DLL carrying its own embedded metadata.
function(zk_manager_fixture name dependency)
    set(deps "")
    if(dependency)
        set(deps "{\"pluginId\":\"org.test.${dependency}\",\"minVersion\":\"1.2.0\"}")
    endif()
    set(dir "${CMAKE_CURRENT_BINARY_DIR}/fixture-${name}")
    configure_file(ManagerFixture.json.in "${dir}/metadata.json" @ONLY)
    configure_file(ManagerFixture.cpp.in "${dir}/ManagerFixture.cpp" @ONLY)
    add_library(ZKFixture_${name} MODULE "${dir}/ManagerFixture.cpp")
    set_target_properties(ZKFixture_${name} PROPERTIES AUTOMOC ON)
    target_link_libraries(ZKFixture_${name} PRIVATE Qt6::Core)
    target_include_directories(ZKFixture_${name} PRIVATE "$<TARGET_PROPERTY:ZKPlugin,INTERFACE_INCLUDE_DIRECTORIES>")
endfunction()

zk_manager_fixture(a b)
zk_manager_fixture(b c)
zk_manager_fixture(c "")
add_executable(ZKPluginManagerTests ManagerTests.cpp)
target_link_libraries(ZKPluginManagerTests PRIVATE ZKPlugin)
add_dependencies(ZKPluginManagerTests ZKFixture_a ZKFixture_b ZKFixture_c ZKContractFixture)
add_test(NAME ZKPluginManagerTests COMMAND ZKPluginManagerTests
    "$<TARGET_FILE:ZKFixture_a>" "$<TARGET_FILE:ZKFixture_b>" "$<TARGET_FILE:ZKFixture_c>"
    "$<TARGET_FILE:ZKContractFixture>")
set_tests_properties(ZKPluginManagerTests PROPERTIES TIMEOUT 120)

add_test(NAME ZKPluginRecoveryTests COMMAND ZKPluginManagerTests
    "$<TARGET_FILE:ZKFixture_a>" "$<TARGET_FILE:ZKFixture_b>" "$<TARGET_FILE:ZKFixture_c>"
    "$<TARGET_FILE:ZKContractFixture>")
set_tests_properties(ZKPluginRecoveryTests PROPERTIES TIMEOUT 120 ENVIRONMENT "ZK_PLUGIN_STRESS=1")

add_executable(ZKPluginServiceTests ServiceTests.cpp)
target_link_libraries(ZKPluginServiceTests PRIVATE ZKPlugin)
add_dependencies(ZKPluginServiceTests ZKContractFixture)
add_test(NAME ZKPluginServiceTests COMMAND ZKPluginServiceTests "$<TARGET_FILE:ZKContractFixture>")
set_tests_properties(ZKPluginServiceTests PROPERTIES TIMEOUT 30)

# Reuse the configured toolchain when building a consumer outside the source tree.
file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/PluginAcceptance-$<CONFIG>.cmake" CONTENT
"set(generator [==[${CMAKE_GENERATOR}]==])
set(platform [==[${CMAKE_GENERATOR_PLATFORM}]==])
set(toolset [==[${CMAKE_GENERATOR_TOOLSET}]==])
set(compiler [==[${CMAKE_CXX_COMPILER}]==])
set(CMAKE_TOOLCHAIN_FILE [==[${CMAKE_TOOLCHAIN_FILE}]==])
set(CMAKE_MAKE_PROGRAM [==[${CMAKE_MAKE_PROGRAM}]==])
set(CMAKE_RC_COMPILER [==[${CMAKE_RC_COMPILER}]==])
set(CMAKE_MT [==[${CMAKE_MT}]==])
set(qtVersion [==[${Qt6_VERSION}]==])
set(services [==[$<TARGET_FILE:ZKPluginServiceTests>]==])
set(qt [==[${Qt6_DIR}]==])
set(qtBin [==[$<TARGET_FILE_DIR:Qt6::Core>]==])
set(zkBin [==[$<TARGET_FILE_DIR:ZKPlugin>]==])
set(headers [==[${CMAKE_INSTALL_INCLUDEDIR}/ZKPlugin]==])
set(contract [==[$<TARGET_FILE:ZKPluginContractTests>]==])
")
