# ViewCube 素材占位清单

本目录用于三维视图 ViewCube 素材预留，便于美术与前端并行协作。

## 目录结构

- `textures/`: 贴图与遮罩占位
- `icons/`: 图标占位
- `config/`: 渲染模式与语言配置模板

## 占位规则

1. `.placeholder` 文件为文件名占位，提交正式素材后可删除。
2. 正式贴图建议使用 PNG（支持透明通道）。
3. 正式图标建议提供 SVG，并按状态命名（`normal/hover/pressed/disabled`）。

## 分阶段策略

1. Phase 1 使用 `text` 渲染（程序绘制 + i18n 文案），可不依赖 `textures/`。
2. Phase 2 启用 `material` 渲染，逐步替换 `text` 渲染视觉层。
3. `material` 资源缺失时应自动回退到 `text`，不得影响交互能力。

## 对应 spec

参考 `Doc/OpenSpec/平台层优化开发/design-3d-viewcube/spec.md` 的“素材准备清单”。
