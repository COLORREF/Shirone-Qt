#include "widget.h"

#include <QApplication>
#ifdef QT_WEBVIEW_LIB
#include <QtWebView/QtWebView>
#endif

int main(int argc, char *argv[])
{
    // 允许 Qt 为 64px 及以上的文字合成粗体，例如首页 80px 的 Banner 标题。
    qputenv("QT_NO_SYNTHESIZED_BOLD_LIMIT", "1");
#ifdef QT_WEBVIEW_LIB
    QtWebView::initialize();
#endif
    QApplication app(argc, argv);
    Widget w;
    w.show();
    return QApplication::exec();
}
