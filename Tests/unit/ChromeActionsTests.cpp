#include <QTimer>
#include "ChromeActions_p.h"
#include "ClassicChrome_p.h"
#include "CadIcons_p.h"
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
    delete action;
    return registry.get("fit_selection")?7:0;
}
