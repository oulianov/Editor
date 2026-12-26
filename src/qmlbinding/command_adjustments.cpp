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

#include "command_adjustments.h"
#include "common/dbstring.h"
#include "model/command_access.h"
#include "model/command_schema.h"
#include "variable_expressions.h"

#include <algorithm>
#include <string_view>
#include <vector>
#include <lcf/reader_util.h>
#include <lcf/rpg/database.h>

using namespace CommandSchema;
using CommandAccess::param;
using Command = lcf::rpg::EventCommand;

namespace {

/** Writes a parameter; the ones before it get their defaults */
void writeParameter(const Schema* schema, Command& command, int index, int value) {
	static const Schema none;
	Field whole;
	whole.index = index;
	CommandSchema::write(schema ? *schema : none, whole, command, value);
}

/** Another operand of Control Variables: its values start from 0, not from
 *  the last one's (an actor ID is not an item ID) */
void resetOperand(const Schema* schema, Command& command, const Command& before) {
	if (command.code != static_cast<int>(Code::ControlVars) || command.parameters.size() <= 4
		|| (before.parameters.size() > 4 && before.parameters[4] == command.parameters[4])) {
		return;
	}
	for (size_t i = 5; i < std::min<size_t>(VariableExpressions::OperandEnd, command.parameters.size()); ++i) {
		command.parameters[i] = 0;
	}
	// the binary operation: "+"
	if (command.parameters[4] == 19) {
		writeParameter(schema, command, 5, 1);
	}
}

/** The number fields the rules show, by position: a hidden field by its
 *  rules too (the map and cell of a location box) */
std::vector<bool> shownFields(const Schema& schema, const Command& command) {
	std::vector<bool> result;
	result.reserve(schema.fields.size());
	for (const auto& one : schema.fields) {
		result.push_back(one.isNumber() && CommandSchema::holds(schema, one.visible, command));
	}
	return result;
}

/** One of the fields shown has the place of the value */
bool isReplacedIn(const Schema& schema, const Field& value, const std::vector<bool>& shown) {
	const auto others = CommandSchema::replacementsOf(schema, value);
	return std::any_of(others.begin(), others.end(), [&](const Field* other) {
		return shown[static_cast<size_t>(other - schema.fields.data())];
	});
}

/** One of the fields shown has the value under another label */
bool isRelabelledIn(const Schema& schema, const Field& value, const std::vector<bool>& shown) {
	const auto owner = [](const Field& one) { return std::string_view(one.relabels ? one.relabels : one.id); };
	for (size_t i = 0; i < schema.fields.size(); ++i) {
		const Field& one = schema.fields[i];
		if (shown[i] && &one != &value && owner(one) == owner(value)) {
			return true;
		}
	}
	return false;
}

/** A field the change shows starts on its default (the mode of a value
 *  chosen: the variable, not the number it had) */
void writeDefaults(const Schema& schema, Command& command, const Command& before, int index) {
	const std::vector<bool> wasShown = shownFields(schema, before);
	std::vector<bool> written(schema.fields.size(), false);
	auto writeDefault = [&](size_t i) {
		const Field& one = schema.fields[i];
		CommandSchema::write(schema, one, command, CommandSchema::defaultOf(one, command));
		written[i] = true;
	};
	// a value given again by its own mode (a hero, not the variable that
	// replaced it): its default too
	const std::vector<bool> isShown = shownFields(schema, command);
	for (size_t i = 0; i < schema.fields.size(); ++i) {
		const Field& one = schema.fields[i];
		if (one.mode && isShown[i] && one.index != index && isReplacedIn(schema, one, wasShown) && !isReplacedIn(schema, one, isShown)) {
			writeDefault(i);
		}
	}
	// a mode written to its default shows other fields: again until none
	// appears (the values of another type of condition read as its modes)
	for (int pass = 0; pass < 4; ++pass) {
		const std::vector<bool> nowShown = shownFields(schema, command);
		bool wrote = false;
		for (size_t i = 0; i < schema.fields.size(); ++i) {
			const Field& one = schema.fields[i];
			if (nowShown[i] && !wasShown[i] && !written[i] && one.index != index && !isRelabelledIn(schema, one, wasShown)) {
				writeDefault(i);
				wrote = true;
			}
		}
		if (!wrote) {
			break;
		}
	}
}

/** A new hero suggests its name, unless a name was typed: the text is kept
 *  when the command is opened, and is never another hero's name */
void suggestHeroText(Command& command, const Command& before, const lcf::rpg::Database& database) {
	const int previousId = param(before, 0, 1);
	const int heroId = param(command, 0, 1);
	// Maniac Patch: not for a hero in a variable, or a name in a string (modes in p1)
	if (previousId == heroId || (param(command, 1) & 0xFF) != 0 || (param(before, 1) & 0xF) != 0) {
		return;
	}
	const auto* hero = lcf::ReaderUtil::GetElement(database.actors, heroId);
	const auto* previous = lcf::ReaderUtil::GetElement(database.actors, previousId);
	const bool title = command.code == static_cast<int>(Code::ChangeHeroTitle);
	auto text = [title](const lcf::rpg::Actor& actor) { return ToQString(title ? actor.title : actor.name); };
	const QString typed = ToQString(command.string);
	if (hero && (typed.isEmpty() || (previous && typed == text(*previous)))) {
		command.string = ToDBString(text(*hero));
	}
}

} // namespace

void CommandAdjustments::apply(const Schema* schema, Command& command, const Command& before,
	int index, const lcf::rpg::Database* database, bool rpg2k3, VariableExpressions& expressions)
{
	const auto code = static_cast<Code>(command.code);
	resetOperand(schema, command, before);
	if (schema) {
		writeDefaults(*schema, command, before, index);
	}
	switch (code) {
		case Code::ChangeHeroName:
		case Code::ChangeHeroTitle:
			if (database) {
				suggestHeroText(command, before, *database);
			}
			break;
		case Code::ControlVars:
			// a target or an operand of an expression: the expressions placed again
			if (param(before, 0) != param(command, 0) || param(before, 4) != param(command, 4)) {
				expressions.place(command);
			}
			break;
		case Code::EnemyEncounter:
			// RPG Maker 2003 reads the formation of a specific background: written with it
			if (rpg2k3 && param(command, 2) == 1 && command.parameters.size() <= 7) {
				writeParameter(schema, command, 7, 1);
			}
			break;
		case Code::ChangeEquipment:
			// unequipping: the item is 0, as RPG Maker writes it
			if (param(command, 2) == 1) {
				writeParameter(schema, command, 4, 0);
			}
			break;
		case Code::ChangeBattleCommands:
			// "All" (0) only removes: adding needs a command of the database
			if (param(command, 3) == 1 && param(command, 2) == 0 && database && !database->battlecommands.commands.empty()) {
				writeParameter(schema, command, 2, database->battlecommands.commands.front().ID);
			}
			break;
		default:
			break;
	}
}
