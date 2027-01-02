#include "ViewCubeSettingsDialog.h"
#include "ZKControlFactory.h"
#include "ZKWidgets.h"
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QPushButton>
#include <QSlider>
#include <QTimer>

int main(int argc, char** argv)
{
    ZKControlFactory::prepareApplication();
    QApplication app(argc, argv);
    if (!ZKControlFactory::initialize()) return 1;
    QWidget host;
    host.show();
    const auto palette = host.palette();
    for (auto id : {"open_project", "save_project", "undo"}) {
        QAction action(&host);
        action.setObjectName(QStringLiteral("zk.action.") + QString::fromLatin1(id));
        int calls = 0;
        QObject::connect(&action, &QAction::triggered, [&] { ++calls; });
        if (!ZKIconManager::bind(action)) return 2;
        ZKThemeManager::syncHostTheme(false);
        const auto light = action.icon().pixmap(20).toImage();
        ZKThemeManager::syncHostTheme(true);
        const auto dark = action.icon().pixmap(20).toImage();
        if (dark.isNull() || light.isNull() || (ZKControlFactory::usesFluent() && light == dark))
            return 3;
        action.trigger();
        if (calls != 1 || host.palette() != palette) return 4;
    }
    for (bool modern : {false, true}) {
        ViewCubeSettingsData data;
        data.locale = "en-US";
        data.renderMode = "custom";
        data.showCompassBelow = false;
        data.sizeAuto = false;
        data.sizePercent = 5;
        data.inactiveOpacity = 1.f;
        for (int step : {0, 1, 2}) {
            bool checked = false;
            QTimer::singleShot(0, &host, [&] {
                auto* dialog = qobject_cast<QDialog*>(app.activeModalWidget());
                if (!dialog) { app.exit(5); return; }
                auto* size = dialog->findChild<QSlider*>("zk.viewcube.size");
                auto* opacity = dialog->findChild<QSlider*>("zk.viewcube.opacity");
                auto* hover = dialog->findChild<QCheckBox*>("zk.viewcube.hover");
                auto* combo = dialog->findChild<QComboBox*>();
                if (!size || !opacity || !hover || !combo) { dialog->reject(); return; }
                checked = size->isEnabled() && size->value() == (step == 2 ? 100 : 5)
                          && opacity->value() == (step == 2 ? 5 : 100) && !hover->isEnabled();
                combo->setCurrentIndex(3);
                size->setValue(100);
                opacity->setValue(5);
                if (step == 0) { dialog->reject(); return; }
                if (step == 2) {
                    dialog->findChild<QPushButton*>("zk.viewcube.restore")->click();
                    checked &= !size->isEnabled() && hover->isEnabled();
                }
                if (modern) dialog->findChild<QPushButton*>("zk.accept")->click();
                else dialog->accept();
            });
            const bool accepted = ViewCubeSettingsDialog::edit(&host, data, modern);
            if (!checked || accepted != (step != 0)) return 6;
            if (data.locale != "en-US" || data.renderMode != "custom") return 7;
            if (!step && (data.sizePercent != 5 || data.screenPosition != "top-right")) return 8;
            if (step == 1 && (data.screenPosition != "bottom-left" || data.sizePercent != 100
                              || !qFuzzyCompare(data.inactiveOpacity, 0.05f))) return 9;
            if (step == 2 && (!data.sizeAuto || data.sizePercent != 50)) return 10;
        }
    }
    return 0;
}
