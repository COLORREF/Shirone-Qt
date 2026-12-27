#pragma once
#include "Style.h"
#include <QByteArray>

namespace Markdown
{
    QByteArray themedDiagram(QByteArray svg, const Style &style);
}
