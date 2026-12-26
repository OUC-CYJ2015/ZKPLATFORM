# 紫坤基础设施设计建模平台 (ZKPlatform)

## 项目简介

紫坤基础设施设计建模平台是为紫坤系列产品提供基础平台和公共组件的核心基础设施项目。该平台采用 C++ 语言开发，支持跨平台运行（Windows 与 Linux，含统信 UOS、麒麟等国产发行版），为上层应用提供高性能、稳定可靠的基础能力支撑。
基于 Qt 6.5.3、VulkanSceneGraph（vsgQt）构建三维显示子系统，对标 Autodesk Civil3D 类产品，探索 CAD/BIM 软件平台框架与国产自主可控替代路径。

## 项目结构

```
ZKPlatform/
├── CMakeLists.txt              # 顶层构建配置（add_subdirectory 各模块）
├── README.md                   # 项目说明文档
├── LICENSE                     # 许可证文件
├── CHANGELOG.md                # 更新日志
├── .gitignore                  # Git 忽略规则
├── .clang-format               # 代码格式化配置
├── .clang-tidy                 # 静态分析配置
│
├── cmake/                      # CMake 模块与工具链
│   ├── ZKCompilerFlags.cmake    # 编译选项统一管理
│   ├── ZKDependencies.cmake    # 第三方依赖查找
│   └── ZKPackage.cmake         # SDK 打包配置
│
├── Platform（平台层）  
│   ├── ZKBase（基础设施）  
│   ├── ZKGeom（几何内核封装）  
│   ├── ZKApp（应用层）  
│   ├── ZKGui（界面层）    
│   ├── ZKRender（渲染抽象层）      
│   ├── ZKPlugin（插件系统）  
│   └── ZKI18n（国际化）
│
├── Public(公共组件层)  
│   ├── ZKDataIO（基础设施）  
│   ├── ZKRibbon（标签菜单）
│   └── ZKUIControls（UI控件）  
│
├── Products(产品层)
│   ├── AICivil
│   ├── AIRoad
│   └── AISite
│
├── SDK/
│    ├── Include/              # 公共头（仓库维护）
│    ├── Windows/x64/          # 构建产物（可选不入库）
│    │    ├── bin/
│    │    └── lib/
│    └── Linux/x64/            # 构建产物
│         ├── bin/
│         └── lib/
│
├── Tests/                      # 测试代码目录
│   ├── CMakeLists.txt
│   ├── unit/                   # 单元测试
│   ├── integration/            # 集成测试
│   ├── ui_tests/               # UI 自动化测试
│   └── benchmarks/             # 性能测试
│
├── Docs/                       # 文档目录
│   ├── api/                    # API 文档
│   ├── design/                 # 设计文档
│   ├── tutorials/              # 使用教程
│   └── sdk/                    # SDK 使用指南
│
├── Tools/                      # 工具脚本
│   ├── build/                  # 构建脚本
│   ├── ci/                     # CI/CD 脚本
│   └── sdk_packager/           # SDK 打包工具
│
└── Examples/                   # 示例代码
    ├── render_demo/            # 渲染引擎示例
    ├── modeling_demo/          # 几何建模示例
    ├── constraint_demo/        # 约束求解示例
    ├── dataio_demo/            # 数据交换示例
    ├── plugin_demo/            # 插件开发示例
    └── uicomponent_demo/       # UI 控件示例
```



## 技术栈



### 基础技术

- **开发语言**：C++++17++
- **构建系统**：CMake 3.16+（层级模块化结构）
- **包管理**：vcpkg / CMake FetchContent
- **版本控制**：Git



### 图形与计算

- **图形 API（ZKRender 基线）**：Vulkan 1.2+（运行时最低 Vulkan 1.1）
- **场景图 / 视口集成**：[VulkanSceneGraph](https://github.com/vsg-dev/VulkanSceneGraph) + [vsgQt](https://github.com/vsg-dev/vsgQt)
- **几何约束求解器**：[SolveSpace](https://github.com/solvespace/solvespace) `slvs`
- **数学库**：Eigen3



### UI 框架

- **GUI 框架**：Qt 6.5.3
  - Qt Core / Qt GUI / Qt Widgets
  - Qt Linguist（国际化支持）
- **样式系统**：QSS (Qt Style Sheets)



### 国际化（ZKI18n）

本期平台界面支持 **中文（zh-CN，源语言）** 与 **英文（en-US）**，由 `Platform/ZKI18n` 模块统一加载翻译。


| 项    | 说明                                                                           |
| ---- | ---------------------------------------------------------------------------- |
| 翻译目录 | `Platform/ZKI18n/translations/`（`zkplatform_zh_CN.ts`、`zkplatform_en_US.ts`） |
| 运行时  | 可执行文件同级的 `translations/zkplatform_en_US.qm`（构建时自动复制）                         |
| 用户设置 | `ZKSettingService` 键 `language`：`zh-CN` / `en-US`                            |
| 界面切换 | 主窗口 **视图 → 界面语言 → 中文 / English**                                             |
| 更新词条 | `cmake --build build --target zk_i18n_update`，再编辑 `.ts`，构建生成 `.qm`           |


开发约定：用户可见字符串使用 `tr()`；新增或修改后执行 `zk_i18n_update` 并补全 `zkplatform_en_US.ts` 中的 `<translation>`。

### 测试与工具

- **测试框架**：Google Test
- **UI 测试**：Qt Test / Squish（可选）
- **代码格式化**：clang-format
- **静态分析**：clang-tidy



## 跨模块依赖矩阵（允许/禁止）



### 依赖方向总原则

🔹依赖只允许“由上到下”，不允许“由下到上”反向依赖  

🔹业务模块（AIRoad/AISite）通过接口使用平台能力，不直接耦合平台内部实现  

🔹同层模块如需协作，优先通过 ZKApp 服务接口或事件契约，不直接 include 对方私有头文件

### 允许依赖（简表）

🔹ZKBase：仅依赖 C++ 标准库、QtCore

🔹ZKGeom：可依赖 ZKBase、OCCT（及几何相关基础库）

🔹ZKApp：可依赖 ZKBase、ZKGeom（接口依赖）

🔹ZKGui：可依赖 ZKBase、ZKApp 抽象接口、ZKRender 抽象接口、QtWidgets/QtGui

🔹ZKRender：可依赖 ZKBase、VulkanSceneGraph、vsgQt、Qt Gui/Widgets；禁止依赖 ZKGui 与业务模块

🔹ZKPlugin：可依赖 ZKApp/ZKGui/ZKRender 的公开抽象接口，不可依赖其私有实现

🔹ZKI18n：可依赖 ZKBase、Qt Core；为各 UI 模块提供翻译加载，不依赖 ZKGui/ZKRender 实现

🔹AIRoad/AISite：可依赖 ZKApp/ZKGeom/ZKRender 的公开服务接口

### 明确禁止依赖（红线）

🔹ZKBase 禁止依赖 ZKGeom、ZKApp、ZKGui、ZKRender、ZKPlugin、业务模块

🔹ZKGeom 禁止依赖 ZKGui、ZKRender、ZKPlugin、业务模块

🔹ZKApp 禁止依赖 ZKGui、ZKRender 的具体实现（仅允许抽象接口）

🔹ZKGui 禁止依赖 AIRoad、AISite 业务实现与宿主 ARX 私有接口

🔹ZKRender 禁止依赖 ZKGui 与业务模块实现，不承载业务规则

🔹ZKPlugin 禁止直接链接宿主 ARX 与渲染私有实现，不得跨模块访问内部对象

🔹业务模块之间禁止互相依赖内部实现（AIRoad 不得依赖 AISite 私有实现，反之亦然）

## 支持平台


| 平台                      | 编译器                | 支持档位  | 说明              |
| ----------------------- | ------------------ | ----- | --------------- |
| Windows 10/11 x64       | MSVC 2019+         | S1 基线 | 研发主平台           |
| Windows 10/11 x64       | MinGW-w64          | S2 兼容 | 需自行验证 Vulkan/Qt |
| Linux Ubuntu 20.04+ x64 | GCC 9+ / Clang 10+ | S1 基线 | 开发参考机           |
| 统信 UOS Desktop V20+ x64 | GCC 9+             | S1 基线 | 信创交付必测          |
| 麒麟 Kylin V10 SP1+ x64   | GCC 9+             | S2 兼容 | 发版前抽测           |
| UOS / 麒麟 aarch64        | GCC 9+             | S2 兼容 | 须单独驱动与工具链矩阵     |


> **不支持**：Windows 7/8/8.1、32 位系统、无 Vulkan 物理设备的运行环境。详细要求见下文 [环境配置要求](#环境配置要求)。



## 快速开始



### 环境要求

最低要求见 [环境配置要求](#环境配置要求)（**R0 运行**）。开发推荐 **R1**（含 Validation Layer、多视口抽测）。

- CMake 3.16+
- C++17
- Qt 6.5.3
- LunarG Vulkan SDK + 支持 Vulkan 1.1+ 的 GPU 驱动
- vcpkg（第三方依赖统一由根目录 `vcpkg.json` 清单管理）
- VulkanSceneGraph（由 vcpkg 安装）与 vsgQt（对当前 Qt 构建，优先使用已安装包，否则自动拉取 v0.4.0 源码）
- SolveSpace `slvs` 几何约束求解库（由项目 overlay port 安装，不含 SolveSpace GUI/CLI）
- Git（vsgQt 源码获取需要）



### 安装依赖

第三方依赖采用 vcpkg 清单模式，根目录 [vcpkg.json](vcpkg.json) 声明了 `vulkan`、`vsg`（含 windowing 特性）与 `solvespace`。SolveSpace 使用 [ThirdParties/vcpkg-ports](ThirdParties/vcpkg-ports) 中的项目 overlay port，仅构建 `slvs` 求解库，并通过 `solvespace::slvs` 目标链接到 ZKGeom：

```bash
# 设置 vcpkg 根目录（按本机路径调整）
export VCPKG_ROOT=/path/to/vcpkg          # Windows PowerShell: $env:VCPKG_ROOT = "D:/Code/vcpkg"

# 可选：提前安装清单依赖；CMake 配置时也会自动安装到构建目录
vcpkg install --triplet x64-windows
```

Qt 仍使用 Qt 官方安装包（基线 6.5.3），不纳入 vcpkg，以避免同一工程出现两套 Qt 运行库。vsgQt 与之配套构建。

### 使用 vcpkg 预设构建

```powershell
$env:VCPKG_ROOT = "D:/Code/vcpkg"
$env:QTDIR = "D:/Qt/6.5.3/msvc2019_64"
cmake --preset vcpkg-release
cmake --build out/build/vcpkg-release
```



### CMake 构建选项


| 选项                     | 默认值   | 说明                        |
| ---------------------- | ----- | ------------------------- |
| `ZK_BUILD_TESTS`       | `ON`  | 是否构建测试                    |
| `ZK_BUILD_EXAMPLES`    | `ON`  | 是否构建示例                    |
| `ZK_BUILD_DOCS`        | `OFF` | 是否构建 API 文档               |
| `ZK_BUILD_APPLICATION` | `ON`  | 是否构建平台应用层（纯引擎开发时可关闭）      |
| `ZK_USE_FETCHCONTENT`  | `OFF` | 使用 FetchContent 自动下载第三方依赖 |
| `ZK_BUILD_SHARED_LIBS` | `OFF` | 构建动态库（默认构建静态库）            |


使用示例：

```bash
cmake .. -DZK_BUILD_APPLICATION=OFF -DZK_BUILD_TESTS=ON
```



### 克隆仓库

```bash
git clone <repository-url>
cd ZKPlatform
```



### 构建项目



#### Windows (Visual Studio)

```bash
mkdir build && cd build
cmake .. -G "Visual Studio 16 2019" -A x64 -DCMAKE_TOOLCHAIN_FILE=[vcpkg根目录]/scripts/buildsystems/vcpkg.cmake
cmake --build . --config Release
```



#### Linux

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=[vcpkg根目录]/scripts/buildsystems/vcpkg.cmake
make -j$(nproc)
```



### 运行测试

```bash
cd build
ctest --output-on-failure
```



### 打包 SDK

```bash
cd build
cmake --build . --target sdk_package
```

打包后的 SDK 将按平台输出，包含头文件、库文件和资源文件，可发布到制品仓库。

### 渲染引擎示例

```cpp
#include <zk/engine/render/renderEngine.h>

// 初始化渲染引擎
zk::engine::render::RenderEngine engine;
engine.initialize(width, height);

// 创建场景并渲染
auto scene = engine.createScene();
// ... 添加模型、设置相机、配置光照
engine.render(scene);
```



### 几何建模示例

```cpp
#include <zk/engine/geometry/geometryEngine.h>

// 创建几何建模引擎
zk::engine::geometry::GeometryEngine geomEngine;

// 创建基础几何体
auto box = geomEngine.createBox(length, width, height);
auto cylinder = geomEngine.createCylinder(radius, height);

// 布尔运算
auto result = geomEngine.booleanUnion(box, cylinder);
```

```cpp
#include <zk/application/uicomponent/propertyEditor.h>
#include <zk/application/uicomponent/viewportWidget.h>

// 创建属性编辑器（可独立使用，无需引入 Platform）
zk::application::uicomponent::PropertyEditor* propEditor =
    new zk::application::uicomponent::PropertyEditor(parent);
propEditor->addProperty("长度", 100.0);
propEditor->addProperty("宽度", 50.0);
propEditor->addProperty("高度", 30.0);

// 创建视口控件（集成渲染引擎输出）
zk::application::uicomponent::ViewportWidget* viewport =
    new zk::application::uicomponent::ViewportWidget(parent);
viewport->setRenderEngine(&engine);
viewport->enableGrid(true);
viewport->setViewDirection(zk::application::uicomponent::ViewDirection::Isometric);
```



## 开发规范



### 代码风格

- 遵循 Qt/C++ 混合风格（与 Qt6 生态保持一致）
- 使用 clang-format 进行代码格式化（项目根目录提供 `.clang-format` 配置）
- 使用 clang-tidy 进行静态检查（项目根目录提供 `.clang-tidy` 配置）



### 命名规范

采用与 Qt6 一致的命名风格，降低团队认知负担：


| 元素     | 风格                | 示例                                                                        |
| ------ | ----------------- | ------------------------------------------------------------------------- |
| 类名/结构体 | PascalCase        | `RenderEngine`、`GeometryModel`                                            |
| 函数名    | camelCase         | `createScene()`、`addProperty()`                                           |
| 变量/参数  | camelCase         | `windowHandle`、`sceneGraph`                                               |
| 成员变量   | m_ 前缀 + camelCase | `m_renderEngine`、`m_sceneGraph`                                           |
| 常量     | k 前缀 + PascalCase | `kMaxViewportSize`、`kDefaultTheme`                                        |
| 宏定义    | 全大写 + 下划线         | `ZK_RENDER_API`、`ZK_EXPORT_PLUGIN`                                        |
| 命名空间   | zk::层::模块         | `zk::engine::render`、`zk::service::dataio`、`zk::application::uicomponent` |
| 文件名    | camelCase（源文件）    | `renderEngine.h`、`renderEngine.cpp`                                       |




### 提交规范

提交信息格式：`<type>(<scope>): <subject>`

- `feat`: 新功能
- `fix`: 修复
- `docs`: 文档
- `style`: 格式调整
- `refactor`: 重构
- `test`: 测试
- `chore`: 构建/工具



### 分支策略

每项任务使用独立分支，通过 Pull Request（PR）审查后合并。禁止直接向 `main` 推送开发提交。

| 分支 | 用途 | 命名示例 |
| --- | --- | --- |
| `main` | 保存稳定发布版本 | — |
| `develop` | 集成已审查的开发成果 | — |
| `feature/<name>` | 开发新功能 | `feature/viewcube` |
| `fix/<name>` | 修复日常开发和测试中发现的缺陷 | `fix/viewport-resize` |
| `refactor/<name>` | 重构现有代码 | `refactor/zk-render-architecture` |
| `docs/<name>` | 编写和维护文档 | `docs/branch-workflow` |
| `hotfix/<name>` | 紧急修复已发布版本 | `hotfix/project-save` |
| `release/<version>` | 准备并验证待发布版本 | `release/1.0.0` |

#### 开发与合并流程

1. 从最新的 `develop` 创建任务分支。若尚未建立 `develop`，则从 `main` 创建分支。
2. 完成修改，按上方提交规范提交并推送至任务分支。
3. 向 `develop`（尚未建立时为 `main`）发起 PR，说明修改内容、影响范围、验证结果及尚未验证的事项。
4. 由仓库负责人确认后合并。

发布时从 `develop` 创建 `release/<version>`，紧急修复时从 `main` 创建 `hotfix/<name>`。两类分支均通过 PR 合入 `main`，并将相关修改同步到已有的 `develop`。

## 环境配置要求

**文档版本**：0.1（与 ZKRender Vulkan 路线对齐）

### 配置分级


| 级别          | 用途                                  |
| ----------- | ----------------------------------- |
| **R0 最低运行** | 启动 `ZKFrame`、单 View3D 视口、默认场景可见     |
| **R1 开发推荐** | 日常研发、MDI 多视口、Validation 调试、高 DPI 抽测 |
| **R2 研究完整** | VSG 源码调试、性能基线、插件与国产化矩阵扩展            |


未标注时默认指 **R1**。

### 操作系统


| 项目          | 要求                                                                                   |
| ----------- | ------------------------------------------------------------------------------------ |
| **Windows** | Windows 10 21H2+ 或 Windows 11，**64 位**（S1）                                           |
| **Linux**   | Ubuntu 20.04+ x64（S1，开发参考）                                                           |
| **国产 OS**   | 统信 UOS Desktop V20+ x64（S1，信创交付必测）；麒麟 Kylin V10 SP1+ x64（S2）；aarch64（S2，须专项工具链与驱动矩阵） |
| **不支持**     | Windows 7/8/8.1；32 位；无显示输出的无头环境（不用于交互视口验收）；未列入适配矩阵且无 Vulkan 的机型                      |




### 硬件与图形


| 项目         | R0 最低                                                     | R1 推荐                    |
| ---------- | --------------------------------------------------------- | ------------------------ |
| **Vulkan** | 至少 1 个可用 `VkPhysicalDevice`，API **≥ 1.1**（基线目标 **≥ 1.2**） | 独显或 Iris Xe 级核显 + 厂商最新驱动 |
| **系统内存**   | 8 GB                                                      | 16 GB+                   |
| **磁盘**     | 20 GB 可用（源码+构建+SDK）                                       | 40 GB+                   |


验证命令（配置完成后必须通过）：

```bash
# Windows (PowerShell)
echo $env:VULKAN_SDK
vulkaninfo --summary

# Linux / UOS
echo $VULKAN_SDK
vulkaninfo --summary
```

须在输出中看到 GPU，且 `apiVersion` 不低于 1.1。远程桌面、虚拟机未透传 GPU 时**不得**作为 S1 验收环境。

### 工具链与架构


| 组件                | 版本                                           |
| ----------------- | -------------------------------------------- |
| **CMake**         | ≥ 3.16                                       |
| **C++**           | **C++17**（必须）                                |
| **Windows 编译器**   | MSVC 2019（v142）或 MSVC 2022（v143），**仅 x64**   |
| **Linux / 国产 OS** | GCC ≥ 9 或 Clang ≥ 10，**仅 x64**（aarch64 见 S2） |
| **Git**           | 2.x                                          |




### 第三方依赖基线（须锁定小版本）


| 依赖                    | 版本                         | 说明                                                               |
| --------------------- | -------------------------- | ---------------------------------------------------------------- |
| **Qt**                | **6.5.3**                  | Core、Gui、Widgets；Windows 使用 `msvc2019_64` / `msvc2022_64`，与编译器一致 |
| **VulkanSceneGraph**  | 由 vcpkg 清单锁定（当前 `vsg 1.1.11`） | 场景图与 Vulkan 渲染核心，禁止未记录的 `master` 漂移                       |
| **vsgQt**             | `v0.4.0`（固定 tag）            | Qt 6 窗口集成；与工程所用 Qt 一起构建                                          |
| **SolveSpace**        | `v3.3`（项目 overlay port）     | ZKGeom 几何约束求解器，仅使用 `slvs`；许可证为 GPL-3.0-or-later              |
| **LunarG Vulkan SDK** | 1.3.x                      | 开发机；提供 Loader、Validation、glslang                                 |
| **Eigen3 / GTest**    | 见 vcpkg 或 FetchContent     | 测试与数学库                                                           |


ZKRender **不再**以 OpenSceneGraph 作为基线依赖。

### 环境变量（R1 推荐）


| 变量                   | Windows                          | Linux / UOS                             |
| -------------------- | -------------------------------- | --------------------------------------- |
| `VULKAN_SDK`         | 指向 LunarG SDK 根目录                | 开发机可选；运行依赖系统 Loader + ICD               |
| `PATH`               | 含 `%VULKAN_SDK%\Bin`             | —                                       |
| `CMAKE_PREFIX_PATH`  | Qt 与 VSG 安装前缀                    | 同左，如 `/opt/qt/6.5.3/gcc_64:/opt/zk/vsg` |
| `VK_INSTANCE_LAYERS` | 调试：`VK_LAYER_KHRONOS_validation` | 同左                                      |


勿将个人本机绝对路径提交至仓库；本地覆盖使用 `CMakeUserPresets.json`（已加入 `.gitignore`）。

### Windows 配置示例（R1）

```powershell
cmake -B build -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_PREFIX_PATH="D:\Qt\6.5.3\msvc2019_64;C:\dev\vsg" `
  -DZK_BUILD_APPLICATION=ON
cmake --build build --config Release
```



### Linux / 统信 UOS 说明

- UOS 基于 Debian 系，多数 Ubuntu 构建经验可复用，但 **Qt / Vulkan / 显卡驱动必须以 UOS 实机验收为准**。
- Qt 6.5.3 来源：统信适配包或自编译，须与 Windows **小版本一致**。
- 禁止将 Windows 版 Qt 二进制直接拷贝到 Linux 运行。



### 运行时部署（R0）


| 项            | 要求                                                   |
| ------------ | ---------------------------------------------------- |
| **MSVC 运行库** | Windows x64 对应版本 VC++ Redistributable                |
| **Qt 插件**    | `platforms/qwindows.dll` 等（`windeployqt` 或打包脚本）      |
| **Vulkan**   | 目标机安装厂商 GPU 驱动或 Vulkan Runtime；**不要求**安装完整 SDK       |
| **ZKGui**    | 仅通过 `IRenderViewService` 等 Public API 使用渲染，不直接链接 VSG |




### 环境验收清单


| #   | 检查项                 | 通过标准                                  |
| --- | ------------------- | ------------------------------------- |
| 1   | Vulkan SDK / Loader | `VULKAN_SDK` 或系统 `vulkaninfo` 可用      |
| 2   | GPU                 | `vulkaninfo --summary` 有设备，API ≥ 1.1  |
| 3   | glslang             | `glslangValidator --version` 有输出（开发机） |
| 4   | Qt                  | CMake 找到 Qt **6.5.3**                 |
| 5   | 构建                  | `cmake --build` Release 无错误           |
| 6   | 运行                  | `ZKFrame` 启动，新建 **View3D** 视口有画面      |
| 7   | 多视口（R1）             | MDI 打开/关闭三维视口无崩溃                      |
| 8   | 国产 OS（S1）           | 在 UOS x86_64 镜像上重复 2、6、7              |


国产化机型与驱动组合在 `Docs/design/` 维护适配矩阵（随项目补充）。

### 摘要

```
ZKPlatform 基线（研究版）
─────────────────────────
Windows   : 10/11 x64（S1，研发主平台）
Linux     : Ubuntu 20.04+ x64（S1）
国产 OS   : 统信 UOS V20+ x64（S1）；麒麟 / aarch64（S2）
GPU       : Vulkan 1.1+（目标 1.2+）+ 最新驱动
工具链    : MSVC 2019/2022 或 GCC 9+，CMake ≥ 3.16，C++17
Qt        : 6.5.3（各平台 ABI 套件不可混用）
渲染      : VulkanSceneGraph + vsgQt
不支持    : Win7/8、32 位、无 Vulkan 设备
验证      : vulkaninfo + ZKFrame View3D（Win 与 UOS 各至少 1 台 S1）
```



## 版本发布

- 版本号遵循 [语义化版本](https://semver.org/lang/zh-CN/) 规范
- 版本格式：主版本号.次版本号.修订号（如 1.0.0）
- SDK 随版本一同发布到制品仓库

**紫坤基础设施设计建模平台** - 为紫坤系列产品提供坚实的技术底座