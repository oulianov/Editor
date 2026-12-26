/*
 * This file is part of EasyRPG Editor.
 *
 * EasyRPG Editor is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * EasyRPG Editor is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with EasyRPG Editor. If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#include <QList>
#include <QRectF>
#include <QString>
#include <optional>
#include <utility>

class QAbstractItemModel;
class QQuickItem;
class QQuickWindow;

/**
 * The items of a window for the commands of the scripts: found by name, what
 * they are, what they show and where.
 */
namespace QuickItems {
	/*
	 * Finding
	 */

	/** Every item of a tree, the hidden ones too, item first */
	QList<QQuickItem*> tree(QQuickItem* item);
	/** The pop-ups shown in windows of their own (Popup.Window: menus, the codes of a message...) over a window, the last opened first */
	QList<QQuickWindow*> popupWindows(const QQuickWindow* window);
	/** The items of a window and of the pop-up windows shown over it */
	QList<QQuickItem*> all(QQuickWindow* window);
	/** The same, those of the pop-up windows first */
	QList<QQuickItem*> popupsFirst(QQuickWindow* window);
	/** The same, those of the pop-ups shown (a window of their own: a menu...; a dialog drawn in the window) first */
	QList<QQuickItem*> searchOrder(QQuickWindow* window);
	/** The item with an objectName, the one shown when several have it; null for none */
	QQuickItem* named(const QList<QQuickItem*>& items, const QString& name);
	/** The item of a window with an objectName, else the button with this text ("..." may be left out) */
	QQuickItem* find(QQuickWindow* window, const QString& name);
	/** The pop-up or menu shown (drawn in the window, or in one of its own); null for none */
	QQuickItem* shownPopup(QQuickWindow* window);

	/*
	 * Kinds
	 */

	/** A view of rows (ListView, GridView...) */
	bool isItemView(const QQuickItem* item);
	bool isButton(const QQuickItem* item);
	/** A control of Qt Quick Controls, not one of their inner parts the style makes */
	bool isControl(const QQuickItem* item);

	/*
	 * Texts
	 */

	/** The text of a button as written: "&OK" is "OK" */
	QString buttonText(const QQuickItem* item);
	/** The text an item shows (a field, a list, the tabs of a bar...) */
	QString shownText(QQuickItem* item);
	/** A name for messages: its name, else the closest named item around it */
	QString describe(const QQuickItem* item);
	QString rectText(const QRectF& rect);

	/*
	 * Places, in the scene
	 */

	/** The middle of an item */
	QPointF center(const QQuickItem* item);
	QRectF sceneRect(const QQuickItem* item);

	/*
	 * Parts
	 */

	/** The child of a bar (its tab, its button) at an index; null for none */
	QQuickItem* itemAt(QQuickItem* bar, int index);
	/** The row of a model showing exactly text, else the first one containing it (-1: none) */
	int findRow(const QAbstractItemModel* model, const QString& text);
}
