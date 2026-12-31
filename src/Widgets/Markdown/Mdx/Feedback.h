#pragma once

#include "Atom.h"

namespace Markdown::Mdx
{
    Atom *createFeedback(const QString &kind, const QJsonObject &node, QWidget *parent);
} // namespace Markdown::Mdx
