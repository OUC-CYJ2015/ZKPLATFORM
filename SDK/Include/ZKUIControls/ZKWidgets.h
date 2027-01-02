#pragma once
#include "zkuicontrols_global.h"
#include <QDialog>
#include <QIcon>
#include <functional>

class QAction;
class QCheckBox;
class QComboBox;
class QLineEdit;
class QSlider;
class QPushButton;

namespace ZKControlFactory {
ZKUICONTROLS_EXPORT QCheckBox* checkBox(const QString& label, QWidget* parent);
ZKUICONTROLS_EXPORT QComboBox* comboBox(QWidget* parent);
ZKUICONTROLS_EXPORT QSlider* slider(QWidget* parent);
ZKUICONTROLS_EXPORT QLineEdit* lineEdit(QWidget* parent);
}

// GUI thread only. The host owns theme preferences and global style sheets.
namespace ZKThemeManager {
// Synchronize Fluent and icons without replacing the host palette.
ZKUICONTROLS_EXPORT void syncHostTheme(bool dark);
ZKUICONTROLS_EXPORT void apply(QWidget& window, bool dark);
}
namespace ZKIconManager {
ZKUICONTROLS_EXPORT QIcon icon(const QString& key, const QIcon& fallback = {});
ZKUICONTROLS_EXPORT bool bind(QAction& action, const QString& key = {});
}

class ZKUICONTROLS_EXPORT ZKDialog : public QDialog {
public:
    // Takes ownership of content. The validator returns an empty string on success.
    ZKDialog(QWidget* parent, const QString& title, QWidget* content,
             std::function<QString()> validate = {});
};

namespace ZKMessageBox {
enum class Result { Cancel, Primary, Secondary };
ZKUICONTROLS_EXPORT Result ask(QWidget* parent, const QString& title, const QString& text,
                              const QString& primary, const QString& secondary = {});
}
