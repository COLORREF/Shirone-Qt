#include "FontManager.h"
#include "Core/UiFont.h"
#include <QFontDatabase>
#include "Core/NetworkManager/NetworkManager.h"
#include <QApplication>

FontManager &FontManager::instance()
{
    static auto *manager = new FontManager;
    return *manager;
}

FontManager::FontManager() :
    QObject(qApp)
{}

void FontManager::initialize(const QList<QUrl> &urls)
{
    _pending = urls.size();
    if (urls.isEmpty())
    {
        applyDefaultFont();
        return;
    }
    auto *batch = new QObject(this);
    for (const auto &url: urls)
    {
        NetworkManager::instance().get(url, batch, [this, batch, url](const QByteArray &data) {
            if (data.isEmpty() || QFontDatabase::addApplicationFontFromData(data) < 0)
            {
                if (!data.isEmpty())
                    qWarning() << "字体注册失败" << url;
                delete batch;
                emit failed();
                return;
            }
            if (--_pending == 0)
            {
                delete batch;
                applyDefaultFont();
            }
        });
    }
}

void FontManager::applyDefaultFont()
{
    QFont font;
    if (!UiFont::families.regular.isEmpty())
        font.setFamilies(UiFont::families.regular);
    font.setPixelSize(UiMetrics::Font::DefaultSize);
    QApplication::setFont(font);
    emit ready();
}
