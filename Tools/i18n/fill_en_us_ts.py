#!/usr/bin/env python3
"""Fill zkplatform_en_US.ts translations from a Chinese->English map."""

from __future__ import annotations

import re
import sys
import xml.sax.saxutils
from pathlib import Path

# 平台 UI 中文 -> 英文（本期 zh-CN / en-US）
ZH_EN: dict[str, str] = {
    "工程: 未创建": "Project: None",
    "模式: 无工程": "Mode: No project",
    "状态: 就绪": "Status: Ready",
    "zCloud Plateform": "zCloud Platform",
    "暗黑主题已启用": "Dark theme enabled",
    "文件": "File",
    "工程": "Project",
    "新建工程": "New Project",
    "关闭工程": "Close Project",
    "退出": "Exit",
    "视图": "View",
    "视口": "Viewport",
    "平面视口": "Plan Viewport",
    "剖面视口": "Section Viewport",
    "三维视口": "3D Viewport",
    "关闭当前视口": "Close Active Viewport",
    "布局": "Layout",
    "平铺视口": "Tile Viewports",
    "层叠视口": "Cascade Viewports",
    "同步视图(预留)": "Sync Views (reserved)",
    "主题": "Theme",
    "明亮主题": "Light Theme",
    "暗黑主题": "Dark Theme",
    "视口背景-黑色": "Viewport Background - Black",
    "视口背景-白色": "Viewport Background - White",
    "视口背景-深蓝灰": "Viewport Background - Deep Blue Gray",
    "天空与云": "Sky & Clouds",
    "大气光照": "Atmospheric Lighting",
    "体积云": "Volumetric Clouds",
    "质量: 性能": "Quality: Performance",
    "质量: 平衡": "Quality: Balanced",
    "质量: 画质": "Quality: Quality",
    "视图(&V)": "View(&V)",
    "文档窗口": "Document Panel",
    "侧边窗口": "Side Panel",
    "重置默认布局": "Reset Default Layout",
    "语言: 中文": "Language: Chinese",
    "语言: English": "Language: English",
    "渲染: 文字": "Render: Text",
    "渲染: 材质(预留)": "Render: Material (reserved)",
    "设置...": "Settings...",
    "文档结构": "Document Structure",
    "当前暂无文档": "No document",
    "属性": "Property",
    "值": "Value",
    "项目结构": "Project Structure",
    "图层管理": "Layer Manager",
    "资源浏览": "Resource Browser",
    "已恢复窗口布局": "Window layout restored",
    "已使用默认窗口布局": "Using default window layout",
    "已重置为默认布局": "Reset to default layout",
    "已平铺全部视口": "All viewports tiled",
    "已层叠全部视口": "All viewports cascaded",
    "同步视图能力预留，后续接入渲染相机联动": "Sync views reserved for future camera linkage",
    "已切换到明亮主题": "Switched to light theme",
    "明亮主题切换失败": "Failed to switch to light theme",
    "已切换到暗黑主题": "Switched to dark theme",
    "暗黑主题切换失败": "Failed to switch to dark theme",
    "ViewCube 已切换为中文": "ViewCube switched to Chinese",
    "ViewCube has switched to English": "ViewCube has switched to English",
    "当前无可切换的 ViewCube": "No ViewCube available to switch",
    "ViewCube 已切换为文字渲染": "ViewCube switched to text rendering",
    "ViewCube 已切换为材质渲染": "ViewCube switched to material rendering",
    "ViewCube 材质渲染未就绪，已回退文字模式": "ViewCube material rendering not ready, fell back to text",
    "文档窗口已显示": "Document panel shown",
    "文档窗口已隐藏": "Document panel hidden",
    "文档窗口已切换为浮动": "Document panel floating",
    "文档窗口已停靠": "Document panel docked",
    "已创建工程，正在初始化三维视口…": "Project created, initializing 3D viewport…",
    "未创建": "Not created",
    "无激活工程": "No active project",
    "当前工程: %1 — 正在打开默认三维视口…": "Current project: %1 — opening default 3D viewport…",
    "当前工程: %1": "Current project: %1",
    "工程已关闭: %1": "Project closed: %1",
    "当前视口: %1 (%2)": "Active viewport: %1 (%2)",
    "模式: 已修改": "Mode: Modified",
    "模式: 编辑": "Mode: Edit",
    "当前视口不支持背景预设": "Active viewport does not support background presets",
    "已设置视口背景: 白色": "Viewport background set to white",
    "已设置视口背景: 深蓝灰": "Viewport background set to deep blue gray",
    "已设置视口背景: 黑色": "Viewport background set to black",
    "视口背景设置失败": "Failed to set viewport background",
    "当前视口不支持大气光照": "Active viewport does not support atmospheric lighting",
    "已开启大气光照": "Atmospheric lighting enabled",
    "已关闭大气光照": "Atmospheric lighting disabled",
    "大气光照设置失败": "Failed to set atmospheric lighting",
    "当前视口不支持体积云": "Active viewport does not support volumetric clouds",
    "已开启体积云": "Volumetric clouds enabled",
    "已关闭体积云": "Volumetric clouds disabled",
    "体积云设置失败": "Failed to set volumetric clouds",
    "当前视口不支持质量档": "Active viewport does not support quality presets",
    "渲染质量: 画质优先": "Render quality: quality first",
    "渲染质量: 平衡": "Render quality: balanced",
    "渲染质量: 性能优先": "Render quality: performance first",
    "质量档设置失败": "Failed to set quality preset",
    "ViewCube 设置已应用": "ViewCube settings applied",
    "请先新建工程，再创建视口": "Create a project before adding viewports",
    "M2 视口占位": "M2 viewport placeholder",
    "视口列表": "Viewport List",
    "暂无视口": "No viewports",
    "已创建%1(%2)": "Created %1 (%2)",
    "当前视口已关闭": "Active viewport closed",
    "当前无可关闭视口": "No viewport to close",
    "工程资源": "Project Resources",
    "工程名": "Project Name",
    "工程ID": "Project ID",
    "ViewCube 设置": "ViewCube Settings",
    "显示": "Display",
    "右上": "Top Right",
    "左上": "Top Left",
    "右下": "Bottom Right",
    "左下": "Bottom Left",
    "屏幕位置:": "Screen position:",
    "自动": "Auto",
    "ViewCube 大小:": "ViewCube size:",
    "不活动时的不透明度:": "Inactive opacity:",
    "显示 UCS 菜单（预留）": "Show UCS menu (reserved)",
    "在 ViewCube 上拖动时": "When dragging on ViewCube",
    "捕捉到最近的视图": "Snap to nearest view",
    "在 ViewCube 上单击时": "When clicking ViewCube",
    "视图更改后进行范围缩放（预留）": "Zoom extents after view change (reserved)",
    "切换视图时使用视图特场（预留）": "Use view transition when switching (reserved)",
    "将 ViewCube 设置为当前 UCS 的方向（预留）": "Align ViewCube to current UCS (reserved)",
    "保持场景正立（预留）": "Keep scene upright (reserved)",
    "在 ViewCube 下方显示指南针": "Show compass below ViewCube",
    "恢复默认设置": "Restore defaults",
    "界面语言": "UI Language",
    "中文": "Chinese",
    "English": "English",
    "界面语言已切换为中文": "UI language switched to Chinese",
    "界面语言已切换为 English": "UI language switched to English",
    "界面语言切换失败": "Failed to switch UI language",
    "ZKPlateform 启动失败": "ZKPlatform failed to start",
    "ZKPlateform": "ZKPlatform",
    "ERROR": "ERROR",
    "确定": "OK",
    "unknown exception": "Unknown exception",
}

UNFINISHED_RE = re.compile(
    r"(<source>(?P<source>[^<]*)</source>\s*)<translation type=\"unfinished\"></translation>",
    re.MULTILINE,
)


def fill_ts(path: Path) -> int:
    text = path.read_text(encoding="utf-8")
    filled = 0

    def repl(match: re.Match[str]) -> str:
        nonlocal filled
        source = match.group("source")
        if source in ZH_EN:
            filled += 1
            text = xml.sax.saxutils.escape(ZH_EN[source])
            return f'{match.group(1)}<translation>{text}</translation>'
        if re.search(r"[\u4e00-\u9fff]", source):
            return match.group(0)
        filled += 1
        text = xml.sax.saxutils.escape(source)
        return f'{match.group(1)}<translation>{text}</translation>'

    new_text = UNFINISHED_RE.sub(repl, text)
    path.write_text(new_text, encoding="utf-8")
    return filled


def main() -> int:
    ts = Path(__file__).resolve().parents[2] / "Platform" / "ZKI18n" / "translations" / "zkplatform_en_US.ts"
    if len(sys.argv) > 1:
        ts = Path(sys.argv[1])
    count = fill_ts(ts)
    print(f"Filled {count} translations in {ts}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
