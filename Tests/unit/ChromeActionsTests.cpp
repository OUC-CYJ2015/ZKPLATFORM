#include <QTimer>
#include "ChromeActions_p.h"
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
