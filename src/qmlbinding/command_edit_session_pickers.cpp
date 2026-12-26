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

// The windows the editor of a command opens to choose a value: an entry of
// the database, a cell of a map, a tile, the guide
#include "command_edit_session.h"
#include "model/autotile.h"
#include "model/map_document.h"
#include "model/map_tools.h"
#include "model/project_data.h"
#include "qml_host.h"
#include "qmlbinding/help.h"
#include "qmlbinding/location_picker.h"
#include "qmlbinding/pickers.h"

#include <QQuickItem>
#include <QQuickWindow>
#include <QRect>
#include <QScopeGuard>
#include <algorithm>
#include <limits>
#include <optional>

namespace {

/** A tile to choose: its place in the chipset (0-143), or its ID in the map (id) */
struct TileChoice {
	int map = 0;
	/** 0 lower, 1 upper */
	int layer = 0;
	int tile = 0;
	bool id = false;
	/** The chipset, 0: the one of the map */
	int chipset = 0;
};

/**
 * Select Tile on a chipset, or the one of the map: the 144 tiles a
 * substitution numbers, the lower ones after the autotiles of the palette;
 * or the whole palette, by the IDs of the tiles in the map
 */
std::optional<int> pickInChipset(QWindow* over, ProjectData& project, const TileChoice& request) {
	int chipset = request.chipset;
	if (chipset <= 0) {
		auto* picker = new LocationPicker(project);
		const auto cleanup = qScopeGuard([picker] { picker->deleteLater(); });
		if (!picker->showMap(request.map) || !picker->document() || !picker->document()->hasMap()) {
			return std::nullopt;
		}
		chipset = picker->document()->map().chipset_id;
	}
	const bool lower = request.layer == 0;
	const QList<int> palette = MapTools::paletteTiles(lower);
	const int first = lower && !request.id ? static_cast<int>(palette.size()) - 144 : 0;
	int place = request.tile;
	if (request.id) {
		// the terrain of the tile: the upper ones start at 162
		const bool known = place >= 0 && place <= std::numeric_limits<short>::max();
		place = known ? Autotile::translate(static_cast<short>(place)) - (lower ? 0 : 162) : -1;
	}
	QVariantList tiles;
	for (qsizetype i = first; i < palette.size(); ++i) {
		tiles.append(palette[i]);
	}
	QRect chosen;
	const QRect current = place >= 0 && place < tiles.size() ? QRect(place % 6, place / 6, 1, 1) : QRect();
	const int result = QmlHost::exec(QStringLiteral("ChipSelectorWindow"), over, {
		{QStringLiteral("chipsetId"), chipset},
		{QStringLiteral("tiles"), tiles},
		{QStringLiteral("maxWidth"), 1},
		{QStringLiteral("maxHeight"), 1},
		{QStringLiteral("selection"), current},
	}, [&chosen](QQuickWindow* window) {
		chosen = window->property("selection").toRect();
	});
	if (result != 1 || chosen.isEmpty()) {
		return std::nullopt;
	}
	const int at = chosen.y() * 6 + chosen.x();
	return request.id ? palette[first + at] : at;
}

} // namespace

QVariant CommandEditSession::pickEntry(const QString& list, int id, bool none, QQuickItem* from) {
	if (!m_project) {
		return {};
	}
	Pickers::EntryRequest request;
	request.list = list;
	request.id = id;
	request.none = none;
	const auto chosen = Pickers::pickEntry(from, *m_project, request);
	// the names and the size of the list may have changed in the picker
	m_database.notifyChanged(QString());
	return chosen ? QVariant(*chosen) : QVariant();
}

QVariant CommandEditSession::pickLocation(int map, int x, int y, int direction, QQuickItem* from) {
	if (!m_project) {
		return {};
	}
	// map 0: a cell of the map of the event
	const bool fixed = map <= 0;
	if (fixed && eventMap() <= 0) {
		return {};
	}
	// RPG Maker's Select Location: the maps, the cell clicked, the facing
	Pickers::LocationRequest request;
	request.current = {fixed ? eventMap() : map, x, y, std::max(0, direction)};
	request.facing = direction >= 0;
	request.fixedMap = fixed;
	const auto chosen = Pickers::pickLocation(Pickers::windowOf(from), request);
	if (!chosen) {
		return {};
	}
	return QVariantMap{{QStringLiteral("map"), chosen->map}, {QStringLiteral("x"), chosen->x}, {QStringLiteral("y"), chosen->y},
		{QStringLiteral("direction"), request.facing ? chosen->direction : -1}};
}

QVariant CommandEditSession::pickTile(int layer, int tile, QQuickItem* from, bool id, int chipset) {
	if (!m_project || (eventMap() <= 0 && chipset <= 0)) {
		return {};
	}
	const auto chosen = pickInChipset(Pickers::windowOf(from), *m_project, {eventMap(), layer, tile, id, chipset});
	return chosen ? QVariant(*chosen) : QVariant();
}

void CommandEditSession::help(QQuickItem* from) {
	QmlHost::help(Pickers::windowOf(from), Help::commandTopic(m_command.code));
}
