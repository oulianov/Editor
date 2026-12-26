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

#include "command_references.h"
#include "call_command.h"
#include "command_access.h"
#include "maniac_expression_list.h"
#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <regex>
#include <string>
#include <string_view>
#include <vector>

using namespace CommandSchema;
using CommandAccess::nibble;
using CommandAccess::param;
using CommandReferences::Reference;

namespace {
/** The IDs of a list of the database */
bool isEntry(Kind kind) {
	switch (kind) {
		case Kind::Item:
		case Kind::Actor:
		case Kind::Skill:
		case Kind::State:
		case Kind::Troop:
		case Kind::Terrain:
		case Kind::Animation:
		case Kind::Chipset:
		case Kind::CommonEvent:
		case Kind::Class:
		case Kind::BattleCommand:
		case Kind::Map:
			return true;
		default:
			return false;
	}
}

bool isId(Kind kind) {
	return isEntry(kind) || kind == Kind::Switch || kind == Kind::Variable || kind == Kind::StringId;
}

bool isFile(Kind kind) {
	return kind == Kind::File || kind == Kind::Face || kind == Kind::Charset;
}

class Reader {
public:
	Reader(const lcf::rpg::EventCommand& command, bool maniac, const std::function<void(const Reference&)>& visit) :
		m_command(command), m_schema(find(static_cast<Code>(command.code))),
		m_maniac(maniac || (m_schema && (m_schema->flags & Flag::Maniac))), m_visit(visit) {}

	void read() {
		if (!m_schema) {
			return;
		}
		for (const Field& field : m_schema->fields) {
			if (!isId(field.kind) && !isFile(field.kind) && !field.isTail() && field.kind != Kind::String) {
				continue;
			}
			if (field.kind == Kind::ItemList ? isVisible(field) : isInEffect(*m_schema, field, m_command, m_maniac)) {
				readField(field);
			} else if (isEntry(field.kind) && isUnknown(field)) {
				give(field.kind, param(m_command, field.index), true, &field);
			}
		}
		readOthers();
	}

private:
	int at(size_t index) const { return param(m_command, index); }
	bool has(int index) const { return index >= 0 && index < static_cast<int>(m_command.parameters.size()); }

	/** The goods of a shop count even when it only buys (disabled) */
	bool isVisible(const Field& field) const {
		return holds(*m_schema, field.visible, m_command, m_maniac);
	}

	/** The bits of a mode of the Maniac Patch, 0 in the other games */
	int modeAt(size_t index, int slot) const { return m_maniac ? nibble(at(index), slot) : 0; }

	void give(Kind kind, int value, bool viaVariable, const Field* field) const {
		if (viaVariable || value > 0) {
			m_visit({kind, value, value, viaVariable, field});
		}
	}

	void giveRange(Kind kind, int first, int last) const {
		if (last >= first && last > 0) {
			m_visit({kind, first, last, false, nullptr});
		}
	}

	void giveVariable(int id) const { give(Kind::Variable, id, false, nullptr); }

	/** A value with its mode: 1 a variable, 2 a variable pointer, 3 a switch, 4 a switch pointer */
	void giveArgument(int mode, int value) const {
		if (mode == 3) {
			give(Kind::Switch, value, false, nullptr);
		} else if (mode != 0) {
			giveVariable(value);
		}
	}

	/** A string with its mode: 0 a text of the command, 1 a string, else a string pointer */
	void giveString(int mode, int value) const {
		if (mode != 0) {
			give(mode == 1 ? Kind::StringId : Kind::Variable, value, false, nullptr);
		}
	}

	/** A number whose mode is in a nibble of the parameter modes: nothing
	 *  when a variable has it */
	std::optional<int> constantAt(size_t index, size_t modes, int slot) const {
		return nibble(at(modes), slot) == 0 ? std::optional<int>(at(index)) : std::nullopt;
	}

	/** The variables, switches or strings that follow each other from first:
	 *  all of them when their count is known, else the first one and a
	 *  reference by a variable. A mode other than 0: a variable has the first ID */
	void giveArray(Kind kind, int mode, int first, std::optional<int> count) const {
		if (first <= 0) {
			return;
		}
		if (mode != 0) {
			giveVariable(first);
			give(kind, first, true, nullptr);
			return;
		}
		const int64_t last = static_cast<int64_t>(first) + std::max(count.value_or(1), 1) - 1;
		giveRange(kind, first, static_cast<int>(std::min<int64_t>(last, std::numeric_limits<int>::max())));
		if (!count) {
			give(kind, first, true, nullptr);
		}
	}

	/** The variables of an area, one per cell, its width and its height in
	 *  the parameters width and width + 1, their modes from slot */
	void giveArea(int mode, int first, size_t width, int slot) const {
		const auto columns = constantAt(width, 0, slot);
		const auto rows = constantAt(width + 1, 0, slot + 1);
		std::optional<int> count;
		if (columns && rows) {
			count = static_cast<int>(std::clamp<int64_t>(static_cast<int64_t>(*columns) * *rows, 0, std::numeric_limits<int>::max()));
		}
		giveArray(Kind::Variable, mode, first, count);
	}

	/** Values written from parameter 5, the modes of four of them per
	 *  parameter from the one in parameter 2, their count in parameter 3 */
	void giveValues() const {
		const int count = std::min(at(3), static_cast<int>(m_command.parameters.size()) - 5);
		for (int i = 0; i < count; ++i) {
			giveArgument(nibble(at(at(2) + i / 4), i % 4), at(5 + i));
		}
	}

	/** The field of the value a variable, a string or a name gives, nullptr for none */
	const Field* givenBy(const Field& field) const {
		if (field.replaces) {
			return m_schema->field(field.replaces);
		}
		std::string_view id = field.id;
		for (const std::string_view suffix : {"Variable", "Pointer", "String", "Name"}) {
			if (id.size() > suffix.size() && id.ends_with(suffix)) {
				id.remove_suffix(suffix.size());
				if (const Field* given = m_schema->field(id)) {
					// a variable of a string of a name ("commonEventStringVariable")
					const Field* named = given->kind == Kind::StringId ? givenBy(*given) : nullptr;
					return named ? named : given;
				}
			}
		}
		return nullptr;
	}

	/** One of the choices that show the field has a value the schema does not
	 *  have: another way to give the ID, which an engine can read */
	bool isUnknown(const Field& field) const {
		int failing = 0;
		bool unknown = false;
		for (const auto* conditions : {&field.visible, &field.enabled}) {
			for (const Condition& one : *conditions) {
				if (holds(*m_schema, {one}, m_command, m_maniac)) {
					continue;
				}
				++failing;
				const Field* choice = m_schema->field(one.field);
				unknown = choice && choice->kind == Kind::Choice
					&& std::none_of(choice->items.begin(), choice->items.end(),
						[value = CommandSchema::read(*choice, m_command)](const Item& item) { return item.value == value; });
			}
		}
		return failing == 1 && unknown;
	}

	void readField(const Field& field) const {
		if (isFile(field.kind)) {
			// the pictures and the graphics have the mode of their name in a
			// field of its own
			const Field* mode = m_schema->field("nameMode");
			const Field* name = m_schema->field("fileName");
			const bool given = (mode && m_maniac && CommandSchema::read(*mode, m_command) != 0)
				|| (name && isReplaced(*m_schema, *name, m_command, m_maniac));
			m_visit({Kind::File, 0, 0, given, &field});
			return;
		}
		if (field.kind == Kind::ItemList) {
			for (size_t i = field.index; i < m_command.parameters.size(); ++i) {
				give(Kind::Item, at(i), false, &field);
			}
			return;
		}
		if (field.kind == Kind::Expression) {
			// Control Variables has the count of its words before them
			readExpression(field.index, m_command.code == static_cast<int>(Code::ControlVars) ? at(5)
				: static_cast<int>(m_command.parameters.size()) - field.index);
			return;
		}
		if (field.kind == Kind::MoveRoute || (field.index >= 0 && !has(field.index))) {
			// a missing parameter is not an ID
			return;
		}
		const int value = field.index >= 0 ? CommandSchema::read(field, m_command) : 0;
		if (isId(field.kind) && !hasOwnReader(field)) {
			give(field.kind, value, false, &field);
		}
		if (field.kind == Kind::Variable || field.kind == Kind::StringId || field.kind == Kind::String) {
			const Field* given = givenBy(field);
			if (!given || isInEffect(*m_schema, *given, m_command, m_maniac)) {
				return;
			}
			if (isFile(given->kind)) {
				m_visit({Kind::File, value, value, true, given});
			} else if (given->kind == Kind::ItemList) {
				give(Kind::Item, value, true, given);
			} else if (isId(given->kind)) {
				give(given->kind, value, true, given);
			}
		}
	}

	/** The fields whose mode the schema does not have, read in readOthers() */
	bool hasOwnReader(const Field& field) const {
		const std::string_view id = field.id;
		switch (static_cast<Code>(m_command.code)) {
			case Code::ControlVars:
				return id == "item" || id == "hero" || id == "switch";
			case Code::ShowBattleAnimation_B:
				return id == "hero";
			case Code::ChangeClass:
			case Code::ChangeBattleCommands:
				return id == "actor";
			case Code::CallCommonEvent:
				return id == "commonEvent";
			default:
				return false;
		}
	}

	/** An entry whose mode the schema does not have */
	void giveEntry(Kind kind, const char* id, int mode, int value) const {
		if (mode != 0) {
			giveVariable(value);
		}
		give(kind, value, mode != 0, m_schema->field(id));
	}

	/** What the engines read and the schema does not have */
	void readOthers() const {
		switch (static_cast<Code>(m_command.code)) {
			case Code::ControlSwitches:
				if (at(0) == 1) {
					giveRange(Kind::Switch, at(1), at(2));
				}
				break;
			case Code::ControlVars:
				readControlVars();
				break;
			case Code::ChangeClass:
				if (at(0) == 1) {
					giveEntry(Kind::Actor, "actor", modeAt(7, 0), at(1));
				}
				break;
			case Code::ChangeBattleCommands:
				if (at(0) == 1) {
					giveEntry(Kind::Actor, "actor", modeAt(4, 0), at(1));
				}
				break;
			case Code::CallCommonEvent:
				giveEntry(Kind::CommonEvent, "commonEvent", modeAt(1, 0), at(0));
				break;
			case Code::ShowBattleAnimation_B:
				// any value but 0 is the side of the party
				if (at(3) != 0) {
					giveEntry(Kind::Actor, "hero", modeAt(5, 1), at(1));
				}
				break;
			case Code::CallEvent:
				// the Maniac Patch adds an offset (its mode, its value) to the
				// ID, or to the one of the event a name finds (modes 5 to 7:
				// their fields give any common event)
				if (m_maniac && at(0) == 0 && (at(3) != 0 || at(4) != 0)) {
					give(Kind::CommonEvent, at(3) != 0 ? at(4) : at(1) + at(4), at(3) != 0, m_schema->field("commonEvent"));
				}
				break;
			case Code::ChangeBattleBG:
				// the name in the string p1 (1), or in the string of the
				// variable p1 (any other mode)
				if (modeAt(0, 0) != 0) {
					giveString(modeAt(0, 0), at(1));
					m_visit({Kind::File, at(1), at(1), true, m_schema->field("background")});
				}
				break;
			case Code::MoveEvent:
				if (modeAt(2, 2) != 0) {
					giveVariable(at(0));
				}
				break;
			case Code::KeyInputProc:
				// the time taken: RPG Maker 2003's layouts (ten parameters are RPG Maker 2000's)
				if (m_command.parameters.size() != 10 && at(8) != 0) {
					giveVariable(at(7));
				}
				break;
			case Code::OpenShop:
				// the item IDs in variables from p3 (1), or from the one in p3
				if (modeAt(1, 2) != 0) {
					giveArray(Kind::Variable, modeAt(1, 2) - 1, at(3), constantAt(4, 1, 3));
				}
				break;
			case Code::Loop:
				readLoop();
				break;
			case Code::Maniac_GetPictureInfo:
				if (at(1) == 3) {
					giveArea(modeAt(0, 5), at(8), 6, 3);
				}
				break;
			case Code::Maniac_GetBattleInfo:
				if (at(0) == 2 || at(0) == 4 || at(1) == 1 || at(1) == 2) {
					// members, conditions, attributes: as many as there are
					giveArray(Kind::Variable, 0, at(4), std::nullopt);
				} else {
					giveArray(Kind::Variable, 0, at(4), at(1) == 0 ? 4 : 6);
				}
				break;
			case Code::Maniac_ControlVarArray:
				readVariableArrays();
				break;
			case Code::Maniac_KeyInputProcEx:
				// the 50 keys, or the 16 buttons of the joypad
				if (at(0) != 2) {
					giveArray(Kind::Variable, 0, at(1), at(0) < 2 ? 50 : 16);
				}
				break;
			case Code::Maniac_RewriteMap:
				if (at(1) == 1) {
					giveArea(modeAt(0, 0), at(3), 6, 3);
				}
				break;
			case Code::Maniac_ControlGlobalSave:
				if (at(0) == 4 || at(0) == 5) {
					const Kind kind = at(2) == 0 ? Kind::Switch : at(2) == 1 ? Kind::Variable : Kind::StringId;
					giveArray(kind, modeAt(1, 0), at(3), constantAt(5, 1, 2));
				}
				break;
			case Code::Maniac_CallCommand:
				readCalled();
				break;
			case Code::Maniac_ControlStrings:
				readStrings();
				break;
			case Code::Maniac_GetGameInfo:
				readGameInfo();
				break;
			case Code::Maniac_EditPicture:
				giveArea(modeAt(0, 5), at(6), 4, 3);
				break;
			case Code::Maniac_EditTile:
				if (at(8) == 1) {
					giveArea(modeAt(0, 5), at(6), 4, 3);
				}
				break;
			case Code::Maniac_Script:
				readTargets();
				break;
			case Code::Maniac_ControlSelfVariable:
				readSelfVariables();
				break;
			default:
				break;
		}
	}

	void readControlVars() const {
		if (at(0) == 1) {
			giveRange(Kind::Variable, at(1), at(2));
		} else if (m_maniac && at(0) == 4 && has(at(1))) {
			// the variable changed is an expression: its count, its words
			readExpression(at(1) + 1, at(at(1)));
		}
		const int operand = at(4);
		// the parameter of the modes of an operand, then those of its values
		struct Modes {
			int modes;
			std::vector<int> values;
		};
		const auto modes = [&]() -> Modes {
			switch (operand) {
				case 3: return {7, {5, 6}};
				case 6: case 8: case 9: return {7, {5}};
				case 11: case 16: case 17: return {7, {5, 6}};
				case 12: return {7, {5}};
				case 13: case 14: return {7, {5, 8}};
				case 15: return {8, {5, 6}};
				case 18: return {6, {5}};
				case 19: return {8, {6, 7}};
				case 20: return {10, {6, 7, 8, 9}};
				case 22: return {5, {6, 7, 8, 9}};
				case 23: case 24: case 25: return {5, {6, 7}};
				default: return {0, {}};
			}
		}();
		for (size_t i = 0; i < modes.values.size(); ++i) {
			giveArgument(modeAt(modes.modes, static_cast<int>(i)), at(modes.values[i]));
		}
		if (operand == 4) {
			giveEntry(Kind::Item, "item", modeAt(7, 0), at(5));
		} else if (operand == 5) {
			giveEntry(Kind::Actor, "hero", modeAt(7, 0), at(5));
		} else if (operand == 10) {
			giveEntry(Kind::Switch, "switch", at(6), at(5));
		} else if (operand >= 23 && operand <= 25) {
			// an array of variables: its first one, its length
			giveArray(Kind::Variable, nibble(at(5), 0), at(6), constantAt(7, 5, 1));
		}
	}

	/** The variables and switches of the expressions of count parameters from
	 *  first; the items and heroes they read can be any */
	void readExpression(int first, int count) const {
		const int size = static_cast<int>(m_command.parameters.size());
		if (first < 0 || first >= size || count <= 0) {
			return;
		}
		const std::vector<int32_t> words(m_command.parameters.begin() + first,
			m_command.parameters.begin() + first + std::min(count, size - first));
		std::vector<std::string> texts;
		const bool known = ManiacExpressionList::decode(words, texts);
		bool items = !known;
		bool heroes = !known;
		static const std::regex ids("([VS])\\[(\\d{1,9})(?:\\.\\.(\\d{1,9}))?\\]");
		for (const std::string& text : texts) {
			for (std::sregex_iterator it(text.begin(), text.end(), ids), end; it != end; ++it) {
				const int id = std::stoi((*it)[2]);
				giveRange((*it)[1] == "V" ? Kind::Variable : Kind::Switch, id, (*it)[3].matched ? std::stoi((*it)[3]) : id);
			}
			// fnN: a function the Editor does not know
			const bool other = text.find("fn") != std::string::npos;
			items = items || other || text.find("item(") != std::string::npos;
			heroes = heroes || other || text.find("actor(") != std::string::npos;
		}
		if (items) {
			give(Kind::Item, 0, true, nullptr);
		}
		if (heroes) {
			give(Kind::Actor, 0, true, nullptr);
		}
	}

	/** Call Command: the command it calls, or the variables of its values */
	void readCalled() const {
		if (const auto called = CallCommand::toCommand(m_command)) {
			CommandReferences::forEach(*called, m_maniac, m_visit);
			return;
		}
		const CallCommand::Given given = CallCommand::given(m_command);
		if (given == CallCommand::Given::Values) {
			giveValues();
		} else if (given == CallCommand::Given::Variables || given == CallCommand::Given::VariablesPointer) {
			giveArray(Kind::Variable, given == CallCommand::Given::Variables ? 0 : 1, at(2), constantAt(3, 0, 2));
		}
	}

	/** Loop: the values of a list, the variables of an array, the index */
	void readLoop() const {
		const int type = at(0);
		if (type == 6) {
			giveValues();
		} else if (type == 7) {
			giveArray(Kind::Variable, 0, at(2), constantAt(3, 1, 1));
		}
		if (type >= 6 && type <= 8) {
			// the value, then its index
			giveArray(Kind::Variable, 0, at(4), 2);
		}
	}

	/** Control Variable Array: A from p2, B from p4, p3 variables each */
	void readVariableArrays() const {
		const auto count = constantAt(3, 1, 1);
		giveArray(Kind::Variable, modeAt(1, 0), at(2), count);
		switch (at(0)) {
			case 2: case 3: case 4: case 21:
				// sort, shuffle, reverse: A alone
				break;
			case 5: case 20:
				// B is a number, read by its field
				break;
			default:
				giveArray(Kind::Variable, modeAt(1, 2), at(4), count);
				break;
		}
	}

	/** Get Game Info: how many variables it writes */
	void readGameInfo() const {
		switch (at(1)) {
			case 0: case 2: case 8: case 9:
				giveArray(Kind::Variable, 0, at(2), 2);
				break;
			case 1: case 3:
				giveArea(0, at(7), 5, 2);
				break;
			case 4:
				giveArray(Kind::Variable, 0, at(2), 5);
				break;
			case 10:
				giveArray(Kind::Variable, 0, at(3), 4);
				break;
			default:
				break;
		}
	}

	/** Script: its results, pairs of a type and an ID from parameter 5 */
	void readTargets() const {
		const int count = std::min(at(4), (static_cast<int>(m_command.parameters.size()) - 5) / 2);
		for (int i = 0; i < count; ++i) {
			const int type = at(5 + 2 * i);
			const Kind kind = type < 2 ? Kind::Switch : type < 4 ? Kind::Variable : Kind::StringId;
			if (type >= 0 && type < 6) {
				giveArray(kind, type % 2, at(6 + 2 * i), 1);
			}
		}
	}

	/** Control Self Variable: the switches, variables and strings of the
	 *  game (owner 0), not those of an event */
	void readSelfVariables() const {
		const auto count = constantAt(8, 7, 0);
		const int data = nibble(at(7), 1) & 3;
		const auto giveData = [&](int first, std::optional<int> length) {
			for (const auto& [type, kind] : {std::pair(0, Kind::Variable), std::pair(1, Kind::StringId), std::pair(2, Kind::Switch)}) {
				if (data == type || data == 3) {
					giveArray(kind, 0, first, length);
				}
			}
		};
		if (at(9) != 2 && nibble(at(0), 0) == 0 && nibble(at(0), 3) == 1) {
			giveData(at(3), count);
		}
		if (at(9) == 0 && nibble(at(0), 4) == 0 && nibble(at(0), 7) == 1) {
			// a copy of one value, or of a value per item
			giveData(at(6), (at(7) & 0x100) != 0 ? count : 1);
		}
	}

	/** Control Strings: the strings changed, then the arguments of the
	 *  operation (parameters 4 to 7, their modes in the nibbles 1 to 4) */
	void readStrings() const {
		const int target = nibble(at(0), 0);
		// how many strings are changed, each with a result of its own
		std::optional<int> count = 1;
		if (target == 1) {
			count = static_cast<int>(std::clamp<int64_t>(static_cast<int64_t>(at(2)) - at(1) + 1, 1, std::numeric_limits<int>::max()));
			giveRange(Kind::StringId, at(1), at(2));
		} else if (target == 3) {
			count.reset();
			give(Kind::StringId, at(1), true, nullptr);
		}
		const auto mode = [&](int argument) { return nibble(at(0), argument + 1); };
		const auto string = [&](int argument) { giveString(mode(argument), at(4 + argument)); };
		const auto number = [&](int argument) {
			if (mode(argument) != 0) {
				giveVariable(at(4 + argument));
			}
		};
		const auto output = [&](Kind kind, int argument, std::optional<int> length) {
			giveArray(kind, mode(argument), at(4 + argument), length);
		};
		switch (at(3) & 0xFF) {
			case 0: case 1:
				// set, add
				break;
			case 2: case 3:
				// to a number, length
				output(Kind::Variable, 0, count);
				return;
			case 4: case 9:
				// find
				string(0);
				output(Kind::Variable, 1, count);
				number(2);
				return;
			case 5:
				// split: the parts, as many as there are, then their count
				string(0);
				output(Kind::StringId, 1, std::nullopt);
				giveVariable(at(6));
				return;
			case 7:
				// to a file
				string(0);
				number(1);
				return;
			case 8:
				// take a line
				output(Kind::StringId, 0, count);
				return;
			case 10:
				// find, and the text found
				string(0);
				output(Kind::Variable, 1, count);
				number(2);
				output(Kind::StringId, 3, std::nullopt);
				return;
			default:
				return;
		}
		// the value set or added
		switch ((at(3) >> 8) & 0xFF) {
			case 0: case 12:
				// a text, a file
				string(0);
				number(1);
				break;
			case 1:
				// a number
				number(0);
				number(1);
				break;
			case 2:
				// a switch
				giveArray(Kind::Switch, mode(0), at(4), 1);
				number(1);
				break;
			case 3: case 4:
				readNamed(mode(1), at(5));
				break;
			case 6: case 8: case 14:
				// texts put together, a text replaced
				string(0);
				string(1);
				string(2);
				break;
			case 7:
				// a text put in another
				string(0);
				number(1);
				string(2);
				break;
			case 9: case 13:
				// a part of a text, a text without a part
				string(0);
				number(1);
				number(2);
				break;
			case 10: {
				// joined: strings (0, 1), variables (2, 3) or switches (4, 5), the first ID in a variable in the odd modes
				const int joined = mode(1);
				string(0);
				number(2);
				giveArray(joined < 2 ? Kind::StringId : joined < 4 ? Kind::Variable : Kind::Switch, joined % 2, at(5), constantAt(6, 0, 3));
				break;
			}
			default:
				break;
		}
	}

	/** Control Strings: an entry whose name or description it takes. The
	 *  lists without a kind here (monsters, attributes, battle graphics, map
	 *  events, places in the party) give only the variable of their ID */
	void readNamed(int mode, int id) const {
		if (mode != 0) {
			giveVariable(id);
		}
		const auto kind = [&]() -> std::optional<Kind> {
			switch (at(4)) {
				case 0: return Kind::Actor;
				case 1: return Kind::Skill;
				case 2: return Kind::Item;
				case 4: return Kind::Troop;
				case 5: return Kind::Terrain;
				case 7: return Kind::State;
				case 8: return Kind::Animation;
				case 9: return Kind::Chipset;
				case 10: return Kind::Switch;
				case 11: return Kind::Variable;
				case 12: return Kind::StringId;
				case 13: return Kind::CommonEvent;
				case 14: return Kind::Class;
				case 16: return Kind::Map;
				default: return std::nullopt;
			}
		}();
		if (kind) {
			give(*kind, id, mode != 0, nullptr);
		}
	}

	const lcf::rpg::EventCommand& m_command;
	const Schema* m_schema;
	bool m_maniac;
	const std::function<void(const Reference&)>& m_visit;
};
}

void CommandReferences::forEach(const lcf::rpg::EventCommand& command, bool maniac,
	const std::function<void(const Reference&)>& visit) {
	Reader(command, maniac, visit).read();
}
