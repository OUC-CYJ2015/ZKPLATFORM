# Windows 验证记录

| 版本 | Windows 构建与测试 | 视觉验收 |
|---|---|---|
| f41b7d25 · UI-01、02、08 | 未执行 | 未执行 |
| UI-03 至 UI-07 · 主题、图标、表单、消息与输入 | 未执行 | 未执行 |

现有 Linux 离屏测试不计入 Windows 结果。后续在本表后追加提交号、Windows 版本、MSVC 工具集、Qt 版本、Fluent-Qt 提交、构建组合、CTest 日志和截图。建议 Windows 10/11 x64、VS 2022、Qt 6.5.3、Release，Fluent-Qt 4c3bd134f864，关闭 FLUENT_QT_INTERFACE_ZOOM_LIVE，保留高 DPI 适配。

## 复测步骤

在仓库根目录打开 VS 开发人员 PowerShell，将 Qt 与 Fluent SDK 前缀改为本机目录。四种组合分别生成日志。Qt 与 Fluent 必须使用匹配的架构及运行库。

```powershell
$qt = 'C:\Qt\6.5.3\msvc2019_64'
$fluent = 'C:\SDK\FluentQt'
$env:Path = "$qt\bin;$fluent\bin;$env:Path"
foreach ($ui in 'OFF','ON') {
    foreach ($shared in 'OFF','ON') {
        $b = "build/win-ui-$ui-$shared"
        cmake -S . -B $b -G 'Visual Studio 17 2022' -A x64 -DZK_UI_ONLY=ON "-DZK_ENABLE_FLUENT_UI=$ui" "-DZK_BUILD_SHARED_LIBS=$shared" "-DCMAKE_PREFIX_PATH=$qt;$fluent"
        if ($LASTEXITCODE) { throw "Configure $b" }
        cmake --build $b --config Release
        if ($LASTEXITCODE) { throw "Build $b" }
        ctest --test-dir $b -C Release --output-on-failure --output-log "$b/ctest.log"
        if ($LASTEXITCODE) { throw "Tests $b" }
        cmake --install $b --config Release --prefix "$PWD/$b/sdk"
        if ($LASTEXITCODE) { throw "Install $b" }
    }
}
```

- [ ] 启动各目录 Examples/ZKControlGallery/Release/ZKControlGallery.exe，检查 DLL、字体和插件加载。
- [ ] 浅深主题、100/125/150/200% 缩放、双屏移动，检查图标对比度、焦点框和中文裁切。
- [ ] 表单空白拒绝提交，取消保留原名，确认仅更新一次。消息框分别测试保存、放弃、取消、Esc、标题栏关闭与默认回车。
- [ ] 在外部工程使用已安装的 ZK::ZKUIControls，验证静态与动态链接。
- [ ] 后续主窗接入后验证主题锁定、Ribbon、Vulkan 遮罩层级及视口焦点恢复。
