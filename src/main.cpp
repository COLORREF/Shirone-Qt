#include "widget.h"

#include <QApplication>

#ifdef Q_OS_WASM
#include "Core/AppResources/AppResources.h"
#include <emscripten.h>
#endif

int main(int argc, char *argv[])
{
    // 允许 Qt 为 64px 及以上的文字合成粗体，例如首页 80px 的 Banner 标题。
    qputenv("QT_NO_SYNTHESIZED_BOLD_LIMIT", "1");
    QApplication app(argc, argv);
#ifdef Q_OS_WASM
    auto &resources = AppResources::instance();
    QObject::connect(&resources, &AppResources::failed, &app, [](const QString &file) {
        EM_ASM({ Module['onResourceError'](UTF8ToString($0)); }, file.toUtf8().constData());
    });
    // 等待主窗口同步处理 ready 并完成首屏布局。
    QObject::connect(&resources, &AppResources::ready, &app, [] {
        EM_ASM({ Module['onUiReady'](); });
    }, Qt::QueuedConnection);
#endif
    Widget w;
    w.show();
    return QApplication::exec();
}
