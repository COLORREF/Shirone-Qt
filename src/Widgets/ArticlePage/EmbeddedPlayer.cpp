#include "EmbeddedPlayer.h"

#if defined(Q_OS_WASM) || defined(QT_WEBVIEW_LIB)
#include <QUrl>
#include <QWidget>

#ifdef Q_OS_WASM
using emscripten::val;

bool EmbeddedPlayer::supported()
{
    // 跨源隔离页面只能通过无凭据 iframe 嵌入这些平台。
    if (!val::global("window")["crossOriginIsolated"].isTrue())
        return true;
    const auto frame = val::global("document").call<val>("createElement", std::string("iframe"));
    return !frame["credentialless"].isUndefined();
}

EmbeddedPlayer::EmbeddedPlayer(QWidget *window, const QUrl &url, const QString &title) :
    _frame(val::global("document").call<val>("createElement", std::string("iframe")))
{
    Q_UNUSED(window)
    _frame.set("title", title.toStdString());
    _frame.set("allow", std::string("autoplay; fullscreen; picture-in-picture; encrypted-media"));
    _frame["style"].set("cssText", std::string("position:fixed;z-index:10;border:0;visibility:hidden"));
    _frame.set("src", url.toEncoded().toStdString());
    val::global("document")["body"].call<void>("appendChild", _frame);
}

EmbeddedPlayer::~EmbeddedPlayer()
{
    _frame.call<void>("remove");
}

void EmbeddedPlayer::place(const QRect &bounds, const QPolygon &mask)
{
    if (_bounds == bounds && _mask == mask)
        return;
    auto style = _frame["style"];
    if (_bounds != bounds)
    {
        const auto px = [](int n) { return std::to_string(n) + "px"; };
        style.set("left", px(bounds.x()));
        style.set("top", px(bounds.y()));
        style.set("width", px(bounds.width()));
        style.set("height", px(bounds.height()));
        _bounds = bounds;
    }
    if (_mask == mask)
        return;
    _mask = mask;
    style.set("visibility", std::string(mask.isEmpty() ? "hidden" : "visible"));
    if (!mask.isEmpty())
    {
        QStringList points;
        for (const auto &p: mask)
            points << QStringLiteral("%1px %2px").arg(p.x()).arg(p.y());
        style.set("clipPath", QStringLiteral("polygon(evenodd, %1)").arg(points.join(',')).toStdString());
    }
}

#else
#include <QtWebView/QWebView>

bool EmbeddedPlayer::supported()
{
    return true;
}

EmbeddedPlayer::EmbeddedPlayer(QWidget *window, const QUrl &url, const QString &title) :
    _frame(new QWebView(window->windowHandle()))
{
    _frame->setTitle(title);
    _frame->setUrl(url);
}

EmbeddedPlayer::~EmbeddedPlayer()
{
    delete _frame.data();
}

void EmbeddedPlayer::place(const QRect &bounds, const QPolygon &mask)
{
    if (_bounds != bounds)
    {
        _frame->setGeometry(bounds);
        _bounds = bounds;
    }
    if (_mask == mask)
        return;
    _mask = mask;
    if (!mask.isEmpty())
        _frame->setMask(QRegion(mask));
    _frame->setVisible(!mask.isEmpty());
}
#endif
#endif
