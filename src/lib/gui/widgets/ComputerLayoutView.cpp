/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ComputerLayoutView.h"

#include "dialogs/ComputerSettingsDialog.h"
#include "gui/config/ComputerList.h"

#include <QCursor>
#include <QGraphicsItem>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QStyleOptionGraphicsItem>

#include <algorithm>

using namespace deskflow::gui;

namespace {

// distances in pixels of the widget
const int s_snapDistance = 12;
const int s_spacing = 2;
const int s_textMargin = 6;

} // namespace

//! All monitors of one computer. The scene uses the pixels of the shared plane.
class ComputerLayoutView::Item : public QGraphicsItem
{
public:
  Item(ComputerLayoutView *view, const Computer &computer, int index)
      : m_view{view},
        m_index{index},
        m_name{computer.name()},
        m_monitors{computer.monitors()},
        m_isServer{computer.isServer()},
        m_hasKnownMonitors{computer.hasKnownMonitors()}
  {
    setPos(computer.position());
    setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
    setCursor(Qt::SizeAllCursor);

    auto text = ComputerLayoutView::tr("<center>Computer: <b>%1</b></center><br>Double click to edit settings")
                    .arg(m_name.toHtmlEscaped());
    if (!m_hasKnownMonitors) {
      text += ComputerLayoutView::tr("<br>The actual monitors are shown once it has connected");
    }
    setToolTip(text);
  }

  int index() const
  {
    return m_index;
  }

  const QString &name() const
  {
    return m_name;
  }

  bool isServer() const
  {
    return m_isServer;
  }

  layout::Monitors monitors() const
  {
    return layout::translated(m_monitors, pos().toPoint());
  }

  QRectF boundingRect() const override
  {
    return layout::boundingRect(m_monitors);
  }

  QPainterPath shape() const override
  {
    QPainterPath path;
    for (const auto &rect : m_monitors) {
      path.addRect(rect);
    }
    return path;
  }

  void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *) override
  {
    const auto scale = option->levelOfDetailFromTransform(painter->worldTransform());
    const auto &palette = m_view->palette();
    const auto highlight = palette.color(QPalette::Highlight);

    auto fill = palette.color(QPalette::Button);
    if (m_isServer) {
      fill = QColor::fromRgbF(
          (fill.redF() * 3 + highlight.redF()) / 4, (fill.greenF() * 3 + highlight.greenF()) / 4,
          (fill.blueF() * 3 + highlight.blueF()) / 4
      );
    }

    QPen pen(isSelected() ? highlight : palette.color(QPalette::Mid), isSelected() ? 3 : 1);
    pen.setCosmetic(true);
    if (!m_hasKnownMonitors) {
      pen.setStyle(Qt::DashLine);
    }

    painter->setRenderHint(QPainter::Antialiasing);
    const auto spacing = s_spacing / scale;
    for (const auto &rect : m_monitors) {
      painter->setPen(pen);
      painter->setBrush(fill);
      painter->drawRoundedRect(QRectF(rect).adjusted(spacing, spacing, -spacing, -spacing), 4 / scale, 4 / scale);
    }

    // the name goes on the monitor with the most space for it
    const auto largest = *std::ranges::max_element(m_monitors, {}, [](const auto &rect) {
      return qint64{rect.width()} * rect.height();
    });
    const auto area = painter->worldTransform()
                          .mapRect(QRectF(largest))
                          .adjusted(s_textMargin, s_textMargin, -s_textMargin, -s_textMargin);
    painter->save();
    painter->resetTransform();
    painter->setFont(m_view->font());
    painter->setPen(palette.color(QPalette::ButtonText));
    // the device pixel ratio is part of the transform, so undo it for the font
    const auto ratio = painter->device()->devicePixelRatioF();
    painter->scale(ratio, ratio);
    const QRectF textArea(area.topLeft() / ratio, area.size() / ratio);
    const auto text = QFontMetricsF(m_view->font()).elidedText(m_name, Qt::ElideMiddle, textArea.width());
    painter->drawText(textArea, Qt::AlignCenter, text);
    painter->restore();
  }

protected:
  QVariant itemChange(GraphicsItemChange change, const QVariant &value) override
  {
    if (change == ItemPositionChange && scene() != nullptr && m_view->scene()->mouseGrabberItem() == this) {
      const auto position = value.toPointF().toPoint();
      const auto distance = qRound(s_snapDistance / m_view->transform().m11());
      return QPointF(
          position + layout::snapOffset(layout::translated(m_monitors, position), m_view->otherMonitors(this), distance)
      );
    }
    return QGraphicsItem::itemChange(change, value);
  }

private:
  ComputerLayoutView *m_view;
  int m_index;
  QString m_name;
  layout::Monitors m_monitors;
  bool m_isServer;
  bool m_hasKnownMonitors;
};

ComputerLayoutView::ComputerLayoutView(QWidget *parent) : QGraphicsView(parent)
{
  setScene(new QGraphicsScene(this));
  setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  setDragMode(NoDrag);
  connect(scene(), &QGraphicsScene::selectionChanged, this, &ComputerLayoutView::selectionChanged);
}

ComputerLayoutView::~ComputerLayoutView()
{
  // the scene is deleted after this object and deselects its items then
  scene()->disconnect(this);
}

void ComputerLayoutView::setComputers(ComputerList *computers)
{
  m_computers = computers;
  refresh();
}

void ComputerLayoutView::refresh()
{
  const auto *selected = selectedItem();
  const auto name = selected ? selected->name() : QString();

  scene()->clear();
  if (m_computers) {
    for (int i = 0; i < m_computers->size(); ++i) {
      scene()->addItem(new Item(this, m_computers->at(i), i));
    }
  }
  select(name);
  fitToView();
  Q_EMIT selectionChanged();
}

void ComputerLayoutView::select(const QString &name)
{
  const auto items = scene()->items();
  for (auto *item : items) {
    item->setSelected(!name.isEmpty() && static_cast<Item *>(item)->name() == name);
  }
}

ComputerLayoutView::Item *ComputerLayoutView::selectedItem() const
{
  const auto items = scene()->selectedItems();
  return items.isEmpty() ? nullptr : static_cast<Item *>(items.first());
}

bool ComputerLayoutView::hasSelection() const
{
  return selectedItem() != nullptr;
}

bool ComputerLayoutView::canRemoveSelected() const
{
  const auto *item = selectedItem();
  return item && !item->isServer();
}

void ComputerLayoutView::removeSelected()
{
  if (!canRemoveSelected()) {
    return;
  }
  m_computers->removeAt(selectedItem()->index());
  scene()->clearSelection();
  refresh();
  Q_EMIT computersChanged();
}

void ComputerLayoutView::editSelected()
{
  const auto *item = selectedItem();
  if (!item) {
    return;
  }

  auto &computer = (*m_computers)[item->index()];
  if (ComputerSettingsDialog dialog(this, &computer, m_computers); dialog.exec() != QDialog::Accepted) {
    return;
  }
  const auto name = computer.name();
  refresh();
  select(name);
  Q_EMIT computersChanged();
}

layout::Monitors ComputerLayoutView::otherMonitors(const Item *item) const
{
  layout::Monitors monitors;
  const auto items = scene()->items();
  for (const auto *other : items) {
    if (other != item) {
      monitors += static_cast<const Item *>(other)->monitors();
    }
  }
  return monitors;
}

void ComputerLayoutView::finishMove()
{
  bool hasMoved = false;
  const auto items = scene()->items();
  for (auto *graphicsItem : items) {
    auto *item = static_cast<Item *>(graphicsItem);
    auto &computer = (*m_computers)[item->index()];
    if (item->pos().toPoint() == computer.position()) {
      continue;
    }
    item->setPos(item->pos().toPoint() + layout::separationOffset(item->monitors(), otherMonitors(item)));
    computer.setPosition(item->pos().toPoint());
    hasMoved = true;
  }

  if (hasMoved) {
    m_computers->alignToServer();
    refresh();
    Q_EMIT computersChanged();
  }
}

void ComputerLayoutView::fitToView()
{
  layout::Monitors monitors;
  QSize largest;
  const auto items = scene()->items();
  for (const auto *item : items) {
    const auto own = static_cast<const Item *>(item)->monitors();
    largest = largest.expandedTo(layout::boundingRect(own).size());
    monitors += own;
  }
  if (monitors.isEmpty()) {
    return;
  }

  // leave enough space to move any computer to any side
  const auto margin = largest / 2;
  const auto rect =
      layout::boundingRect(monitors).adjusted(-margin.width(), -margin.height(), margin.width(), margin.height());
  setSceneRect(rect);
  fitInView(rect, Qt::KeepAspectRatio);
}

void ComputerLayoutView::resizeEvent(QResizeEvent *event)
{
  QGraphicsView::resizeEvent(event);
  fitToView();
}

void ComputerLayoutView::showEvent(QShowEvent *event)
{
  QGraphicsView::showEvent(event);
  fitToView();
}

void ComputerLayoutView::keyPressEvent(QKeyEvent *event)
{
  if (event->key() == Qt::Key_Delete && canRemoveSelected()) {
    removeSelected();
  } else {
    QGraphicsView::keyPressEvent(event);
  }
}

void ComputerLayoutView::mouseDoubleClickEvent(QMouseEvent *event)
{
  // not passed on, the item would wait for a release that goes to the dialog
  if (event->button() == Qt::LeftButton && itemAt(event->position().toPoint()) != nullptr) {
    editSelected();
  }
}

void ComputerLayoutView::mouseReleaseEvent(QMouseEvent *event)
{
  QGraphicsView::mouseReleaseEvent(event);
  if (event->button() == Qt::LeftButton) {
    finishMove();
  }
}
