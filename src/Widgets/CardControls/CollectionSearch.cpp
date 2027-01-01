#include "CollectionSearch.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QPainter>

CollectionSearch::CollectionSearch(QWidget *parent) : QLineEdit(parent)
{
    setPlaceholderText(tr("搜索"));
    setClearButtonEnabled(true);
    connect(&Palette::instance(), &Palette::appColorChange, this, &CollectionSearch::refresh);
}

void CollectionSearch::applyScale(int rem)
{
    if (_rem == rem)
        return;
    _rem = rem;
    setFont(UiFont::make(rem));
    setMaximumWidth(32 * rem);
    setFixedHeight(3 * rem);
    setTextMargins(3 * rem, 0, rem / 2, 0);
    refresh();
}

void CollectionSearch::refresh()
{
    const auto &colors = Palette::instance();
    setStyleSheet(QStringLiteral("QLineEdit {color:%1;background:transparent;border:1px solid %2;"
                                 "border-radius:%3px;} QLineEdit:focus {border:2px solid %4;}")
                      .arg(colors[ColorRole::OnSurface].name(), colors[ColorRole::Outline].name())
                      .arg(_rem / 2)
                      .arg(colors[ColorRole::Primary].name()));
}

void CollectionSearch::paintEvent(QPaintEvent *event)
{
    QLineEdit::paintEvent(event);
    QPainter painter(this);
    const int side = 3 * _rem / 2, inset = (height() - side) / 2;
    SvgIcon::paint(painter, SvgIcon::Kind::SearchRounded, QRect(inset, inset, side, side),
                   Palette::instance()[hasFocus() ? ColorRole::Primary : ColorRole::OnSurfaceVariant]);
}
