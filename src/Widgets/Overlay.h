#pragma once
#include <QApplication>
#include <QKeyEvent>
#include <QScrollArea>
#include <QScroller>

namespace Overlay
{
    inline bool contains(QWidget *panel, QWidget *target)
    {
        return panel && target && (panel == target || panel->isAncestorOf(target));
    }

    // 只遍历当前层的焦点链。确认框关闭时，外层面板仍是活动层。
    inline bool moveFocus(QWidget *panel, bool forward)
    {
        QWidget *item = QApplication::focusWidget();
        if (!contains(panel, item))
            item = panel;
        auto *start = item;
        do
        {
            item = forward ? item->nextInFocusChain() : item->previousInFocusChain();
            if (!panel->isAncestorOf(item) || !item->isVisible() || !item->isEnabled() ||
                !(item->focusPolicy() & Qt::TabFocus))
                continue;
            item->setFocus(forward ? Qt::TabFocusReason : Qt::BacktabFocusReason);
            for (auto *p = item->parentWidget(); p && p != panel; p = p->parentWidget())
            {
                if (auto *area = qobject_cast<QScrollArea *>(p))
                {
                    area->ensureWidgetVisible(item, 0, 0);
                    break;
                }
            }
            break;
        } while (item != start);
        return true;
    }

    // 从最上层可见弹层推导锁定范围，无需在多个关闭路径中成对解锁。
    inline bool filter(QWidget *panel, bool modal, QObject *receiver, QEvent *event)
    {
        if (event->type() == QEvent::KeyPress)
        {
            const auto *key = static_cast<QKeyEvent *>(event);
            if (key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab)
                return moveFocus(panel, key->key() == Qt::Key_Tab && !key->modifiers().testFlag(Qt::ShiftModifier));
        }
        if (!modal)
            return false;
        auto *target = qobject_cast<QWidget *>(receiver);
        if (!target || contains(panel, target))
            return false;
        switch (event->type())
        {
            case QEvent::ScrollPrepare:
            case QEvent::Scroll:
            case QEvent::Gesture:
            case QEvent::Wheel:
            case QEvent::KeyPress:
                return true;
            default:
                return false;
        }
    }
} // namespace Overlay
