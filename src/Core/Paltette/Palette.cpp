//
// Created by TX on 2026/6/25.
//

#include "Core/Defs.h"
#include "Palette.h"
#include "Internal/Schemes.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonObject>
#include <QJsonDocument>
#include <QMetaEnum>

#include "Core/Theme/ThemeModeController.h"
#include "Core/ResourcePath.h"

// ─────────────────────────────────────────────
// 构造：加载 Default 方案 → 连接主题信号
// ─────────────────────────────────────────────
Palette::Palette(QObject *parent) :
    QObject(parent),
    _rgb(PaletteInternal::generateSchemes())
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
    else
    {
        _style = PaletteInternal::Styles.indexOf("tonalSpot");
        _spec = PaletteInternal::Specs.indexOf("2025");
    }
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

const QStringList &Palette::styles() const
{
    return PaletteInternal::Styles;
}

QString Palette::style() const
{
    return styles()[_style];
}

QString Palette::spec() const
{
    return PaletteInternal::Specs[_spec];
}

void Palette::loadSchemes()
{
    QFile config(ResourcePath::Local::ColorProfile);
    if (!config.open(QIODevice::ReadOnly))
        qFatal("Palette: cannot open color profile");
    const auto root = QJsonDocument::fromJson(config.readAll()).object();
    _spec = PaletteInternal::Specs.indexOf("2025");
    _aliases = root["aliases"].toObject();
    _fixedColors = root["fixedColors"].toObject();
    _defaultHue = root["defaultHue"].toInt();
    for (const Theme theme: {Theme::Light, Theme::Dark})
        _schemes[{ColorGroups::Default, theme}] = resolveColors(_defaultHue, theme);
}

QColor Palette::primaryForHue(int hue) const
{
    return material(_style, hue, _groupTheme.second, int(ColorRole::Primary));
}

void Palette::setScheme(int hue, const QString &style, const QString &spec)
{
    _style = qMax(0, int(PaletteInternal::Styles.indexOf(style)));
    _spec = PaletteInternal::Specs.indexOf(spec == "2021" ? "2021" : "2025");
    setColorGroups(ColorGroups::Custom, hue);
}

QColor Palette::preview(const QString &style, ColorRole role) const
{
    const int index = PaletteInternal::Styles.indexOf(style);
    return index >= 0 && int(role) >= 0 && int(role) < PaletteInternal::RoleCount
               ? material(index, hue(), _groupTheme.second, int(role))
               : color(role);
}

QColor Palette::material(int style, int hue, Theme theme, int role) const
{
    return QColor::fromRgb(_rgb[PaletteInternal::offset(style, _spec, hue, theme) + role]);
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
    ColorsHash colors;
    const auto meta = QMetaEnum::fromType<ColorRole>();
    for (int i = 0; i < static_cast<int>(ColorRole::Last); ++i)
    {
        const QString name = QString::fromLatin1(meta.valueToKey(i));
        const auto role = static_cast<ColorRole>(i);
        if (_fixedColors.contains(name))
            colors[role] = parseColorFromJsonStr(_fixedColors[name].toObject()[mode].toString());
        else
        {
            int index = i;
            if (_aliases.contains(name))
            {
                QString source = _aliases[name].toObject()[mode].toString();
                source = source.left(1).toUpper() + source.mid(1);
                index = meta.keyToValue(source.toLatin1().constData());
            }
            if (index < 0 || index >= PaletteInternal::RoleCount)
                qFatal("Palette: unregistered role %s", qPrintable(name));
            colors[role] = material(_style, hue, theme, index);
        }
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
