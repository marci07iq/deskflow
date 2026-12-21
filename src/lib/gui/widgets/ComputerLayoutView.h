/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "gui/config/ComputerLayout.h"

#include <QGraphicsView>

class ComputerList;
class Computer;

//! Shows the monitors of every computer, and lets the user arrange them
/*!
The monitors of one computer keep the arrangement they have on that computer,
so they are always moved together.
*/
class ComputerLayoutView : public QGraphicsView
{
  Q_OBJECT

public:
  explicit ComputerLayoutView(QWidget *parent = nullptr);
  ~ComputerLayoutView() override;

  //! Set the computers to edit. They must outlive the view, or be replaced.
  void setComputers(ComputerList *computers);

  //! Show the current state of the computers
  void refresh();

  //! Select the computer with the given name
  void select(const QString &name);

  //! Test if the selected computer can be removed, which is never the case for the server
  bool canRemoveSelected() const;
  bool hasSelection() const;
  void removeSelected();
  void editSelected();

Q_SIGNALS:
  //! Emitted after the user changed any of the computers
  void computersChanged();
  void selectionChanged();

protected:
  void resizeEvent(QResizeEvent *event) override;
  void showEvent(QShowEvent *event) override;
  void keyPressEvent(QKeyEvent *event) override;
  void mouseDoubleClickEvent(QMouseEvent *event) override;
  void mouseReleaseEvent(QMouseEvent *event) override;

private:
  class Item;

  Item *selectedItem() const;

  //! Get the monitors of every other computer, where they are shown
  deskflow::gui::layout::Monitors otherMonitors(const Item *item) const;

  void finishMove();
  void fitToView();

  ComputerList *m_computers = nullptr;
};
