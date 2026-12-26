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

## 回归验证

开启 ZK_BUILD_TESTS 后，执行 `ctest --test-dir <构建目录> -C Debug -R ZKSceneLayersTests --output-on-failure`。此测试使用 VSG 场景图，不创建窗口。

有图形桌面及 Vulkan 驱动时，额外配置 `-DZK_TEST_VULKAN_VIEW=ON`，构建 ZKRenderViewTests 并用 CTest 运行同名测试。测试以空 Group 验证接口和生命周期，不评定图像质量。实机还需检查多视口缩放、深度遮挡、背景切换、关闭与重新打开。
