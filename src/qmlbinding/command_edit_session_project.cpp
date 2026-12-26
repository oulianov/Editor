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

// What the editor of a command shows of the project: the entries of its
// lists, its maps and their events, the tiles, the music, the symbols
#include "command_edit_session.h"
#include "common/dbstring.h"
#include "model/exfont.h"
#include "defines.h"
#include "model/map_document.h"
#include "model/map_tools.h"
#include "model/project.h"
#include "model/project_data.h"
#include "qmlbinding/location_picker.h"
#include "qmlbinding/pickers.h"

#include <algorithm>
#include <lcf/reader_util.h>

namespace {

/** An ID and its name as the lists show them: "0012: Potion" */
template<class Name>
QString numbered(int id, const Name& name) {
	return QStringLiteral("%1: %2").arg(id, 4, 10, QChar(u'0')).arg(ToQString(name));
}

/** The entry of a database list by ID, "0012: Potion" */
template<class T>
QString entryText(const std::vector<T>& list, int id) {
	const T* entry = lcf::ReaderUtil::GetElement(list, id);
	return entry ? numbered(id, entry->name) : QString();
}

} // namespace

QVariantList CommandEditSession::maps() const {
	QVariantList maps;
	if (!m_project) {
		return maps;
	}
	for (const auto& map : m_project->treeMap().maps) {
		if (map.ID > 0) {
			maps.append(QVariantMap{{QStringLiteral("value"), map.ID},
				{QStringLiteral("text"), numbered(map.ID, map.name)}});
		}
	}
	return maps;
}

QVariantMap CommandEditSession::eventChoice(const lcf::rpg::Event& event) {
	const lcf::rpg::EventPage* page = event.pages.empty() ? nullptr : &event.pages.front();
	return {{QStringLiteral("value"), event.ID},
		{QStringLiteral("text"), numbered(event.ID, event.name)},
		{QStringLiteral("charset"), page ? ToQString(page->character_name) : QString()},
		{QStringLiteral("charsetIndex"), page ? page->character_index : 0},
		{QStringLiteral("facing"), page ? page->character_direction : 2},
		{QStringLiteral("frame"), page ? page->character_pattern : 1}};
}

QVariantList CommandEditSession::eventsOf(int mapId) const {
	if (mapId <= 0 || mapId == eventMap()) {
		return m_events;
	}
	if (const auto found = m_mapEvents.constFind(mapId); found != m_mapEvents.cend()) {
		return *found;
	}
	QVariantList list;
	if (m_project) {
		if (const auto map = m_project->project().loadMap(mapId)) {
			for (const auto& event : map->events) {
				list.append(eventChoice(event));
			}
		}
	}
	m_mapEvents.insert(mapId, list);
	return list;
}

QVariantList CommandEditSession::characterSets() const {
	// The keyboard pages depend on the game's encoding: EasyRPG Player shows the
	// language's own pages first, then letters and symbols. RPG Maker offers the first two.
	const QString encoding = m_project ? m_project->project().encoding().toLower() : QString();
	auto is = [&](std::initializer_list<const char*> codes) {
		return std::any_of(codes.begin(), codes.end(), [&](const char* code) { return encoding.contains(QLatin1String(code)); });
	};
	std::pair<const char*, const char*> pages = {QT_TRANSLATE_NOOP("EnterHeroNameWidget", "Letters"),
		QT_TRANSLATE_NOOP("EnterHeroNameWidget", "Symbols")};
	if (is({"932", "943"})) {
		pages = {QT_TRANSLATE_NOOP("EnterHeroNameWidget", "Hiragana"), QT_TRANSLATE_NOOP("EnterHeroNameWidget", "Katakana")};
	} else if (is({"949"})) {
		pages = {QT_TRANSLATE_NOOP("EnterHeroNameWidget", "Hangul 1"), QT_TRANSLATE_NOOP("EnterHeroNameWidget", "Hangul 2")};
	} else if (is({"936"})) {
		pages = {QT_TRANSLATE_NOOP("EnterHeroNameWidget", "Simplified Chinese 1"),
			QT_TRANSLATE_NOOP("EnterHeroNameWidget", "Simplified Chinese 2")};
	} else if (is({"950", "big5"})) {
		pages = {QT_TRANSLATE_NOOP("EnterHeroNameWidget", "Traditional Chinese 1"),
			QT_TRANSLATE_NOOP("EnterHeroNameWidget", "Traditional Chinese 2")};
	} else if (is({"1251", "5347"})) {
		pages = {QT_TRANSLATE_NOOP("EnterHeroNameWidget", "Cyrillic"), QT_TRANSLATE_NOOP("EnterHeroNameWidget", "Letters")};
	}
	return {
		QVariantMap{{QStringLiteral("value"), 0}, {QStringLiteral("text"), CommandSchemaView::label(CommandSchema::Label("EnterHeroNameWidget", pages.first))}},
		QVariantMap{{QStringLiteral("value"), 1}, {QStringLiteral("text"), CommandSchemaView::label(CommandSchema::Label("EnterHeroNameWidget", pages.second))}},
	};
}

QVariantList CommandEditSession::equipmentIds() const {
	QVariantList ids;
	if (m_project) {
		for (const auto& item : m_project->database().items) {
			if (item.type >= lcf::rpg::Item::Type_weapon && item.type <= lcf::rpg::Item::Type_accessory) {
				ids.append(item.ID);
			}
		}
	}
	return ids;
}

QString CommandEditSession::entryName(const QString& list, int id) const {
	if (!m_project) {
		return {};
	}
	const auto& db = m_project->database();
	if (list == QLatin1String("actors")) return entryText(db.actors, id);
	if (list == QLatin1String("switches")) return entryText(db.switches, id);
	if (list == QLatin1String("variables")) return entryText(db.variables, id);
	if (list == QLatin1String("items")) return entryText(db.items, id);
	if (list == QLatin1String("skills")) return entryText(db.skills, id);
	if (list == QLatin1String("states")) return entryText(db.states, id);
	if (list == QLatin1String("troops")) return entryText(db.troops, id);
	if (list == QLatin1String("terrains")) return entryText(db.terrains, id);
	if (list == QLatin1String("animations")) return entryText(db.animations, id);
	if (list == QLatin1String("chipsets")) return entryText(db.chipsets, id);
	if (list == QLatin1String("commonevents")) return entryText(db.commonevents, id);
	if (list == QLatin1String("classes")) return entryText(db.classes, id);
	if (list == QLatin1String("enemies")) return entryText(db.enemies, id);
	if (list == QLatin1String("battlecommands/commands")) return entryText(db.battlecommands.commands, id);
	if (list == QLatin1String("maniac_string_variables")) return entryText(db.maniac_string_variables, id);
	return {};
}

int CommandEditSession::eventMap() const {
	return m_mapId > 0 ? m_mapId : Pickers::openMapId();
}

QVariantMap CommandEditSession::tileGraphic(int layer, int tile) const {
	const int map = eventMap();
	if (!m_project || map <= 0 || tile < 0 || tile >= 144) {
		return {};
	}
	if (map != m_chipsetMap) {
		// the open map as edited, else as saved
		m_chipsetMap = map;
		m_chipset = 0;
		if (MapDocument* open = ::LocationPicker::openDocument(); open && open->id() == map && open->hasMap()) {
			m_chipset = open->map().chipset_id;
		} else if (auto loaded = m_project->project().loadMap(map)) {
			m_chipset = loaded->chipset_id;
		}
	}
	// the 144 tiles of the substitution: the lower ones after the autotiles
	const QList<int> palette = MapTools::paletteTiles(layer == 0);
	const qsizetype first = layer == 0 ? palette.size() - 144 : 0;
	if (m_chipset <= 0 || first < 0 || first + tile >= palette.size()) {
		return {};
	}
	return {{QStringLiteral("chipset"), m_chipset}, {QStringLiteral("tile"), palette[first + tile]}};
}

QVariantMap CommandEditSession::mapMusic() const {
	if (!m_project) {
		return {};
	}
	// a map inherits the music of its parent (music_type 0), 2: its own
	const auto& maps = m_project->treeMap().maps;
	int id = eventMap();
	for (int depth = 0; id > 0 && depth < 100; ++depth) {
		const auto found = std::find_if(maps.begin(), maps.end(), [id](const auto& info) { return info.ID == id; });
		if (found == maps.end()) {
			return {};
		}
		if (found->music_type == 2) {
			const QString name = ToQString(found->music.name);
			const QString path = name.isEmpty() || name == QLatin1String("(OFF)") ? QString()
				: m_project->project().findFile(QStringLiteral(MUSIC), name, FileFinder::FileType::Music);
			if (path.isEmpty()) {
				return {};
			}
			return {{QStringLiteral("path"), path}, {QStringLiteral("volume"), found->music.volume},
				{QStringLiteral("tempo"), found->music.tempo}, {QStringLiteral("balance"), found->music.balance}};
		}
		if (found->music_type != 0) {
			return {};
		}
		id = found->parent_map;
	}
	return {};
}

QString CommandEditSession::symbolsSource() {
	if (!m_symbols && m_project) {
		const ExFont::Sheet sheet = ExFont::load(m_project->project());
		m_symbols = std::pair{sheet.image, sheet.source};
	}
	return m_symbols ? m_symbols->second : QString();
}

QImage CommandEditSession::symbolImage(int index, const QColor& color, int scale) {
	symbolsSource();
	if (!m_symbols) {
		return {};
	}
	const QImage glyph = ExFont::glyph(m_symbols->first, index, color.isValid() ? color : QColor(Qt::black));
	return glyph.isNull() ? glyph : glyph.scaled(glyph.size() * std::max(1, scale), Qt::IgnoreAspectRatio, Qt::FastTransformation);
}

QString CommandEditSession::symbolCode(int index) {
	return ExFont::code(index);
}
