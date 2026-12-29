#pragma once

#include "Atom.h"

namespace Markdown::Mdx
{
    Atom *createFeedback(const QString &kind, const QJsonObject &props, QWidget *parent);
} // namespace Markdown::Mdx
