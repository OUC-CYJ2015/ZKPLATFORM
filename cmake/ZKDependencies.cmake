find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets)

# 几何约束求解器：SolveSpace 的 slvs 库由项目 overlay port 提供。
find_package(solvespace CONFIG REQUIRED)

# 三维引擎：VulkanSceneGraph（vsg）作为场景图核心，vsgQt 负责 Qt 窗口/输入集成。
# vsg 由 vcpkg 清单提供（见根目录 vcpkg.json），vsgQt 优先使用已安装包，
# 否则按固定版本拉取源码并与当前 Qt 一起构建，避免 vcpkg 再引入一套 Qt。
find_package(Vulkan REQUIRED)
find_package(vsg CONFIG REQUIRED)

if(NOT TARGET vsgQt::vsgQt)
    find_package(vsgQt CONFIG QUIET)
endif()

if(NOT TARGET vsgQt::vsgQt)
    include(FetchContent)

    set(QT_PACKAGE_NAME Qt6 CACHE STRING "Qt major version used by vsgQt" FORCE)

    if(CMAKE_VERSION VERSION_GREATER_EQUAL "3.28")
        FetchContent_Declare(
            vsgqt
            GIT_REPOSITORY https://github.com/vsg-dev/vsgQt.git
            GIT_TAG v0.4.0
            EXCLUDE_FROM_ALL
        )
        FetchContent_MakeAvailable(vsgqt)
    else()
        FetchContent_Declare(
            vsgqt
            GIT_REPOSITORY https://github.com/vsg-dev/vsgQt.git
            GIT_TAG v0.4.0
        )
        FetchContent_GetProperties(vsgqt)
        if(NOT vsgqt_POPULATED)
            FetchContent_Populate(vsgqt)
            add_subdirectory("${vsgqt_SOURCE_DIR}" "${vsgqt_BINARY_DIR}" EXCLUDE_FROM_ALL)
        endif()
    endif()
endif()
