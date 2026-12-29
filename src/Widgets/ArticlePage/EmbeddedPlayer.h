#pragma once
#include <QtGlobal>

#if defined(Q_OS_WASM) || defined(QT_WEBVIEW_LIB)
#include <QPolygon>
#include <QRect>
#ifdef Q_OS_WASM
#include <emscripten/val.h>
#else
#include <QPointer>
class QWebView;
#endif

class QUrl;
class QWidget;

// 平台播放器在 Qt 的栅格画布之外合成，位置和裁剪区域由正文提供。
class EmbeddedPlayer final
{
public:
    static bool supported();
    EmbeddedPlayer(QWidget *window, const QUrl &url, const QString &title);
    ~EmbeddedPlayer();
    Q_DISABLE_COPY(EmbeddedPlayer)

    void place(const QRect &bounds, const QPolygon &mask);

private:
    QRect _bounds;
    QPolygon _mask;
#ifdef Q_OS_WASM
    emscripten::val _frame;
#else
    QPointer<QWebView> _frame;
#endif
};
#endif
