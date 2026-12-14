//
// Created by TX on 2026/6/25.
//

#include "Core/Defs.h"
#include "Palette.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonObject>
#include <QJsonParseError>
#include <QMetaEnum>

#include "Core/Theme/ThemeModeController.h"
#include "Core/ResourcePath.h"

// ─────────────────────────────────────────────
// 构造：加载 Default 方案 → 连接主题信号
// ─────────────────────────────────────────────
Palette::Palette(QObject *parent) :
    QObject(parent)
{
    _groupTheme = {ColorGroups::Default, ThemeModeController::controller().appTheme()};
    loadSchemes();

    connect(&ThemeModeController::controller(), &ThemeModeController::appThemeChange, this,
            &Palette::onAppThemeChanged);
}

Palette &Palette::instance()
{
    static auto *p = new Palette(qApp);
    return *p;
}

// ─────────────────────────────────────────────
// 颜色查询
// ─────────────────────────────────────────────
QColor Palette::color(const ColorRole role) const
{
    return _schemes[_groupTheme][role];
}

QColor Palette::color(const ColorRole role, const Theme theme) const
{
    return _schemes[{_groupTheme.first, theme}][role];
}

QColor Palette::operator[](const ColorRole role) const
{
    return _schemes[_groupTheme][role];
}

// ─────────────────────────────────────────────
// 设置配色组
// ─────────────────────────────────────────────
void Palette::setColorGroups(const ColorGroups group, const int hue)
{
    _groupTheme = {group, ThemeModeController::controller().appTheme()};
    if (group == ColorGroups::Custom)
        generateCustomScheme(hue);
    emit appColorChange();
}

void Palette::setCustomColor(const int hue)
{
    if (_groupTheme.first != ColorGroups::Custom)
        return;
    generateCustomScheme(hue);
    emit appColorChange();
}

// ─────────────────────────────────────────────
// 主题切换（Light ↔ Dark）
// ─────────────────────────────────────────────
void Palette::onAppThemeChanged(const Theme theme)
{
    _groupTheme.second = theme;
    emit appColorChange();
}

void Palette::loadSchemes()
{
    QFile config(ResourcePath::Local::ColorProfile);
    QFile table(ResourcePath::Local::ShironeSchemes);
    if (!config.open(QIODevice::ReadOnly) || !table.open(QIODevice::ReadOnly))
        qFatal("Palette: cannot open color resources");
    const auto root = QJsonDocument::fromJson(config.readAll()).object();
    _hueSchemes = QJsonDocument::fromJson(table.readAll()).object()["schemes"].toArray();
    _aliases = root["aliases"].toObject();
    _fixedColors = root["fixedColors"].toObject();
    if (_hueSchemes.size() != UiMetrics::ThemeColors::HueCount)
        qFatal("Palette: expected %d hue entries", UiMetrics::ThemeColors::HueCount);
    _defaultHue = root["defaultHue"].toInt();
    for (const Theme theme: {Theme::Light, Theme::Dark})
        _schemes[{ColorGroups::Default, theme}] = resolveColors(_defaultHue, theme);
}

QColor Palette::primaryForHue(int hue) const
{
    const auto mode = _groupTheme.second == Theme::Light ? "light" : "dark";
    return parseColorFromJsonStr(_hueSchemes.at(hue).toObject()[mode].toObject()["primary"].toString());
}

void Palette::generateCustomScheme(int hue)
{
    _hue = hue;
    for (const Theme theme: {Theme::Light, Theme::Dark})
        _schemes[{ColorGroups::Custom, theme}] = resolveColors(hue, theme);
}

Palette::ColorsHash Palette::resolveColors(int hue, Theme theme) const
{
    const QString mode = theme == Theme::Light ? "light" : "dark";
    const auto material = _hueSchemes
                              .at((hue % UiMetrics::ThemeColors::HueCount + UiMetrics::ThemeColors::HueCount) %
                                  UiMetrics::ThemeColors::HueCount)
                              .toObject()[mode]
                              .toObject();
    ColorsHash colors;
    const auto meta = QMetaEnum::fromType<ColorRole>();
    for (int i = 0; i < static_cast<int>(ColorRole::Last); ++i)
    {
        const QString name = QString::fromLatin1(meta.valueToKey(i));
        QString source = name;
        source[0] = source[0].toLower();
        if (_aliases.contains(name))
            source = _aliases[name].toObject()[mode].toString();
        const QString value =
            _fixedColors.contains(name) ? _fixedColors[name].toObject()[mode].toString() : material[source].toString();
        if (value.isEmpty())
            qFatal("Palette: unregistered role %s", qPrintable(name));
        colors[static_cast<ColorRole>(i)] = parseColorFromJsonStr(value);
    }
    return colors;
}

QColor Palette::parseColorFromJsonStr(const QString &raw)
{
    if (raw.startsWith('#'))
    {
        const QString hex = raw.mid(1);
        bool ok = false;
        const int r = hex.mid(0, 2).toInt(&ok, 16);
        const int g = hex.mid(2, 2).toInt(&ok, 16);
        const int b = hex.mid(4, 2).toInt(&ok, 16);

        if (hex.length() == 8)
        {
            const int a = hex.mid(6, 2).toInt(&ok, 16);
            return {r, g, b, a};
        }
        return {r, g, b};
    }

    qWarning() << "Palette: Unrecognized value format:" << raw;
    return {};
}
