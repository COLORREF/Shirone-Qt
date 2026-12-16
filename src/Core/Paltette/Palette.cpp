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
    else
    {
        _style = _styles.indexOf("tonalSpot");
        _spec = _specs.indexOf("2025");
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

void Palette::loadSchemes()
{
    QFile config(ResourcePath::Local::ColorProfile);
    QFile table(ResourcePath::Local::ShironeSchemes);
    QFile rgb(ResourcePath::Local::SchemeRgb);
    if (!config.open(QIODevice::ReadOnly) || !table.open(QIODevice::ReadOnly) || !rgb.open(QIODevice::ReadOnly))
        qFatal("Palette: cannot open color resources");
    const auto root = QJsonDocument::fromJson(config.readAll()).object();
    const auto index = QJsonDocument::fromJson(table.readAll()).object();
    _styles = index["styles"].toVariant().toStringList();
    _specs = index["specs"].toVariant().toStringList();
    _roles = index["roles"].toVariant().toStringList();
    _spec = _specs.indexOf("2025");
    _rgb = rgb.readAll();
    _aliases = root["aliases"].toObject();
    _fixedColors = root["fixedColors"].toObject();
    if (_spec < 0 || _rgb.isEmpty() ||
        _rgb.size() != _styles.size() * _specs.size() * UiMetrics::ThemeColors::HueCount * 2 * _roles.size() * 3)
        qFatal("Palette: invalid RGB table");
    _defaultHue = root["defaultHue"].toInt();
    for (const Theme theme: {Theme::Light, Theme::Dark})
        _schemes[{ColorGroups::Default, theme}] = resolveColors(_defaultHue, theme);
}

QColor Palette::primaryForHue(int hue) const
{
    return material(_style, hue, _groupTheme.second, _roles.indexOf("primary"));
}

void Palette::setScheme(int hue, const QString &style, const QString &spec)
{
    _style = qMax(0, int(_styles.indexOf(style)));
    _spec = _specs.indexOf(spec == "2021" ? "2021" : "2025");
    setColorGroups(ColorGroups::Custom, hue);
}

QColor Palette::preview(const QString &style, ColorRole role) const
{
    const int index = _styles.indexOf(style);
    QString key = QString::fromLatin1(QMetaEnum::fromType<ColorRole>().valueToKey(int(role)));
    key[0] = key[0].toLower();
    const int slot = _roles.indexOf(key);
    return index >= 0 && slot >= 0 ? material(index, hue(), _groupTheme.second, slot) : color(role);
}

// 与 export-schemes.mjs 的遍历顺序一致，每个角色直接读取三个 RGB 字节。
QColor Palette::material(int style, int hue, Theme theme, int role) const
{
    constexpr int count = UiMetrics::ThemeColors::HueCount;
    const auto scheme = (style * _specs.size() + _spec) * count + (hue % count + count) % count;
    const auto offset = ((scheme * 2 + int(theme == Theme::Dark)) * _roles.size() + role) * 3;
    const auto *rgb = reinterpret_cast<const uchar *>(_rgb.constData() + offset);
    return QColor(rgb[0], rgb[1], rgb[2]);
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
        QString source = name;
        source[0] = source[0].toLower();
        if (_aliases.contains(name))
            source = _aliases[name].toObject()[mode].toString();
        const auto role = static_cast<ColorRole>(i);
        if (_fixedColors.contains(name))
            colors[role] = parseColorFromJsonStr(_fixedColors[name].toObject()[mode].toString());
        else
        {
            const int index = _roles.indexOf(source);
            if (index < 0)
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
