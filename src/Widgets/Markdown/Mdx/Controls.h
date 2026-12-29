#pragma once

#include "Atom.h"

namespace Markdown::Mdx
{
    Atom *createControl(const QString &kind, const QJsonObject &props, const QString &text, QWidget *parent);
} // namespace Markdown::Mdx
