# ZKRender 视口与场景管理

每个三维视口独立维护相机、轨迹球、渲染图和场景根节点。关闭一个视口不会清空其他视口。业务数据仍由文档持有，渲染层不负责保存工程。

| 对象 | 职责 |
| --- | --- |
| IRenderViewService | 按 ID 管理视口及既有显示设置。Qt 已销毁的视口返回空指针。 |
| RenderViewWidget | 承载 vsgQt 原生窗口，提供图层操作和相机复位入口。 |
| RenderPipeline | 创建相机和渲染图，编译待挂接的子树，按需请求绘制。 |
| SceneLayers | 以固定的 VSG Switch 管理各层。显隐只改变遍历掩码，替换内容保留显隐状态。 |

## 挂接业务模型

调用方链接 ZKRender 和 vsg::vsg。下面的函数在 GUI 线程、帧遍历之外调用。传入由 vsg::ref_ptr 持有的独立子树，禁止形成循环引用。

```cpp
#include "IRenderViewService.h"
#include "RenderViewWidget.h"
#include <vsg/nodes/Group.h>

bool updateBuildings(IRenderViewService& views, const QString& id,
                     const vsg::ref_ptr<vsg::Group>& buildings)
{
    auto* view = qobject_cast<RenderViewWidget*>(views.widget(id));
    return view && view->setLayerContent(ZKRender::SceneLayer::Buildings, buildings.get());
}
```

每层容纳一棵子树。多个建筑先组合为一个 Group。传入 nullptr 清空该层。重复传入同一指针不会触发重新编译。新增或移除子节点时请构造新子树后替换。替换已挂接的内容会等待设备空闲，宜批量提交，不适合逐帧调用。

- Terrain、Buildings、Equipment 分别承载地形、建筑和设备。
- Analysis、Helpers 承载分析结果及辅助几何，仍参与同一场景的深度测试。
- Atmosphere、Clouds 预留给环境节点。接入前相关开关返回 false。质量档位尚无对应管线，也返回 false。
- resetCamera() 恢复初始视角，不会按场景包围盒自动缩放。

## F01-02 多视口设备共享

通过同一个 `IRenderViewService` 创建的三维视口共享一个 Vulkan 逻辑设备。首个视口初始化成功后，服务内的 `RenderDeviceContext` 持有设备引用。后续视口在创建原生窗口之前通过 `WindowTraits::device` 传入该设备。每个视口保留独立的窗口表面、交换链、深度附件、Viewer、相机和场景图。

- 在 Qt 主线程创建和销毁视口。关闭首窗不影响其他视口。关闭全部视口后，服务仍保留设备，以便重开。销毁服务时释放其持有的设备引用。
- 新窗口要求已有设备支持该表面的图形与呈现队列。初始化失败时服务返回空 ID，主窗口提示错误，不再登记空白视口。直接构造 RenderViewWidget 仍使用独立设备。
- 可用 `a->sharesDeviceWith(*b)` 核对实际设备身份。共享同一 VSG Buffer 对象可复用设备端分配。两个单独创建的模型不会自动去重，动态写入仍需同步。
- 保留 F01-01 的 `VSG_MAX_DEVICES=4`。这是逻辑设备数量配置。窗口仍需各自的显存与系统资源。替换旧图层时的设备等待可能影响同一服务的其他窗口。
- 实际帧率、显存占用及多个窗口呈现效果需要实机测量。

## F01-03 集中刷新与阻塞诊断

Windows 基线 1351aa2 在五窗集中刷新和关闭首窗后四窗集中刷新时挂起。分步诊断可以出帧，但尚未取得原始挂起调用栈。以下修改保留集中请求和设备共享，实际效果需在原环境复测。

- GUI 线程共用一个 FrameScheduler。每个视口最多有一个待处理请求，每次定时回调只推进一个视口。活动窗口可优先一次，之后保留普通队列的处理机会。渲染中新增的请求在返回 Qt 后处理，已销毁对象的请求作废。
- ScheduledViewer 跳过未曝光、隐藏、最小化和零尺寸窗口。检查前一帧围栏状态，单次取图等待上限 1 ms。未就绪时让出事件循环，保留输入事件。连续 60 次自动重试后停止自动排队并输出警告。
- 该实现针对 VSG 1.1.11 的单窗口、单线程 Viewer。提交失败或无命令缓冲时停止该视口的渲染，避免呈现等待未触发的信号量。升级 VSG 或启用多线程时需要重新核对提交路径。
- 取图等待上限不覆盖驱动内部的提交、呈现或交换链重建。若窗口测试超时，请保留 CTest 输出中最后一条阶段日志和挂起时 GUI 线程调用栈。

### F01-03-01 阻塞诊断

Windows 复测基线 813064b 在五窗集中请求后只记录到首个视口的 frame 3 complete。该记录不足以判断驱动、窗口事件或调度器中的具体阻塞函数。保留该基线的 VSG Windows 导出补丁。

- 为每个 Viewer 分配进程内唯一的 `view` 编号。每批开始时打印 `view:before`，例如 `5:0` 表示视口 5 的起始成功呈现计数为 0。编号 0 表示调度器全局事件。
- 测试独立线程从发出批量请求前开始计时。3 秒内未完成时输出 `WATCHDOG`、批次和最近 24 条记录，测试进程以代码 2 退出。启动及批次之间的创建、关闭等操作用 10 秒看门狗。正常的 GUI 轮询也可能先发现超时，返回测试失败。CTest 总限制仍为 30 秒。看门狗只在测试中使用。
- `ZK_RENDER_TRACE=1` 时，阶段记录直接写入并刷新 stderr。CTest 同时设置 `QT_FORCE_STDERR_LOGGING=1`。诊断线程只读取已保存的记录，不访问窗口、VSG 对象或 Qt 事件循环。

| 最后记录 | 排查位置 |
| --- | --- |
| window.event.begin 后无对应 end | Qt 原生窗口事件，第一数值为 QEvent 类型。结合嵌套事件和调用栈检查 |
| request.activeCheck 或 queue.add | 活动状态查询、入队或定时器唤醒。队列记录的第一数值为待调度数量 |
| dispatch.begin / draw.check | 当前视口回调及曝光、可见性检查 |
| swapchain.create.begin / swapchain.resize.begin 后没有 end | 首次创建或尺寸重建路径，进一步检查 VSG 和驱动等待 |
| layer.waitIdle.begin | 替换旧图层时的设备等待 |
| complete / dispatch.end / dispatch.return | 已完成阶段。核对后续队列长度、定时器激活状态和下一次窗口事件 |

这些记录给出最后经过的位置。要定位原生函数仍需挂起时的调用栈。

### F01-03-02 延后窗口尺寸处理

Qt 尺寸事件只登记请求。调度器在视口已曝光、尺寸有效且前一帧围栏就绪后采样最终物理像素尺寸，合并重复事件并向 VSG 传递 ConfigureWindowEvent。已有交换链且像素尺寸一致时跳过重建。取图或呈现报告 OUT_OF_DATE 或 SUBOPTIMAL 时保留强制重建标记，即使尺寸未变也处理。

第一次创建交换链、重建和后续出帧分开调度。重建期间收到的尺寸请求留给下一次调度。VSG 内部仍可能同步等待设备，不能仅凭阶段日志断言所有驱动调用均可限时返回。

## 回归验证

启用 `ZK_BUILD_TESTS=ON`。仅有 Vulkan 驱动时可设置 `ZK_TEST_VULKAN_DEVICE=ON`。在 Windows 实机沿用 F01-01 的配置，设置 `ZK_TEST_VULKAN_VIEW=ON` 即同时启用设备测试和窗口测试。工具链路径使用仓库根目录下的 `triplets/msvc-force.cmake`，如旧缓存仍指向 `.workbuddy`，请先按新路径重新配置。按实际目录运行以下命令。

```powershell
# 首次应用修复需重新运行 CMake，以纳入 ScheduledViewer.cpp。沿用已配置的构建目录。
cmake -S . -B out/build/fix-d1503c2 -DZK_BUILD_TESTS=ON -DZK_TEST_VULKAN_VIEW=ON
cmake --build out/build/fix-d1503c2 --config Release
ctest --test-dir out/build/fix-d1503c2 -C Release --output-on-failure
```

| 测试 | 验证范围 |
| --- | --- |
| ZKSceneLayersTests | 无窗口，检查图层显隐、替换和相互隔离 |
| ZKFrameSchedulerTests | 无窗口，检查看门狗独立计时、100 次尺寸请求合并、无效尺寸、强制重建、优先级、失效对象与嵌套事件循环 |
| ZKRenderDeviceTests | 无窗口，检查首份配置释放后的设备存活，16 份后续配置复用同一缓冲区与内存绑定，设备上限允许时还检查拒绝不同设备 |
| ZKRenderViewTests | 实际打开五个窗口，核对设备身份、集中刷新、批量调整窗口尺寸、图层独立性、首窗关闭后继续操作、补开窗口及全部关闭后重开，再进行 20 轮双窗创建、刷新和销毁 |

窗口测试使用空 Group，不能验证画面质量。请另用实际工程检查缩放、深度遮挡、背景切换及关闭重开。


窗口测试保留 30 秒总超时，批量请求发出后核对每个目标视口的成功呈现计数，每批等待上限 3 秒。CTest 为该测试开启 `ZK_RENDER_TRACE=1`。日志按视口编号、帧序号和相对毫秒数区分各窗口，记录 fence、advance、acquire、events、update、submit、present、complete 等阶段。成功呈现计数表示呈现请求已被接受，不代表显示器已扫描输出。实际运行目录若为 `out/build/develop-triplets`，请将命令中的目录统一替换。


复测需保留完整 `Testing/Temporary/LastTest.log`。遇到超时请保留从首条批次记录到 WATCHDOG 快照结束的日志。单独启动程序时，在 PowerShell 设置 `$env:ZK_RENDER_TRACE="1"` 及 `$env:QT_FORCE_STDERR_LOGGING="1"`。

## 多视口焦点与验收

渲染容器保持 Qt::NoFocus。嵌入窗口仅在鼠标按下时显式请求激活，再交给 vsgQt 处理。禁止在批量显示、Resize 或每帧刷新时循环强制激活。操作系统输入焦点与应用的 MDI 命令目标分别管理。详见 [F01-03 实机验收](F01-03-07.md#实机验收归档)。

## 主窗口接入

嵌入窗口通过 RenderViewWidget::installInputEventFilter 接入宿主的输入策略。宿主负责确定当前 MDI 子窗及命令目标，渲染层保留鼠标按下激活及普通键鼠输入。详见 [F01-04 多视口交互与复测](F01-04.md)。

## 工程场景对象

通过 `IRenderViewService::scene()` 注册带稳定 ID 的对象，同一服务中的三维视口共享可见性和选择状态。原有 `setLayerContent` 继续独立管理每个视口的原生子树。详见 [F01-05 对象、拾取与验收](F01-05.md)。

## 性能验收与三维导航

参见 [性能阶段收尾](F01-07-12.md) 和 [相机、ViewCube 与多视口](F01-08.md)。
