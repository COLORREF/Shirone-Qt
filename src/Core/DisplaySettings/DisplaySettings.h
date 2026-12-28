#pragma once
#include "Core/Home/HomeTypes.h"

// 仅保留本次浏览的偏好。默认值来自已解析的静态配置，控件按需订阅对应变化。
class DisplaySettings final : public QObject
{
    Q_OBJECT
public:
    static DisplaySettings &instance();
    void initialize(const Home::DisplayOptions &defaults);
    [[nodiscard]] const Home::DisplayOptions &options() const
    {
        return _options;
    }
    [[nodiscard]] const Home::DisplayOptions &defaults() const
    {
        return _defaults;
    }
    [[nodiscard]] bool modified() const
    {
        return _options != _defaults;
    }
    void apply(const Home::DisplayOptions &options);
    void reset()
    {
        apply(_defaults);
    }

signals:
    void bannerChanged(bool banner);
    void gridChanged(bool grid);
    void motionChanged(bool reduced);
    void textureChanged();
    void changed();

private:
    Home::DisplayOptions _defaults, _options;
    bool _initialized = false;
};
