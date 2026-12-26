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

#include "command_schema.h"
#include "command_schema_dsl.h"
#include "command_access.h"
#include "common/dbstring.h"
#include "model/command_registry.h"
#include "model/game_setup.h"
#include <QCoreApplication>
#include <algorithm>

using namespace CommandSchema;

namespace {
const std::vector<Schema>& table() {
	static const std::vector<Schema> schemas = [] {
		Dsl::Table table;
		Dsl::addBattle2003(table);
		Dsl::addManiac(table);
		Dsl::addEasyRpg(table);
		Dsl::addMessagesAndParty(table);
		Dsl::addSystemAndScenes(table);
		Dsl::addMapAndScreen(table);
		Dsl::addMediaAndMap(table);
		Dsl::addFlow(table);
		Dsl::addBattle(table);
		auto list = table.take();
		// by code, for find()
		std::sort(list.begin(), list.end(), [](const Schema& a, const Schema& b) {
			return static_cast<int>(a.code) < static_cast<int>(b.code);
		});
		return list;
	}();
	return schemas;
}

uint32_t maskOf(int shift, int bits) {
	return bits >= 32 ? 0xFFFFFFFFu : (((1u << bits) - 1u) << shift);
}

bool holdsOne(const Schema& schema, const Condition& condition, const lcf::rpg::EventCommand& command, bool maniac) {
	const Field* field = schema.field(condition.field);
	if (!field || !field->isNumber()) {
		return false;
	}
	const int value = !maniac && (field->flags & Flag::Maniac) ? 0 : CommandSchema::read(*field, command);
	const bool found = std::find(condition.values.begin(), condition.values.end(), value) != condition.values.end();
	return found != condition.negated;
}
}

QString Label::translated() const {
	if (isEmpty()) {
		return {};
	}
	QString result = context && *context ? QCoreApplication::translate(context, text) : QString::fromUtf8(text);
	return number >= 0 ? result.arg(number) : result;
}

uint32_t Field::mask() const {
	return maskOf(shift, bits);
}

bool Field::hasValue() const {
	return kind != Kind::Section && kind != Kind::Note && kind != Kind::Sample && kind != Kind::Location;
}

bool Field::isNumber() const {
	return hasValue() && index != StringIndex && !isTail();
}

bool Field::usesString() const {
	switch (kind) {
		case Kind::String:
		case Kind::Lines:
		case Kind::File:
		case Kind::Face:
		case Kind::Charset:
			return true;
		default:
			return false;
	}
}

bool Field::isTail() const {
	return kind == Kind::Expression || kind == Kind::MoveRoute || kind == Kind::ItemList;
}

const Field* Schema::field(std::string_view id) const {
	for (const auto& one : fields) {
		// a location box, a sample, a note have no value, but their rules
		if ((one.hasValue() || one.kind == Kind::Location || one.kind == Kind::Sample || one.kind == Kind::Note) && id == one.id) {
			return &one;
		}
	}
	return nullptr;
}

bool CommandSchema::hasEditor(Code code) {
	return hasEditor(code, GameSetup::instance().maniac());
}

bool CommandSchema::hasEditor(Code code, bool maniac) {
	using CommandRegistry::Settings;
	const auto* row = CommandRegistry::find(code);
	if (!row) {
		return true;
	}
	return row->settings == Settings::Yes || (row->settings == Settings::Maniac && maniac);
}

int CommandSchema::minimumOf(const Field& field, bool maniac) {
	return maniac ? field.maniacMinimum : field.minimum;
}

int CommandSchema::maximumOf(const Field& field, bool maniac) {
	return maniac ? field.maniacMaximum : field.maximum;
}

const Schema* CommandSchema::find(Code code) {
	const auto& list = table();
	auto it = std::lower_bound(list.begin(), list.end(), code, [](const Schema& schema, Code value) {
		return static_cast<int>(schema.code) < static_cast<int>(value);
	});
	return it != list.end() && it->code == code ? &*it : nullptr;
}

const std::vector<Schema>& CommandSchema::all() {
	return table();
}

int CommandSchema::defaultOf(const Field& field, const lcf::rpg::EventCommand& command) {
	if (field.copies >= 0 && field.copies < static_cast<int>(command.parameters.size())) {
		const uint32_t value = static_cast<uint32_t>(command.parameters[field.copies]);
		return field.bits >= 32 ? static_cast<int>(value) : static_cast<int>(value & (field.mask() >> field.shift));
	}
	return field.defaultValue;
}

int32_t CommandSchema::defaultParameter(const Schema& schema, int index, const lcf::rpg::EventCommand& command) {
	uint32_t parameter = 0;
	uint32_t set = 0;
	for (const auto& one : schema.fields) {
		if (one.isNumber() && one.index == index && !(one.mask() & set)) {
			parameter |= (static_cast<uint32_t>(defaultOf(one, command)) << one.shift) & one.mask();
			set |= one.mask();
		}
	}
	return static_cast<int32_t>(parameter);
}

int CommandSchema::read(const Field& field, const lcf::rpg::EventCommand& command) {
	if (field.index < 0 || field.index >= static_cast<int>(command.parameters.size())) {
		return defaultOf(field, command);
	}
	const uint32_t value = static_cast<uint32_t>(command.parameters[field.index]);
	return field.bits >= 32 ? static_cast<int>(value) : static_cast<int>((value & field.mask()) >> field.shift);
}

bool CommandSchema::write(const Schema& schema, const Field& field, lcf::rpg::EventCommand& command, int value) {
	if (!field.isNumber() || CommandSchema::read(field, command) == value) {
		return false;
	}
	if (field.index >= static_cast<int>(command.parameters.size())) {
		// the new parameters get what they read missing
		auto parameters = CommandAccess::params(command);
		for (int index = static_cast<int>(parameters.size()); index <= field.index; ++index) {
			parameters.push_back(defaultParameter(schema, index, command));
		}
		CommandAccess::setParams(command, parameters);
	}
	const uint32_t mask = field.mask();
	const uint32_t old = static_cast<uint32_t>(command.parameters[field.index]);
	command.parameters[field.index] = static_cast<int32_t>((old & ~mask) | ((static_cast<uint32_t>(value) << field.shift) & mask));
	return true;
}

QString CommandSchema::readString(const lcf::rpg::EventCommand& command) {
	return ToQString(command.string);
}

void CommandSchema::writeString(lcf::rpg::EventCommand& command, const QString& text) {
	command.string = ToDBString(text);
}

void CommandSchema::syncBlock(std::vector<lcf::rpg::EventCommand>& commands, int index) {
	if (index < 0 || index >= static_cast<int>(commands.size()) || commands[index].code != static_cast<int>(Code::Loop)) {
		return;
	}
	// the first line back at the indent of the loop closes it
	const auto& loop = commands[index];
	for (size_t i = static_cast<size_t>(index) + 1; i < commands.size() && commands[i].indent >= loop.indent; ++i) {
		if (commands[i].indent == loop.indent) {
			if (commands[i].code == static_cast<int>(Code::EndLoop)) {
				commands[i].parameters = loop.parameters;
			}
			return;
		}
	}
}

bool CommandSchema::holds(const Schema& schema, const std::vector<Condition>& conditions, const lcf::rpg::EventCommand& command,
	bool maniac) {
	return std::all_of(conditions.begin(), conditions.end(), [&](const Condition& condition) {
		return holdsOne(schema, condition, command, maniac);
	});
}

bool CommandSchema::isVisible(const Schema& schema, const Field& field, const lcf::rpg::EventCommand& command) {
	return !(field.flags & Flag::Hidden) && holds(schema, field.visible, command);
}

bool CommandSchema::isEnabled(const Schema& schema, const Field& field, const lcf::rpg::EventCommand& command) {
	return holds(schema, field.enabled, command);
}

std::vector<const Field*> CommandSchema::replacementsOf(const Schema& schema, const Field& field) {
	std::vector<const Field*> result;
	if (!field.mode) {
		// only a field with modes has others in its place
		return result;
	}
	for (const auto& other : schema.fields) {
		if (other.replaces && std::string_view(other.replaces) == field.id) {
			result.push_back(&other);
		}
	}
	return result;
}

const Field* CommandSchema::replacementOf(const Schema& schema, const Field& field, const lcf::rpg::EventCommand& command,
	bool maniac) {
	for (const Field* other : replacementsOf(schema, field)) {
		if ((maniac || !(other->flags & Flag::Maniac)) && holds(schema, other->visible, command, maniac)) {
			return other;
		}
	}
	return nullptr;
}

bool CommandSchema::isReplaced(const Schema& schema, const Field& field, const lcf::rpg::EventCommand& command, bool maniac) {
	return replacementOf(schema, field, command, maniac) != nullptr;
}

bool CommandSchema::isInEffect(const Schema& schema, const Field& field, const lcf::rpg::EventCommand& command, bool maniac) {
	return (maniac || !(field.flags & Flag::Maniac)) && holds(schema, field.visible, command, maniac)
		&& holds(schema, field.enabled, command, maniac) && !isReplaced(schema, field, command, maniac);
}
