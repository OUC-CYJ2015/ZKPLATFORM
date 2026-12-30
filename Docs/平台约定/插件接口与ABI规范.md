# 插件接口与 ABI 规范

本约定定义进程内 Qt 插件的目标契约。接口名用于 SDK 设计，实际签名以发布的公共头文件为准。宿主与插件共享同一套头文件及构建兼容清单。

## 发现与装载

每个插件安装在受信根目录下独立的插件 ID 子目录中。管理器使用 QPluginLoader::metaData() 读取 IID 和 MetaData，先校验再调用 instance()。入口实现 QObject 和 IZKPlugin，通过 Q_DECLARE_INTERFACE、Q_INTERFACES 和 Q_PLUGIN_METADATA 关联同一 IID。实例由加载器管理，宿主不得直接删除入口对象。

建议首版 IID 为 `com.zkun.platform.IZKPlugin/1.0`。以下示例是嵌入 MetaData 的 JSON，构建标识须在打包时按实际环境生成。

```json
{
  "pluginId": "com.zkun.sample",
  "displayName": "示范插件",
  "provider": "ZKPlatform",
  "version": "1.0.0",
  "abiVersion": 1,
  "apiMajor": 1,
  "minApiMinor": 0,
  "buildId": "windows-x64-msvc143-md-qt6.5.3-release",
  "dependencies": [],
  "autoLoad": false
}
```

前五个字段映射到现有 PluginDescriptor。扩展字段由加载器维护。pluginId 是稳定且唯一的反向域名标识，显示名允许本地化。autoLoad 仅表示自动启用意愿，受本机策略约束。

- IID、abiVersion、apiMajor 必须匹配，宿主 API 次版本不得低于 minApiMinor。首版要求 buildId 一致，涵盖系统、架构、工具链、运行库、Qt 版本及构建模式。Qt 自身的加载检查同样必须通过。
- dependencies 中每项含 pluginId 和 minVersion。首版仅接收三段非负整数版本，按数值逐段比较，同主版本且达到最低版本才可用。依赖先启用，使用方先停用。重复 ID、缺失依赖或环路须拒绝受影响项并记录路径。
- version 为插件发行版本。schemaVersion 为专业数据格式版本，随工程保存。修改虚表布局、签名、所有权或跨边界数据布局须提升 ABI 并重编相关插件。新增可选能力使用独立版本化接口，禁止向已发布虚表追加方法。

## 调用与所有权

| 接口动作 | 契约 |
|---|---|
| initialize(context) | 对应 load。上下文由宿主借出，直到 shutdown 结束。初始化仅检查服务并建立实例级状态 |
| activate() | 每次启用取得新作用域和代次。注册成功后统一开放入口，失败回滚 |
| deactivate() | 对应 pause。拒绝新工作，取消或等待已有任务，解除事件连接并撤销本次注册 |
| canUnload() | 只读检查依赖、任务及资源引用。返回允许仅表示可继续逻辑关闭 |
| shutdown() | 在非 Active 且无未结引用时调用一次。释放实例级状态，之后禁止访问旧上下文 |

IZKPluginContext 按接口标识和版本提供命令、工程、选择、界面、几何、渲染、任务与日志服务。必需服务缺失时初始化失败，可选服务缺失时禁用相应入口。插件不得删除借用服务或在失效后继续调用。

管理器在主线程串行调用生命周期函数。工作线程只使用只读快照和明确支持并发的服务。完成通知由宿主投递并校验代次。停止等待不得阻塞任务完成所需的主线程事件处理。

每次注册返回由宿主管理的撤销句柄，绑定插件 ID 和启用代次。命令以插件 ID 为前缀，重名拒绝覆盖。作用域逆序释放句柄，重复释放无副作用。跨库对象由创建方销毁，禁止把异常、私有实现指针或未约定的 STL 容器作为跨库接口。

## 错误与恢复

沿用 PluginError 的重复注册、ABI 不符、非法转换和回调拒绝等分类。扩展诊断记录插件 ID、版本、阶段、原因以及恢复建议。缺依赖时指出具体提供方，停用受阻时列出活动任务或依赖方。失败后不得遗留可执行的半注册命令。生命周期和异常恢复见[总体设计](专业插件总体架构设计.md)。

## SDK 接入入口

插件包含 [IZKPlugin.h](../../Platform/ZKPlugin/IZKPlugin.h)，实现 ZKPluginRuntime 命名空间中的 IZKPlugin。入口声明使用 ZK_PLUGIN_IID，身份与版本只从 Qt 元数据读取。上下文的 service(interfaceId, major, minMinor) 返回借用的 QObject 指针。服务缺失或版本不满足时返回空指针。调用方应按服务的公开接口转换并检查结果。

宿主在调用 instance() 前将 metaData() 返回的完整外层对象及宿主构建标识传给 [checkPluginCompatibility](../../Platform/ZKPlugin/PluginCompatibility.h)。该函数只核验 IID、ABI、API 及构建标识。受信路径、插件身份、依赖解析和自动启用策略仍由加载器检查。直接使用 PluginDescriptor 走旧接口只能核验其提供的 ABI 字段。

[最小测试插件](../../Tests/unit/PluginContract/Fixture.cpp) 演示入口声明。配套元数据中的 test-only 仅用于测试。启用应用和测试构建后，重新运行 CMake 配置，构建 ZKPluginContractTests 目标并执行以下命令。

```sh
ctest --test-dir <build> -C Release -R '^ZKPluginContractTests$' --no-tests=error --output-on-failure
```

该测试独立于渲染性能验收。它覆盖接口调用与兼容性拒绝，完整界面、任务和资源回收仍按[插件测试与验收规范](插件测试与验收规范.md)执行。

## 发现与刷新接口

宿主调用 [PluginDiscovery::scan](../../Platform/ZKPlugin/PluginDiscovery.h)，传入受信安装根目录的绝对路径和宿主 buildId。每次返回独立的 PluginCatalog 快照。byId 按插件 ID 排序，记录入口文件路径与清单。issues 记录问题路径、PluginError 和原因。空目录产生空快照，根目录无效时另有诊断。调用方应先检查诊断，不能据此直接移除正在使用的插件。

- 目录布局为 `Plugins/<pluginId>/<入口动态库>`。仅枚举可见的一级包目录及其直接包含的库文件。根目录散放的文件和更深层子目录不参与扫描。拒绝符号链接和目录联接。宿主负责配置受信根目录及其访问权限。
- [parsePluginManifest](../../Platform/ZKPlugin/PluginManifest.h) 先执行二进制兼容检查，再解析描述和依赖。上述示例中的字段均必填。ID 至少含两段，以点分隔，每段以小写 ASCII 字母起始，后续允许小写字母、数字及连字符。版本各段为十进制非负整数，最大值为 2147483647。拒绝直接自依赖和重复依赖。
- 目录名与 ID 必须逐字一致。错放的包单独报错，不占用其他目录的 ID。一个目录内多个通过校验的同名入口全部拒绝，逐条列出冲突文件。修复后重新扫描即可恢复索引。
- 扫描只读元数据，不调用 instance()，不执行 autoLoad，不修改 ZKPluginRegistry。进入索引仅代表清单合格，依赖是否存在、版本能否满足和间接环路由后续依赖解析阶段判断。加载前还须复核文件身份和兼容性。

## 依赖解析与运行管理

宿主在主线程创建唯一的 [PluginManager](../../Platform/ZKPlugin/PluginManager.h)，传入受信根目录、真实构建标识及生命周期长于管理器的上下文。宿主负责串行调用，禁止在插件回调中再次请求生命周期变更。

| 调用 | 行为 |
|---|---|
| refresh() | 返回新的磁盘索引。记录候选文件指纹，保留已驻留的加载器。不会执行 autoLoad |
| load(id) | 先解析所需依赖，按拓扑顺序加载并初始化，成功后为 Loaded。重复请求复用已初始化入口 |
| activate(id) | 先启用提供方，再启用使用方。失败时保留已成功的依赖，支持单独重试 |
| pause(id) | 拒绝停用仍被活动插件依赖的提供方。成功后为 Paused，重新启用不重复初始化 |
| status(id) | 分别返回磁盘可发现性、驻留标志、驻留版本、逻辑状态和重启动作 |
| loadedIds() | 返回已成功初始化且尚未逻辑关闭的 ID，按初始化顺序排列 |
| shutdown() | 进入终止阶段，按初始化逆序停用、检查并关闭。若被拒绝，保留管理器和上下文，清理占用后重试。成功后不再接受加载 |

[依赖解析器](../../Platform/ZKPlugin/PluginDependencyResolver.h) 接受发现快照和可选的目标列表。空列表分析全部插件。三段版本按数值比较，要求主版本相同且实际版本不低于最低版本。errors 按 ID 记录缺失项、版本冲突和闭合环路。按需加载时，目标存在错误就停止该次请求，不执行部分计划。若提供方已经初始化，使用其驻留清单计算依赖。

[加载器](../../Platform/ZKPlugin/PluginLoader.h) 仅接受来自受信发现流程的记录。首次实例化前复核文件路径、内容指纹、接口兼容性、身份、版本和依赖。指纹用于发现文件变化，部署方仍须控制安装目录写权限，避免扫描或加载期间并发改包。插件初始化失败时应自行清理部分初始化状态。失败的入口可能已驻留，此时逻辑状态仍为 Unloaded。

刷新后，已驻留文件消失且无替代项时标记 Remove。发现入口路径或内容变化、冲突或原文件不再合格时标记 Update。标记反映最近一次扫描结果，恢复原包后可以清除。已初始化入口继续使用驻留版本。Windows 锁定 DLL 时由安装程序另行暂存，宿主退出后再切换。管理器不覆盖、删除或物理卸载动态库。

## 诊断、重试与关闭

管理器的 diagnostics() 返回当前 JSON 快照。exportDiagnostics(path, error) 通过 QSaveFile 写入并提交，失败时返回 false 和文件错误。报告含本机路径和插件提供的错误消息，对外共享前须检查内容。

| 字段 | 解释 |
|---|---|
| schemaVersion、buildId、closing | 报告格式版本、宿主构建标识以及是否已进入终止阶段 |
| plugins | 逐项记录 ID、来源路径、磁盘与驻留版本、发现状态、驻留标志、逻辑状态和重启动作 |
| loadedIds | 成功初始化且尚未逻辑关闭的插件，按初始化顺序排列 |
| issues | 最近一次有效扫描的文件路径、错误码及说明 |
| events、eventCount | 按序保留最近 512 条事件及累计总数。每条包含序号、UTC 时间、插件 ID、阶段、错误码和详情。无明确归属的扫描事件使用空 ID |

state、restart、code 分别按 PluginState、RestartAction、PluginError 的整数值编码。既有枚举值保持稳定。重启原因 file-missing 表示原入口消失，candidate-rejected 表示磁盘候选未通过检查，path-changed 和 content-changed 分别表示路径与内容变化。

| 诊断 | 处理方式 |
|---|---|
| DependencyFailed | 根据依赖路径修复缺包、版本或环路，refresh 后重试 |
| LoadFailed | 核查路径、文件变化、依赖库与入口类型，重新扫描。已驻留且文件已变更时重启 |
| CallbackRejected | 按事件阶段处理插件初始化、启停或关闭拒绝。插件需回滚失败调用的局部资源，宿主显式重试 |
| InUse | 先停用依赖该提供方的使用方 |
| RestartRequired | 根据重启原因核对磁盘包，保留驻留实例，退出进程后处理文件 |
| Busy | 避免回调重入。终止阶段只能继续关闭，不能再次加载 |

首次调用 shutdown() 即进入终止阶段，即使某次回调拒绝关闭也不会恢复服务。解除占用后再次调用 shutdown()，已关闭项不会重复执行。终止阶段的 refresh() 只返回上一次的磁盘快照，不重新扫描或清空驻留记录。

服务 ID、版本匹配、借用期限及日志接口见[插件上下文与服务访问规范](插件上下文与服务访问规范.md)。

工程级数据访问采用独立的 IPluginDataService/1.0 接口。原有 IZKPluginContext 与 IProjectService 虚表保持不变。服务须从传入插件的上下文获取，详见[专业插件工程数据管理规范](专业插件工程数据管理规范.md)。平台内部 ProjectScene 和 ProjectEdit 布局已变更，须完整重编依赖它们的模块。

专业数据版本能力通过 IPluginDataSchema/1.0 独立提供，不更改 IPluginDataService/1.0 的虚表。迁移器仅在同步调用期间借用，宿主不得保留其指针。版本声明与只读边界见[专业插件工程数据管理规范](专业插件工程数据管理规范.md)。
