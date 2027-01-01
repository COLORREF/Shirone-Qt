#pragma once

#include "Core/Defs.h"
#include <QWidget>

// 同组互斥，按传入顺序发出选项下标。图标按钮以文字作为提示和无障碍名称。
class SegmentedControl final : public QWidget
{
    Q_OBJECT
public:
    struct Option
    {
        QString label;
        UiMetrics::IconKind icon = UiMetrics::IconKind::Count;
        QString objectName;
    };

    SegmentedControl(const QString &name, int rem, const QList<Option> &options, int current, QWidget *parent);

signals:
    void currentChanged(int index);
};
