#pragma once

#include "Atom.h"

namespace Markdown::Mdx
{
    Atom *createBlock(const QJsonObject &root, QWidget *parent);
} // namespace Markdown::Mdx
