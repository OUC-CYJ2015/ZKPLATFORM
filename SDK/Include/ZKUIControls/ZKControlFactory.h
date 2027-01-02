#pragma once

#include "zkuicontrols_global.h"
#include <QString>

class QWidget;
class QPushButton;

namespace ZKControlFactory {
// Call before QApplication, then initialize on the GUI thread after construction.
ZKUICONTROLS_EXPORT void prepareApplication();
ZKUICONTROLS_EXPORT bool initialize();
ZKUICONTROLS_EXPORT bool usesFluent();
enum class ButtonRole { Normal, Primary };
ZKUICONTROLS_EXPORT QPushButton* button(const QString& text, QWidget* parent,
                                       ButtonRole role = ButtonRole::Normal);
}
