vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO solvespace/solvespace
    REF "v${VERSION}"
    SHA512 E1FF1373622B14E1FD87111E3B01CF839F090F811D2DBA3D12F905D9AA2CE09E77C3781349D5FB43FF7D8C3D1B05C37CE8F96B5F14D5A5839A1E1FC499309D8B
    HEAD_REF master
)

# Only build the public slvs solver library. The upstream project also pulls in
# its GUI, OpenGL and other application dependencies, which ZKGeom does not use.
file(COPY "${CMAKE_CURRENT_LIST_DIR}/CMakeLists.txt" DESTINATION "${SOURCE_PATH}")
file(COPY "${CMAKE_CURRENT_LIST_DIR}/solvespaceConfig.cmake.in" DESTINATION "${SOURCE_PATH}/cmake")

vcpkg_cmake_configure(SOURCE_PATH "${SOURCE_PATH}")
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(CONFIG_PATH share/solvespace)
vcpkg_copy_pdbs()

file(REMOVE_RECURSE
    "${CURRENT_PACKAGES_DIR}/debug/include"
    "${CURRENT_PACKAGES_DIR}/debug/share"
)
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/COPYING.txt")
