#pragma once

#include <QKeyEvent>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QPointer>
#include <QShortcut>
#include <QWindow>

// Scoped to a single MDI workspace. The renderer still owns mouse, camera
// and ordinary keyboard events. Do not activate on Show, FocusIn or Resize.
class ZKViewportInput final : public QObject
{
public:
    explicit ZKViewportInput(QMdiSubWindow* sub) : QObject(sub), m_sub(sub) {}

    static QMdiSubWindow* current(QMdiArea* area)
    {
        auto* sub = area ? area->currentSubWindow() : nullptr;
        return sub && sub->mdiArea() == area && !sub->isHidden() && !sub->isMinimized()
               && sub->widget() ? sub : nullptr;
    }

    static void installShortcuts(QMdiArea* area)
    {
        for (bool reverse : {false, true}) {
            const auto key = reverse ? QKeySequence(Qt::SHIFT | Qt::Key_F6) : QKeySequence(Qt::Key_F6);
            auto* shortcut = new QShortcut(key, area);
            shortcut->setAutoRepeat(false);
            connect(shortcut, &QShortcut::activated, area, [area, reverse] { cycle(area, reverse); });
        }
    }

private:
    static void cycle(QMdiArea* area, bool reverse)
    {
        if (area->subWindowList().size() < 2) return;
        if (auto* top = area->window()->windowHandle()) top->requestActivate();
        if (reverse) area->activatePreviousSubWindow();
        else area->activateNextSubWindow();
        if (auto* sub = current(area)) sub->setFocus(Qt::ShortcutFocusReason);
    }

    static void leave(QMdiArea* area, QWidget* page, bool reverse)
    {
        // Skip all MDI children, including NoFocus window containers. A dock
        // or Ribbon control may already be Qt's focusWidget while the native
        // child has OS focus, so return native activation to the host too.
        QWidget* target = page;
        do {
            target = reverse ? target->previousInFocusChain() : target->nextInFocusChain();
            if (target != area && !area->isAncestorOf(target) && target->isVisible() &&
                target->isEnabled() && (target->focusPolicy() & Qt::TabFocus)) break;
        } while (target != page);
        if (target == page) target = area;
        if (auto* top = target->window()->windowHandle()) top->requestActivate();
        target->setFocus(reverse ? Qt::BacktabFocusReason : Qt::TabFocusReason);
    }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        const auto type = event->type();
        if (type != QEvent::MouseButtonPress && type != QEvent::KeyPress &&
            type != QEvent::KeyRelease && type != QEvent::ShortcutOverride) return false;
        auto* area = m_sub ? m_sub->mdiArea() : nullptr;
        if (!area || m_sub->isHidden() || !m_sub->widget()) return false;
        if (type == QEvent::MouseButtonPress) {
            QPointer<QObject> guard(watched);
            if (area->activeSubWindow() != m_sub) area->setActiveSubWindow(m_sub);
            return !guard; // Allow the original press through to vsgQt.
        }

        auto* key = static_cast<QKeyEvent*>(event);
        if (key->modifiers() != Qt::NoModifier && key->modifiers() != Qt::ShiftModifier)
            return false;
        const bool tab = key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab;
        if (!tab && key->key() != Qt::Key_F6) return false;
        key->accept();
        if (type == QEvent::KeyPress && !key->isAutoRepeat()) {
            const bool reverse = key->key() == Qt::Key_Backtab || key->modifiers() == Qt::ShiftModifier;
            if (tab) leave(area, m_sub->widget(), reverse);
            else cycle(area, reverse);
        }
        return true;
    }

    QPointer<QMdiSubWindow> m_sub;
};
