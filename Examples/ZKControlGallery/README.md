# ZKControlGallery

从仓库根目录执行。需要 C++17、CMake 3.16+、Qt 6.5.3 Widgets。仅构建控件时跳过 SolveSpace、Vulkan、vsg 和 vsgQt。完整平台构建沿用原入口，ZK_BUILD_EXAMPLES=OFF 可关闭展示程序。

## 原生 Qt 基线

```sh
cmake -S . -B build/ui -DZK_UI_ONLY=ON -DCMAKE_PREFIX_PATH=/path/to/Qt/6.5.3/gcc_64
cmake --build build/ui --config Release
(cd build/ui && ctest -C Release --output-on-failure)
cmake --install build/ui --config Release --prefix "$PWD/stage/ui"
```

运行 build/ui/Examples/ZKControlGallery/ZKControlGallery，多配置生成器在 Release 子目录中查找。切换主按钮的启用状态，确认禁用时计数不变，重置后回到 0。输入页使用控件工厂，检查四角选项与 5–100% 滑块。

## Fluent-Qt

建议版本 [4c3bd134f864](https://github.com/calvinhxx/Fluent-Qt/tree/4c3bd134f8642a6f29098878e677351264129dc7)。使用与平台相同的 Qt、编译器和运行库。平台构建不下载依赖。已安装 SDK 时可跳过前三步。以下假定 Qt 已加入 CMAKE_PREFIX_PATH 环境变量，Fluent-Qt 对应版本源码位于 ../Fluent-Qt。

```sh
cmake -S ../Fluent-Qt -B build/fluent -DCMAKE_BUILD_TYPE=Release -DFLUENT_QT_BUILD_EXAMPLES=OFF -DFLUENT_QT_INTERFACE_ZOOM_LIVE=OFF -DCMAKE_POSITION_INDEPENDENT_CODE=ON
cmake --build build/fluent --config Release
cmake --install build/fluent --config Release --prefix "$PWD/stage/fluent"
cmake -S . -B build/ui-fluent -DZK_UI_ONLY=ON -DZK_ENABLE_FLUENT_UI=ON -DCMAKE_PREFIX_PATH="$PWD/stage/fluent" -DCMAKE_BUILD_TYPE=Release
cmake --build build/ui-fluent --config Release
(cd build/ui-fluent && ctest -C Release --output-on-failure)
cmake --install build/ui-fluent --config Release --prefix "$PWD/stage/ui-fluent"
```

首版关闭上游依赖 Qt 私有头的实时界面缩放，保留 Qt 高 DPI 适配。打开 Fluent 开关后缺包应在配置阶段报错。需要动态控件库时在新构建目录加入 -DZK_BUILD_SHARED_LIBS=ON。Windows 下将 Qt 和所需 DLL 的 bin 目录加入 PATH。发布时附上 Fluent-Qt LICENSE、THIRD_PARTY_NOTICES 及所用字体和图标授权文件。

## 独立 SDK 使用

将上面安装的控件 SDK 前缀加入消费者 CMAKE_PREFIX_PATH。静态 Fluent 模式还需提供 FluentQt 的安装前缀。完整平台的 ZKPlatformTargets 仍按原方式导入，使用静态 Fluent 模式前先 find_package(FluentQt CONFIG REQUIRED)。

```cmake
find_package(ZKUIControls CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE ZK::ZKUIControls)
```

在 QApplication 之前调用 ZKControlFactory::prepareApplication()，创建后在 GUI 线程检查 initialize()。button() 创建的按钮由传入的父控件管理。按钮、文本框、复选框、下拉框、滑块由工厂创建。弹窗与图标页可演示表单校验和三选一确认，操作不写工程数据。未修改主窗主题或业务窗口。

## 第二阶段

公共接口见 ZKWidgets.h。主窗口在宿主主题切换成功后调用 ZKThemeManager::apply(window, dark)，Fluent 主题为进程级，Qt 调色板作用于传入窗口。通过 ZKIconManager::bind 绑定动作，默认用 objectName 匹配打开、保存与撤销，也可指定语义键。ZKDialog 使用原生窗口框架、可滚动表单和固定按钮区。ZKMessageBox::ask 默认取消，结果枚举由业务方显式映射。

[Windows 验证记录与复测命令](Windows-validation.md)
