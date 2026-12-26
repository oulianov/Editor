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

#include "command_schema_dsl.h"

namespace CommandSchema::Dsl {
namespace {
// EasyRPG Player's values (its ValueOrVariable): a section of radio buttons,
// the value on the line of each, as Control Variables and Conditional Branch:
// the given one (constant: its label, fields: its controls, each on the line
// unless its other conditions fail), a variable, a variable pointer (read with
// the Maniac Patch only); the mode at index, the value after it
Fields easyRadios(const char* id, Label group, int index, Label constant, Fields given) {
	const char* modeId = name(id, "Mode");
	Fields list = fields(section(group),
		choice(modeId, index, {}, {{0, constant},
			{1, in("ValueOperandWidget", QT_TRANSLATE_NOOP("ValueOperandWidget", "By Variable"))},
			pointerItem()}).radio());
	for (auto& one : given) {
		one.flags |= Flag::Inline;
		one.visible.push_back({modeId, {0}, false});
		list.push_back(one);
	}
	append(list, variable(name(id, "Variable"), index + 1).inlined().when(modeId, {1}));
	append(list, variable(name(id, "Pointer"), index + 1).inlined().when(modeId, {2}).maniac());
	return list;
}

/** A number, or the one in a variable or a variable pointer */
Fields easyNumber(const char* id, Label group, int index, int minimum, int maximum, int constant = 0) {
	return easyRadios(id, group, index, in("ValueOperandWidget", QT_TRANSLATE_NOOP("ValueOperandWidget", "Constant")),
		fields(number(id, index + 1, {}, minimum, maximum).withDefault(constant)));
}

/** An event or a map (kind, after the entries specials), or its ID in a
 *  variable or a variable pointer. An event of another map lists the events
 *  of the map of the field map (its mode: map + "Mode"), and is an ID when a
 *  variable gives that map. */
Fields easyEntry(const char* id, Label group, int index, Kind kind, Label entry, Items specials = {}, const char* map = nullptr) {
	auto given = ref(kind, id, index + 1).withItems(specials);
	if (!specials.empty()) {
		given.withDefault(specials.front().value);
	}
	if (map) {
		given.link = map;
		given.minimum = 1;
		given.maximum = int32Max;
	}
	return easyRadios(id, group, index, entry, fields(given));
}

/** A text: written in the command (text, none when a hand-written editor
 *  types it), a string variable or a string variable pointer (mode at index) */
Fields easyText(const char* id, Label group, int index, Fields text = {}) {
	const char* modeId = name(id, "Mode");
	Fields list = fields(section(group),
		choice(modeId, index, {}, {{0, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Text")},
			{1, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "String"))},
			{2, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "String pointer"))}}).radio());
	for (auto& one : text) {
		one.flags |= Flag::Inline;
		one.visible.push_back({modeId, {0}, false});
		list.push_back(one);
	}
	append(list, stringId(name(id, "String"), index + 1).withDefault(1).inlined().when(modeId, {1}));
	append(list, variable(name(id, "Pointer"), index + 1).inlined().when(modeId, {2}));
	return list;
}
}

// EasyRPG Player's own commands (its EasyRPG Extensions: [Patch] EasyRPG=1),
// as it reads them (Game_Interpreter*::CommandEasyRpg*), named as on its wiki
// (user:player:easyrpg-commands). A value is a pair of parameters: its mode
// (0 a constant, 1 a variable, 2 a variable pointer), then the value
void addEasyRpg(Table& table) {
	const char* context = "EasyRpgCommandWidget";
	const Label x = maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "X"));
	const Label y = maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Y"));
	const Label event = QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Event");
	const Items characters = locationCharacters();

	// Trigger Event At: parameter 4, bit 0, the event turns to the hero;
	// missing in the first version of the command, which always turned it
	table.add(Code::EasyRpg_TriggerEventAt, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Trigger Event At")), fields(
		easyNumber("x", x, 0, 0, 9999),
		beside(easyNumber("y", y, 2, 0, 9999)),
		section({}),
		check("faceHero", 4, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "The event turns to the hero")).bit(0).withDefault(1).extension()
	), Flag::EasyRpg);

	// Pathfinder: the events ignored and the move frequency after parameter
	// 10, of a length of their own, in the editor's QML
	table.custom(Code::EasyRpg_Pathfinder, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Pathfinder")), fields(
		easyEntry("event", event, 0, Kind::Character, event, characters),
		easyNumber("x", QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Destination X"), 2, 0, 9999),
		beside(easyNumber("y", QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Destination Y"), 4, 0, 9999)),
		easyNumber("search", QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Search Limit"), 6, 1, int32Max, 500),
		beside(easyNumber("steps", QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Steps (-1: All)"), 8, -1, int32Max, -1)),
		section(QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Route")),
		check("diagonal", 10, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Diagonal moves")).bit(1),
		check("skipFailed", 10, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Skip the steps the event cannot take")).bit(4),
		check("debug", 10, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Write the search in EasyRPG Player's log")).bit(2),
		beside(fields(section(QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "While the Event Moves")),
			check("waitMoving", 10, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Wait until it stops, then find the route")).bit(0),
			check("skipMoving", 10, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Skip the command")).bit(3).enabledUnless("waitMoving", {1})))
	), Flag::EasyRpg);

	// Wait for Single Movement: the result in a variable (0: none), given
	// by a mode as the other values
	table.add(Code::EasyRpg_WaitForSingleMovement, context,
		palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Wait for Single Movement")), fields(
		easyEntry("event", event, 0, Kind::Character, event, characters),
		easyNumber("failures", QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Failed Moves Allowed (0: No Limit)"), 2, 0, int32Max),
		beside(easyRadios("result", QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Success In"), 4,
			in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Variable")),
			fields(variable("result", 5).withItems({{0, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "(None)")}}).withDefault(0))))
	), Flag::EasyRpg);

	// Set Interpreter Flag: the patch named in the string (the editor's
	// QML offers the names EasyRPG Player knows)
	table.custom(Code::EasyRpg_SetInterpreterFlag, context,
		palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Set Interpreter Flag")), fields(
		// a drop-down of the names in the editor
		section({}),
		string("patch", QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Patch")),
		easyRadios("state", QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "State"), 0,
			in("ValueOperandWidget", QT_TRANSLATE_NOOP("ValueOperandWidget", "Constant")),
			fields(check("state", 1, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "On"))))
	), Flag::EasyRpg);

	// Process JSON: the path then the JSON in the string when the command
	// holds them, their lengths in parameters 9 and 3 (the editor's QML)
	const Fields operations = fields(choice("operation", 1, {}, {
		{0, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Get Value")},
		{1, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Set Value")},
		{2, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Get Length")},
		{3, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Get Keys")},
		{4, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Get Type")},
		{5, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Remove Key")},
		{6, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Array Push")},
		{7, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Array Pop")},
		{8, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Contains")}}));
	const Label constant = in("ValueOperandWidget", QT_TRANSLATE_NOOP("ValueOperandWidget", "Constant"));
	table.custom(Code::EasyRpg_ProcessJson, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Process JSON")), fields(
		// 0
		easyRadios("operation", QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Operation"), 0, constant, operations),
		// 1, 2: in the editor's sections of the JSON and of the path, with their texts
		easyText("source", {}, 2),
		easyText("path", {}, 8),
		choice("codes", 10, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Codes in the path"), {
			{0, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Kept as written")},
			{1, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Replaced (\\V[1], \\T[1]...)")},
			{2, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Replaced, numbers in hexadecimal")},
			{3, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Replaced (\\V[1], \\T[1]...)"), Flag::Kept}}).bitsAt(0, 2),
		// 3, 4
		easyRadios("target", QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Result Kind"), 4, constant,
			fields(choice("target", 5, {}, {{0, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Switch")},
				{1, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Variable")},
				{2, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "String")}}))),
		beside(easyRadios("id", QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Result"), 6, constant,
			fields(ref(Kind::Switch, "switch", 7).when("targetMode", {0}).when("target", {0}),
				variable("variable", 7).when("targetMode", {0}).when("target", {1}),
				stringId("string", 7).withDefault(1).when("targetMode", {0}).when("target", {2}),
				number("number", 7, {}, 0, int32Max).when("targetMode", {1, 2})))),
		// 5
		section({}),
		check("pretty", 10, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Pretty print (into a string)")).bit(2),
		check("keysObject", 10, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Keys as { \"keys\": [...] }")).bit(3)
			.when("operationMode", {0}).when("operation", {3})
	), Flag::EasyRpg);

	// Clone Map Event: the name in the string (empty: the source's own)
	table.add(Code::EasyRpg_CloneMapEvent, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Clone Map Event")), fields(
		easyEntry("map", QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Source Map"), 0, Kind::Map,
			QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Map"), {{0, QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Current map")}}),
		// the events of the source map (an ID when a variable gives the map)
		beside(easyEntry("event", QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Source Event"), 2, Kind::Character, event, {}, "map")),
		easyNumber("x", x, 4, 0, 9999),
		beside(easyNumber("y", y, 6, 0, 9999)),
		easyNumber("id", QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "ID (0: the next free one)"), 8, 0, int32Max),
		beside(easyText("name", QT_TRANSLATE_NOOP("EasyRpgCommandWidget", "Name (empty: the source's)"), 10, fields(string("name"))))
	), Flag::EasyRpg);

	// Destroy Map Event: 0 is This Event too
	table.add(Code::EasyRpg_DestroyMapEvent, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Destroy Map Event")), fields(
		easyEntry("event", event, 0, Kind::Character, event, {characters.front(), {0, characters.front().text, Flag::Kept}})
	), Flag::EasyRpg);
}
}
