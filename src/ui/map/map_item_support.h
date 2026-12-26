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
#include <QMatrix4x4>
#include <QMetaObject>
#include <QQuickItem>
#include <cmath>
#include <functional>

/** What the items of the map view share (its layers, events, panorama and overlay) */
namespace MapItemSupport {

/** Core's, when there are no tiles to take it from */
inline constexpr int DefaultTileSize = 16;

/**
 * Calls moved when a parent of the item moves or is resized (a Flickable
 * scrolled): it moves the part in sight, and the item on the pixels of the
 * screen. connections: those of the last call, replaced.
 */
inline void watchViewport(QQuickItem* item, QList<QMetaObject::Connection>& connections, const std::function<void()>& moved)
{
	for (const auto& connection : connections)
		QObject::disconnect(connection);
	connections.clear();
	for (QQuickItem* parent = item->parentItem(); parent; parent = parent->parentItem())
		for (auto signal : {&QQuickItem::xChanged, &QQuickItem::yChanged, &QQuickItem::widthChanged, &QQuickItem::heightChanged})
			connections << QObject::connect(parent, signal, item, moved);
}

/** The scale, with the top-left corner of the item on a pixel of the screen */
inline QMatrix4x4 snappedOrigin(const QQuickItem* item, qreal dpr, qreal scale)
{
	const QPointF origin = item->mapToScene(QPointF(0, 0));
	QMatrix4x4 matrix;
	matrix.translate(static_cast<float>(std::round(origin.x() * dpr) / dpr - origin.x()),
		static_cast<float>(std::round(origin.y() * dpr) / dpr - origin.y()));
	matrix.scale(static_cast<float>(scale));
	return matrix;
}

}
