#pragma once
#include <QtGlobal>

#ifdef Q_OS_WASM
#include <QPolygon>
#include <QRect>
#include <emscripten/val.h>

class QUrl;

// 平台播放器在 Qt 的栅格画布之外合成，位置和裁剪区域由正文提供。
class EmbeddedPlayer final
{
public:
    static bool supported();
    EmbeddedPlayer(const QUrl &url, const QString &title);
    ~EmbeddedPlayer();
    Q_DISABLE_COPY(EmbeddedPlayer)

    void place(const QRect &bounds, const QPolygon &mask);

private:
    QRect _bounds;
    QPolygon _mask;
    emscripten::val _frame;
};
#endif
