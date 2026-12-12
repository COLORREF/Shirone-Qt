#include "widget.h"

#include <QApplication>
#include <QQuickWidget>
#include <QDebug>

int main(int argc, char *argv[])
{
#ifdef Q_OS_WASM
    // 允许 Qt 为 64px 及以上的文字合成粗体，例如首页 80px 的 Banner 标题。
    qputenv("QT_NO_SYNTHESIZED_BOLD_LIMIT", "1");
#endif
    QApplication a(argc, argv);

    // 验证实际主程序链接的资源，避免测试程序的独立 qrc 掩盖打包遗漏。
    if (a.arguments().contains(QStringLiteral("--check-resources"))) {
        QQuickWidget view;
        view.setSource(QUrl(QStringLiteral("qrc:/qml/BannerCarousel.qml")));
        if (view.status() != QQuickWidget::Ready || !view.rootObject())
            return 1;
        qInfo() << "Banner QML resource loaded successfully";
        return 0;
    }

    Widget w;
    w.show();

    return a.exec();
}
