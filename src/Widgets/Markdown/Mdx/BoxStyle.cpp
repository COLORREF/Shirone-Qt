#include "BoxStyle.h"
#include <QHash>

namespace Markdown::Mdx
{
    using namespace Metrics;

    namespace
    {
        // 参考项目使用的间距、字号和颜色令牌。未知类不改变布局。
        struct Length
        {
            qreal BoxStyle::*field;
            qreal rem;
        };
        const QHash<QString, Length> lengths{
            {"p-4", {&BoxStyle::inset, 1}},          {"p-5", {&BoxStyle::inset, 1.25}},
            {"!p-5", {&BoxStyle::inset, 1.25}},      {"p-6", {&BoxStyle::inset, 1.5}},
            {"gap-1.5", {&BoxStyle::gap, .375}},     {"gap-2", {&BoxStyle::gap, .5}},
            {"gap-3", {&BoxStyle::gap, .75}},        {"gap-4", {&BoxStyle::gap, 1}},
            {"w-6", {&BoxStyle::width, 1.5}},        {"h-6", {&BoxStyle::height, 1.5}},
            {"h-16", {&BoxStyle::height, 4}},        {"mb-1", {&BoxStyle::bottom, .25}},
            {"mb-2", {&BoxStyle::bottom, .5}},       {"mt-2", {&BoxStyle::top, .5}},
            {"rounded-lg", {&BoxStyle::radius, .5}}, {"rounded-xl", {&BoxStyle::radius, .75}},
            {"rounded-2xl", {&BoxStyle::radius, 1}}, {"rounded-full", {&BoxStyle::radius, 1}}};
        const QHash<QString, Color> fills{{"bg-[var(--surface-container-low)]", &Style::low},
                                          {"bg-[var(--surface-container)]", &Style::container},
                                          {"bg-[var(--surface-container-high)]", &Style::high},
                                          {"bg-[var(--primary)]", &Style::primary}};
        const QHash<QString, Color> inks{{"text-[var(--on-primary)]", &Style::onPrimary},
                                         {"text-[var(--primary)]", &Style::primary},
                                         {"text-[var(--on-surface)]", &Style::text},
                                         {"text-[var(--on-surface-variant)]", &Style::muted}};
    } // namespace

    BoxStyle::BoxStyle(const QJsonObject &node, const TypeStyle &inherited) :
        type(inherited)
    {
        const auto kind = node["kind"].toString();
        const auto props = node["props"].toObject();
        const auto classes = node["class"].toString().split(' ', Qt::SkipEmptyParts);
        row = classes.contains("flex") && !classes.contains("flex-col");
        collapseMargins = !classes.contains("flex") && !classes.contains("grid");
        wrap = classes.contains("flex-wrap");
        centered = classes.contains("justify-center");
        between = classes.contains("justify-between");
        border = classes.contains("border");
        columns = classes.contains("md:grid-cols-3") ? 3 : classes.contains("md:grid-cols-2") ? 2 : 1;
        type.center |= classes.contains("text-center") || centered;
        type.bold |= classes.contains("font-bold");

        if (kind == "Card")
        {
            elevated = props["variant"] == "elevated";
            outlined = props["variant"] == "outlined";
            border = outlined;
            background = elevated ? &Style::low : outlined ? &Style::baseSurface : &Style::highest;
            radius = 1;
            type.ink = &Style::text;
        }
        else if (kind == "AccentBar")
        {
            width = .25;
            height = props["size"] == "large" ? 1.5 : props["size"] == "small" ? 1 : 1.25;
            background = &Style::primary;
            radius = .375;
        }
        else if (kind == "Badge")
        {
            type = {&Style::onError, LabelSmall, 1, false, true};
            background = &Style::error;
            radius = 1;
            if (node["text"].toString().isEmpty() && props["content"].toString().isEmpty())
                width = height = .375;
            else
                height = 1;
        }
        else if (kind == "Divider")
            background = &Style::outline;

        for (const auto &token: classes)
        {
            if (auto it = lengths.constFind(token); it != lengths.cend())
                this->*(it->field) = it->rem;
            else if (const auto color = fills.value(token))
                background = color;
            else if (const auto ink = inks.value(token))
                type.ink = ink;
            else if (token == "my-4" || token == "my-6")
                top = bottom = token == "my-4" ? 1 : 1.5;
            else if (token == "text-xs")
            {
                type.size = CaptionSize;
                type.line = 1;
            }
            else if (token == "text-sm")
            {
                type.size = CodeSize;
                type.line = CodeLine;
            }
            else if (token == "text-lg")
            {
                type.size = 1.125;
                type.line = Line;
            }
        }
        if (kind == "p")
            top = bottom = type.size * ParagraphGap;
    }
} // namespace Markdown::Mdx
