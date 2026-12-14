//
// Created by TX on 2026/6/25.
//

#ifndef SHIRONE_QT_PALETTE_H
#define SHIRONE_QT_PALETTE_H

#include <QColor>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>

#include "Core/Defs.h"

// Semantic colors resolved from Shirone HCT tables and JSON aliases.
class Palette final : public QObject
{
    Q_OBJECT

public:
    using ColorsHash = QHash<ColorRole, QColor>;
    using ColorGroup = QPair<ColorGroups, Theme>;

    explicit Palette(QObject *parent = nullptr);

    ~Palette() override = default;

    /// 全局单例
    static Palette &instance();

    /// 获取当前配色组下的颜色
    [[nodiscard]] QColor color(ColorRole role) const;

    /// 获取指定配色组 + 主题下的颜色
    [[nodiscard]] QColor color(ColorRole role, Theme theme) const;

    /// 等价于 color(ColorRole)
    [[nodiscard]] QColor operator[](ColorRole role) const;

    /// 当前配色组
    [[nodiscard]] ColorGroup groupTheme() const
    {
        return _groupTheme;
    }

    /**
     * @brief 设置使用的颜色组策略
     * @param group 将要设置的颜色组
     * @param hue  自定义色相（0~360°）
     *              - 仅当 group == ColorGroups::Custom 时 hue 参数生效
     */
    void setColorGroups(ColorGroups group, int hue = UiMetrics::ThemeColors::DefaultHue);

    /**
     * @brief 设置自定义色相
     * @param hue 色相角度（0~360°）
     *            - 仅当颜色组为 Custom 时函数生效
     *            - 采用 Shirone TonalSpot / 2025 的整数色相色表
     */
    void setCustomColor(int hue);

    [[nodiscard]] int hue() const { return _groupTheme.first == ColorGroups::Default ? _defaultHue : _hue; }

    // 在当前深浅模式下预览色相，不改变应用配色。
    [[nodiscard]] QColor primaryForHue(int hue) const;

signals:
    /// 主题切换、配色组变更或自定义色相更新后发射
    void appColorChange();

private slots:
    void onAppThemeChanged(Theme theme);

private:
    void loadSchemes();

    void generateCustomScheme(int hue);

    [[nodiscard]] ColorsHash resolveColors(int hue, Theme theme) const;

    static QColor parseColorFromJsonStr(const QString &raw);

    int _defaultHue = UiMetrics::ThemeColors::DefaultHue;
    int _hue = UiMetrics::ThemeColors::DefaultHue;
    ColorGroup _groupTheme;
    QHash<ColorGroup, ColorsHash> _schemes;
    QJsonArray _hueSchemes;
    QJsonObject _aliases, _fixedColors;
};
#endif
