#include "FontManager.h"
#include "StartupResourceLoader.h"
#include "Core/UiFont.h"
#include <QFontDatabase>
#include <QApplication>

FontManager &FontManager::instance()
{
    static auto *manager = new FontManager;
    return *manager;
}

FontManager::FontManager() :
    QObject(qApp)
{}

void FontManager::initialize(const QUrl &baseUrl, const QStringList &paths)
{
    auto *loader = new StartupResourceLoader(this);
    connect(loader, &StartupResourceLoader::failed, this, &FontManager::failed);
    connect(loader, &StartupResourceLoader::ready, this, &FontManager::applyDefaultFont);
    loader->load(baseUrl, paths, 120000, [](int, const QByteArray &data) {
        return QFontDatabase::addApplicationFontFromData(data) >= 0;
    });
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
