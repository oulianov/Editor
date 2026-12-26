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

#include "command_schema_view.h"
#include "model/command_origin.h"

#include <QMetaEnum>
#include <algorithm>
#include <string_view>

using namespace CommandSchema;

namespace {

/** The name of a kind ("Number") for QML */
QString kindName(Kind kind) {
	return QString::fromLatin1(QMetaEnum::fromType<Kind>().valueToKey(static_cast<int>(kind)));
}

/** The control of a field takes the width of its row: a list, a text (not a tile and its button) */
bool isWide(const Field& field, const QString& list) {
	switch (field.kind) {
		case Kind::File:
		case Kind::String:
		case Kind::Map:
		case Kind::Character:
		case Kind::Choice:
		case Kind::Expression:
		case Kind::Location:
		case Kind::Note:
			return true;
		case Kind::Tile:
			return !(field.flags & Flag::Preview);
		case Kind::Sample:
			return field.link && std::string_view(field.link) == "tint";
		default:
			return !list.isEmpty();
	}
}

/** Adds a map to the list key of another one */
void appendTo(QVariantMap& map, const QString& key, const QVariantMap& added) {
	QVariantList list = map.value(key).toList();
	list.append(added);
	map.insert(key, list);
}

/** Puts a field (its map) on the line of the radio button of its mode, in
 *  the row of the mode; false: the row is another field's */
bool addToOption(QVariantMap& row, const Field& field, QVariantMap map) {
	const QVariantMap owner = row.value(QStringLiteral("field")).toMap();
	if (!owner.value(QStringLiteral("radio")).toBool()) {
		return false;
	}
	const QByteArray ownerId = owner.value(QStringLiteral("id")).toString().toUtf8();
	const auto condition = std::find_if(field.visible.begin(), field.visible.end(), [&](const Condition& one) {
		return !one.negated && one.values.size() == 1 && ownerId == one.field;
	});
	if (condition == field.visible.end()) {
		return false;
	}
	const int value = condition->values.front();
	QVariantList options = row.value(QStringLiteral("options")).toList();
	for (auto& option : options) {
		QVariantMap optionMap = option.toMap();
		if (optionMap.value(QStringLiteral("item")).toMap().value(QStringLiteral("value")).toInt() == value) {
			map.insert(QStringLiteral("option"), value);
			appendTo(optionMap, QStringLiteral("inline"), map);
			option = optionMap;
			row.insert(QStringLiteral("options"), options);
			return true;
		}
	}
	return false;
}

} // namespace

CommandSchemaView::CommandSchemaView(const Schema* schema, QObject* parent) : QObject(parent), m_schema(schema) {
	if (!schema) {
		return;
	}
	for (const auto& one : schema->fields) {
		m_fields.append(fieldMap(one));
	}
	makeSections();
}

void CommandSchemaView::makeSections() {
	QVariantMap section;
	QVariantList rows;
	auto flush = [&] {
		if (!rows.isEmpty() || section.contains(QStringLiteral("title"))) {
			section.insert(QStringLiteral("rows"), rows);
			m_sections.append(section);
		}
		section.clear();
		rows.clear();
	};
	for (qsizetype i = 0; i < m_fields.size(); ++i) {
		const Field& one = m_schema->fields[static_cast<size_t>(i)];
		const QVariantMap map = m_fields[i].toMap();
		if (one.kind == Kind::Section) {
			flush();
			section.insert(QStringLiteral("title"), label(one.label));
			section.insert(QStringLiteral("beside"), bool(one.flags & Flag::Beside));
			section.insert(QStringLiteral("below"), bool(one.flags & Flag::Below));
			continue;
		}
		if (one.flags & Flag::Hidden) {
			continue;
		}
		if ((one.flags & Flag::Inline) && !rows.isEmpty()) {
			// on the line of the radio button of its mode, else after the field of the row
			QVariantMap row = rows.last().toMap();
			if (!addToOption(row, one, map)) {
				appendTo(row, QStringLiteral("inline"), map);
			}
			rows.last() = row;
			continue;
		}
		QVariantList options;
		if (one.flags & Flag::Radio) {
			for (const auto& item : map.value(QStringLiteral("items")).toList()) {
				options.append(QVariantMap{{QStringLiteral("item"), item}, {QStringLiteral("inline"), QVariantList()}});
			}
		}
		rows.append(QVariantMap{{QStringLiteral("field"), map}, {QStringLiteral("inline"), QVariantList()},
			{QStringLiteral("options"), options}});
	}
	flush();
}

bool CommandSchemaView::custom() const {
	return m_schema && m_schema->custom;
}

bool CommandSchemaView::hides() const {
	// the editors of the Maniac Patch and of EasyRPG Player show the fields
	// of the mode chosen, the others grey what does not apply (as RPG Maker)
	return m_schema && (m_schema->flags & (Flag::Maniac | Flag::EasyRpg));
}

QString CommandSchemaView::origin() const {
	return m_schema ? CommandOrigin::ofCode(m_schema->code) : QString();
}

QVariantMap CommandSchemaView::title() const {
	return m_schema ? label(m_schema->title) : QVariantMap();
}

QVariantMap CommandSchemaView::field(const QString& id) const {
	for (qsizetype i = 0; i < m_fields.size(); ++i) {
		if (id == QLatin1String(m_schema->fields[static_cast<size_t>(i)].id)) {
			return m_fields[i].toMap();
		}
	}
	return {};
}

QVariantMap CommandSchemaView::label(const Label& label) {
	if (label.isEmpty()) {
		return {};
	}
	return {
		{QStringLiteral("context"), QString::fromLatin1(label.context ? label.context : "")},
		{QStringLiteral("text"), QString::fromUtf8(label.text)},
		{QStringLiteral("number"), label.number},
	};
}

QString CommandSchemaView::pathOf(const Field& field) {
	if (field.kind == Kind::Lines) {
		return QStringLiteral("/lines");
	}
	if (field.usesString() && (field.kind != Kind::Face && field.kind != Kind::Charset)) {
		return QStringLiteral("/string");
	}
	if (field.index < 0) {
		return QStringLiteral("/string");
	}
	if (field.isTail()) {
		return QStringLiteral("/parameters");
	}
	if (field.bits >= 32) {
		return QStringLiteral("/parameters/%1").arg(field.index);
	}
	return QStringLiteral("/parameters/%1@%2:%3").arg(field.index).arg(field.shift).arg(field.bits);
}

QString CommandSchemaView::listOf(Kind kind) {
	switch (kind) {
		case Kind::Switch: return QStringLiteral("switches");
		case Kind::Variable: return QStringLiteral("variables");
		case Kind::Item: return QStringLiteral("items");
		case Kind::Actor: return QStringLiteral("actors");
		case Kind::Skill: return QStringLiteral("skills");
		case Kind::State: return QStringLiteral("states");
		case Kind::Troop: return QStringLiteral("troops");
		case Kind::Terrain: return QStringLiteral("terrains");
		case Kind::Animation: return QStringLiteral("animations");
		case Kind::Chipset: return QStringLiteral("chipsets");
		case Kind::CommonEvent: return QStringLiteral("commonevents");
		case Kind::Class: return QStringLiteral("classes");
		case Kind::BattleCommand: return QStringLiteral("battlecommands/commands");
		// the Maniac Patch's string variables (T[x]), named in the database
		case Kind::StringId: return QStringLiteral("maniac_string_variables");
		default: return QString();
	}
}

QVariantMap CommandSchemaView::fieldMap(const Field& field) const {
	QVariantList items;
	for (const auto& item : field.items) {
		items.append(QVariantMap{
			{QStringLiteral("value"), item.value},
			{QStringLiteral("text"), label(item.text)},
			{QStringLiteral("rpg2003"), bool(item.flags & Flag::Rpg2003)},
			{QStringLiteral("maniac"), bool(item.flags & Flag::Maniac)},
			{QStringLiteral("kept"), bool(item.flags & Flag::Kept)},
			{QStringLiteral("origin"), CommandOrigin::ofFlags(item.flags)},
		});
	}
	const QString list = listOf(field.kind);
	QVariantMap none;
	if (!list.isEmpty() && !field.items.empty()) {
		// the entry before the list's ("(None)", "All")
		none = {{QStringLiteral("value"), field.items.front().value}, {QStringLiteral("text"), label(field.items.front().text)}};
	}
	return {
		{QStringLiteral("id"), QString::fromUtf8(field.id)},
		{QStringLiteral("kind"), kindName(field.kind)},
		{QStringLiteral("label"), label(field.label)},
		{QStringLiteral("index"), field.index},
		{QStringLiteral("shift"), field.shift},
		{QStringLiteral("bits"), field.bits},
		{QStringLiteral("path"), field.hasValue() ? pathOf(field) : QString()},
		{QStringLiteral("minimum"), field.minimum},
		{QStringLiteral("maximum"), field.maximum},
		{QStringLiteral("maniacMinimum"), field.maniacMinimum},
		{QStringLiteral("maniacMaximum"), field.maniacMaximum},
		{QStringLiteral("step"), field.step},
		{QStringLiteral("defaultValue"), field.defaultValue},
		{QStringLiteral("suffix"), label(field.suffix)},
		{QStringLiteral("items"), items},
		{QStringLiteral("radio"), bool(field.flags & Flag::Radio)},
		{QStringLiteral("slider"), bool(field.flags & Flag::Slider)},
		{QStringLiteral("ticks"), bool(field.flags & Flag::Ticks)},
		{QStringLiteral("cross"), bool(field.flags & Flag::Cross)},
		{QStringLiteral("preview"), bool(field.flags & Flag::Preview)},
		{QStringLiteral("columns"), field.columns},
		{QStringLiteral("maniacColumns"), field.maniacColumnCount},
		{QStringLiteral("inline"), bool(field.flags & Flag::Inline)},
		{QStringLiteral("inverted"), bool(field.flags & Flag::Inverted)},
		{QStringLiteral("hidden"), bool(field.flags & Flag::Hidden)},
		{QStringLiteral("extension"), bool(field.flags & Flag::Extension)},
		{QStringLiteral("rpg2003"), bool(field.flags & Flag::Rpg2003)},
		{QStringLiteral("maniac"), bool(field.flags & Flag::Maniac)},
		{QStringLiteral("maniacOnly"), bool(field.flags & Flag::ManiacOnly)},
		{QStringLiteral("equipment"), bool(field.flags & Flag::Equipment)},
		{QStringLiteral("off"), bool(field.flags & Flag::Off)},
		{QStringLiteral("tileId"), bool(field.flags & Flag::TileId)},
		{QStringLiteral("folder"), QString::fromLatin1(field.folder ? field.folder : "")},
		{QStringLiteral("link"), QString::fromLatin1(field.link ? field.link : "")},
		{QStringLiteral("limit"), field.limit},
		{QStringLiteral("mode"), QString::fromLatin1(field.mode ? field.mode : "")},
		{QStringLiteral("replaces"), QString::fromLatin1(field.replaces ? field.replaces : "")},
		{QStringLiteral("list"), list},
		{QStringLiteral("wide"), isWide(field, list)},
		{QStringLiteral("none"), none.isEmpty() ? QVariant() : QVariant(none)},
		// RPG Maker's control of a value a field of the Maniac Patch edits: none
		{QStringLiteral("origin"), (field.flags & Flag::NotManiac) ? QString() : CommandOrigin::ofFlags(field.flags)},
	};
}
