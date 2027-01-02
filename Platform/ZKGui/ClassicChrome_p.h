#pragma once
#include <QColor>
#include <QString>

// Classic uses a cool slate command surface above a recessed document strip.
struct ClassicChrome {
    QString frame, surface, field, edge, text, muted, hover, accent;
    static ClassicChrome palette(bool dark) {
        if (dark) return {"#202124","#323337","#45474c","#26272a","#f0f2f4","#c5c9cf","#484c52","#39bff3"};
        return {"#e1e6ed","#f1f4f8","#ffffff","#c1cad5","#202d3c","#445569","#d8e7f5","#156798"};
    }
    QString ribbon() const {
        return QStringLiteral(
            "ZKRibbonBar,ZKRibbonTabBar,ZKRibbonQuickAccessBar,ZKRibbonButtonGroupWidget {background:%1;color:%5;}"
            "ZKRibbonTabBar::tab {background:%1;color:%6;border:0;padding:3px 10px;}"
            "ZKRibbonTabBar::tab:selected {background:%2;color:%5;border-top:2px solid %8;}"
            "ZKRibbonCategory,ZKRibbonStackedWidget,ZKRibbonPanel {background:%2;color:%5;border:0;}"
            "ZKRibbonPanel {border-right:1px solid %4;}"
            "ZKRibbonPanel QLabel {color:%6;background:transparent;}ZKRibbonPanelLabel {color:%6;background:%2;border-top:1px solid %3;}"
            "ZKRibbonBar QToolButton {color:%5;background:transparent;border:1px solid transparent;border-radius:1px;}"
            "ZKRibbonBar QToolButton:disabled {color:%6;}ZKRibbonPanel QToolButton {padding:0 2px;}"
            "ZKRibbonTabBar::tab:hover,ZKRibbonBar QToolButton:hover {background:%7;}"
            "ZKRibbonBar QToolButton:checked {background:%3;border-color:%8;}ZKRibbonBar QToolButton:pressed {background:%4;border-color:%8;}"
            "ZKRibbonBar QComboBox {background:%3;color:%5;border:1px solid %4;padding:1px 5px;}")
            .arg(frame,surface,field,edge,text,muted,hover,accent);
    }
    QString dock() const {
        return QStringLiteral(
            "QDockWidget,QDockWidget::title {background:%1;color:%5;}"
            "QTreeWidget,QTableWidget,QListWidget {background:%2;color:%5;gridline-color:%4;"
            "border:1px solid %4;selection-background-color:%7;selection-color:%5;}"
            "QHeaderView::section {background:%1;color:%5;padding:3px 6px;border:0;border-right:1px solid %4;}"
            "QTreeWidget::item,QListWidget::item {min-height:21px;}"
            "QTableWidget::item {padding:0 4px;}QTableWidget::item:!selected {color:%6;}"
            "QComboBox,QLineEdit {background:%3;color:%5;border:1px solid %4;border-radius:0;}"
            "QSplitter::handle {background:%4;}").arg(frame,surface,field,edge,text,muted,hover);
    }
    QString tabs() const {
        return QStringLiteral(
            "QTabBar {background:%1;}"
            "QTabBar::tab {background:%1;color:%3;border:0;padding:5px 11px;margin-right:1px;}"
            "QTabBar::tab:hover {background:%4;}"
            "QTabBar::tab:selected {background:%6;color:%1;font-weight:600;border-top:2px solid %6;}")
            .arg(frame,surface,muted,hover,text,accent);
    }
};
