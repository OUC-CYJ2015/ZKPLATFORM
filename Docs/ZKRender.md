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

## 回归验证

启用 `ZK_BUILD_TESTS=ON`。仅有 Vulkan 驱动时可设置 `ZK_TEST_VULKAN_DEVICE=ON`。在 Windows 实机沿用 F01-01 的配置，设置 `ZK_TEST_VULKAN_VIEW=ON` 即同时启用设备测试和窗口测试。工具链路径使用仓库根目录下的 `triplets/msvc-force.cmake`，如旧缓存仍指向 `.workbuddy`，请先按新路径重新配置。按实际目录运行以下命令。

```powershell
cmake --build out/build/develop-53 --config Release
ctest --test-dir out/build/develop-53 -C Release --output-on-failure
```

| 测试 | 验证范围 |
| --- | --- |
| ZKSceneLayersTests | 无窗口，检查图层显隐、替换和相互隔离 |
| ZKRenderDeviceTests | 无窗口，检查首份配置释放后的设备存活，16 份后续配置复用同一缓冲区与内存绑定，设备上限允许时还检查拒绝不同设备 |
| ZKRenderViewTests | 实际打开五个窗口，核对设备身份、图层独立性、首窗关闭后继续操作、补开窗口及全部关闭后重开 |

窗口测试使用空 Group，不能验证画面质量。请另用实际工程检查缩放、深度遮挡、背景切换及关闭重开。
