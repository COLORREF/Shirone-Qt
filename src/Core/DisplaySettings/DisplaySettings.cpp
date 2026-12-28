#include "DisplaySettings.h"
#include "Core/Paltette/Palette.h"

DisplaySettings &DisplaySettings::instance()
{
    static DisplaySettings settings;
    return settings;
}

void DisplaySettings::initialize(const Home::DisplayOptions &defaults)
{
    if (_initialized)
        return;
    _initialized = true;
    _defaults = defaults;
    if (!Palette::instance().styles().contains(_defaults.style))
        _defaults.style = "tonalSpot";
    if (_defaults.spec != "2021")
        _defaults.spec = "2025";
    static const QStringList textures{"none", "starlight", "cyber-dots", "topography", "geometric", "sakura"};
    if (!textures.contains(_defaults.texture))
        _defaults.texture = "none";
    apply(_defaults);
}

void DisplaySettings::apply(const Home::DisplayOptions &options)
{
    if (_options == options)
        return;
    const auto old = _options;
    _options = options;
    if (old.hue != options.hue || old.style != options.style || old.spec != options.spec)
        Palette::instance().setScheme(options.hue, options.style, options.spec);
    if (old.banner != options.banner)
        emit bannerChanged(options.banner);
    if (old.grid != options.grid)
        emit gridChanged(options.grid);
    if (old.reduceMotion != options.reduceMotion)
        emit motionChanged(options.reduceMotion);
    if (old.texture != options.texture || old.textureOpacity != options.textureOpacity ||
        old.textureScale != options.textureScale)
        emit textureChanged();
    emit changed();
}
