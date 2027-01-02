#include <QTimer>
#include "ChromeActions_p.h"
#include "WorkspacePanels_p.h"
#include "ClassicChrome_p.h"
#include "CadIcons_p.h"
#include "RibbonIcons_p.h"
#include <QTabBar>
#include <QTableWidget>
#include <QTemporaryDir>

int main(int argc,char** argv)
{
    QApplication app(argc,argv);
    QTemporaryDir dir;
    if (!dir.isValid()) return 1;
    QSettings settings(dir.filePath("test.ini"),QSettings::IniFormat);
    settings.setValue("policy/uiStyle","Classic");
    if (chromeOverride("uiStyle",{"Classic","ModernIntent"},settings)!="ModernIntent") return 2;
    settings.setValue("policy/themeMode","Light");
    if (chromeOverride("themeMode",{"Dark","Light"},settings)!="Light") return 3;
    for (bool dark:{true,false}) {
        const auto colors=ClassicChrome::palette(dark);
        for (int i=0;i<=int(RibbonIcons::Shape::Graphics);++i) {
            const auto icon=RibbonIcons::make(RibbonIcons::Shape(i),dark);
            for (int size:{16,28,56}) {
                const auto pixels=icon.pixmap(QSize(size,size),1.0).toImage();
                if (pixels.size()!=QSize(size,size)) return 10;
                int painted=0;
                for (int y=0;y<size;++y)
                    for (int x=0;x<size;++x)
                        painted+=qAlpha(pixels.pixel(x,y))>0;
                if (painted<10 || painted==size*size) return 11;
            }
        }
        QTabBar tabs;
        tabs.addTab("Drawing 1");
        tabs.setStyleSheet(colors.tabs());
        QTableWidget table(2,2);
        table.setStyleSheet(colors.dock());
        const auto sheet=colors.ribbon()+colors.dock()+colors.tabs();
        if (sheet.contains('%') || !QColor(colors.frame).isValid()) return 8;
        for (auto shape:{CadIcons::NewFile,CadIcons::Folder,CadIcons::Save,CadIcons::Undo,CadIcons::Redo}) {
            const auto icon=CadIcons::make(shape,dark);
            if (icon.pixmap(18,18).isNull()) return 9;
        }
    }
    QMainWindow window;
    auto* action=new QAction("Fit selection",&window);
    action->setObjectName("zk.action.fit_selection");
    action->setShortcut(QKeySequence("Ctrl+9"));
    int calls=0;
    QObject::connect(action,&QAction::triggered,[&]{ ++calls; });
    ActionRegistry registry(&window);
    if (registry.get("fit_selection")!=action || window.actions().count(action)!=1) return 4;
    if (!(registry.commands.value("fit_selection").contextMask & int(SelectionKind::Pipe))) return 5;
    for (bool enabled:{true,false}) {
        action->setEnabled(enabled);
        QTimer::singleShot(0,[]{
            auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            dialog->findChild<QLineEdit*>()->setText("fit ctrl+9");
            dialog->accept();
        });
        CommandRouter::search(&window,registry);
        if (calls!=1) return 6;
    }
    ToolSets tools(registry);
    action->setEnabled(true);
    bool found=false;
    for (auto* button:tools.findChildren<QToolButton*>()) {
        if (button->defaultAction()!=action) continue;
        button->click();
        found=true;
    }
    if (!found || calls!=2) return 12;
    AgentPane pane;
    pane.setContext("a","Road",2);
    auto* editor=pane.findChild<QPlainTextEdit*>("agentInput");
    auto* save=pane.findChild<QPushButton*>("saveDraft");
    auto* drafts=pane.findChild<QListWidget*>("agentDrafts");
    if (!editor || !save || !drafts || save->isEnabled()) return 13;
    editor->setPlainText("Test");
    save->click();
    if (drafts->count()!=1 || !editor->toPlainText().isEmpty()) return 14;
    pane.setCurrentIndex(1);
    pane.focusComposer();
    pane.setContext("a","Road",3);
    if (pane.currentIndex()!=0 || drafts->count()!=1) return 15;
    pane.setContext("b","Bridge",0);
    if (drafts->count() || calls!=2) return 16;
    for (bool dark:{true,false}) {
        tools.applyTheme(ChromeTokens::forMode(dark));
        pane.applyTheme(ChromeTokens::forMode(dark));
        if (pane.grab().isNull() || tools.grab().isNull()) return 17;
    }
    delete action;
    return registry.get("fit_selection")?7:0;
}
