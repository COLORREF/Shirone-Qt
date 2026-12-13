#include "widget.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    // 允许 Qt 为 64px 及以上的文字合成粗体，例如首页 80px 的 Banner 标题。
    qputenv("QT_NO_SYNTHESIZED_BOLD_LIMIT", "1");
    QApplication app(argc, argv);
    Widget w;
    w.show();
    return QApplication::exec();
}
