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

#include <QPoint>
#include <QPointer>
#include <QQuickWindow>
#include <QRect>
#include <QStringList>
#include <optional>
#include "automation_quick_commands.h"

class MapDocument;
class MapEditor;
class QQuickItem;

/**
 * The Qt Quick map canvas of a window (MapCanvas.qml, objectName mapView)
 * and its palette (Palette.qml, graphicsPalette), for the commands of the
 * scripts on them (automation_quick_map.cpp, automation_quick_palette.cpp):
 * the mouse on cells sent through the window system, delivered at once.
 */
class AutomationQuickMap
{
public:
	/** What the input commands keep between them */
	struct Pointer {
		/** Where it is, in which window */
		QPointer<QQuickWindow> window;
		QPointF position;
		/** The buttons held */
		Qt::MouseButtons buttons;
		/** The view when they were pressed */
		QPointF pressScroll;
	};
	static Pointer& pointer();

	explicit AutomationQuickMap(AutomationQuick& quick);

	/** The command that runs: its window, its failures */
	AutomationQuick& quick;

	/** Whether the window has a map; canvas(), editor() and document() are not null then */
	bool hasMap() const { return m_canvas && m_editor && m_doc; }
	QQuickItem* canvas() const { return m_canvas; }
	MapEditor* editor() const { return m_editor; }
	MapDocument* document() const { return m_doc; }
	/** What scrolls the canvas */
	QQuickItem* view() const;
	QPointF scroll() const;
	/** Null for none */
	QQuickItem* palette() const { return m_palette; }

	/** The middle of a cell of the map in the window; reveal: scrolled to it first */
	QPointF cellPoint(int x, int y, bool reveal) const;
	QPointF paletteCellPoint(int x, int y) const;

	void mouse(QEvent::Type type, const QPointF& position, Qt::MouseButton button, Qt::MouseButtons buttons,
		Qt::KeyboardModifiers modifiers = Qt::NoModifier);
	void click(const QPointF& position, Qt::MouseButton button, bool twice = false, Qt::KeyboardModifiers modifiers = Qt::NoModifier);
	/** Through every cell between two, as a hand would */
	void drag(const QPoint& from, const QPoint& to, Qt::MouseButton button, bool on_palette = false,
		Qt::KeyboardModifiers modifiers = Qt::NoModifier);
	/** The wheel turned over a point (a notch is 120); touchpad: by a device
	 *  Qt takes for a touchpad, as the wheel of XWayland (its relative pointer) */
	void wheel(const QPointF& at, int delta, Qt::KeyboardModifiers modifiers, bool touchpad);

	/** Fails unless shown is the "X Y W H" or "none" of the arguments from first on */
	bool expectRect(const QString& what, const QRect& shown, const QStringList& args, qsizetype first = 1);

	static QString rectText(const QRect& rect);
	/** "X Y W H" or "none" from the arguments */
	static std::optional<QRect> toRect(const QStringList& args, qsizetype first);

private:
	QQuickItem* m_canvas = nullptr;
	QQuickItem* m_palette = nullptr;
	MapEditor* m_editor = nullptr;
	MapDocument* m_doc = nullptr;
};
