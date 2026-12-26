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
#include <algorithm>
#include <deque>
#include <iterator>
#include <string>

namespace CommandSchema::Dsl {
const char* name(const char* prefix, const char* suffix) {
	static std::deque<std::string> names;
	return names.emplace_back(std::string(prefix) + suffix).c_str();
}

Label in(const char* context, const char* text, int number) {
	return Label(context, text, number);
}

Label palette(const char* text) {
	return Label("EventCommandPalette", text);
}

Label literal(const char* text) {
	return Label("", text);
}

F field(Kind kind, const char* id, int index, Label label) {
	F result;
	result.kind = kind;
	result.id = id;
	result.index = index;
	result.label = label;
	return result;
}

F section(Label title) {
	return field(Kind::Section, "", StringIndex, title);
}

F note(Label text) {
	return field(Kind::Note, "", StringIndex, text);
}

F sample(const char* style) {
	auto result = field(Kind::Sample, "sample", StringIndex, {});
	result.link = style;
	return result;
}

F number(const char* id, int index, Label label, int minimum, int maximum) {
	auto result = field(Kind::Number, id, index, label);
	result.minimum = minimum;
	result.maximum = maximum;
	result.defaultValue = std::clamp(0, minimum, maximum);
	return result;
}

F check(const char* id, int index, Label label) {
	return field(Kind::Check, id, index, label);
}

F choice(const char* id, int index, Label label, Items items) {
	auto result = field(Kind::Choice, id, index, label);
	result.items = std::move(items);
	return result;
}

F ref(Kind kind, const char* id, int index, Label label) {
	return field(kind, id, index, label).withDefault(1);
}

F variable(const char* id, int index, Label label) {
	return ref(Kind::Variable, id, index, label);
}

F character(const char* id, int index, Label label, Items specials) {
	auto result = field(Kind::Character, id, index, label);
	result.items = std::move(specials);
	result.defaultValue = result.items.empty() ? 1 : result.items.front().value;
	return result;
}

F time(const char* id, int index, Label label) {
	// minutes 0-99, seconds 0-59
	return field(Kind::Time, id, index, label).withRange(0, 99 * 60 + 59);
}

F string(const char* id, Label label) {
	return field(Kind::String, id, StringIndex, label);
}

F file(const char* id, Label label, const char* folder) {
	auto result = field(Kind::File, id, StringIndex, label);
	result.folder = folder;
	return result;
}

F graphic(Kind kind, const char* id, int index, const char* folder) {
	auto result = field(kind, id, index, {});
	result.folder = folder;
	return result;
}

void append(Fields& list, const Field& one) {
	list.push_back(one);
}

void append(Fields& list, const Fields& more) {
	list.insert(list.end(), more.begin(), more.end());
}

Fields beside(Fields list) {
	for (auto& one : list) {
		if (one.kind == Kind::Section) {
			one.flags |= Flag::Beside;
			break;
		}
	}
	return list;
}

Fields below(Fields list) {
	for (auto& one : list) {
		if (one.kind == Kind::Section) {
			one.flags |= Flag::Below;
			break;
		}
	}
	return list;
}

Fields onlyWhen(Fields list, const char* id, const std::vector<int>& values) {
	for (auto& one : list) {
		one.visible.push_back({id, values, false});
	}
	return list;
}

Fields only(Fields list, Flags engine) {
	for (auto& one : list) {
		one.flags |= engine;
	}
	return list;
}

Items numbered(Label text, int count, int first, int firstNumber) {
	Items items;
	for (int i = 0; i < count; ++i) {
		items.push_back({first + i, Label(text.context, text.text, firstNumber + i)});
	}
	return items;
}

Items operator+(Items first, const Items& second) {
	first.insert(first.end(), second.begin(), second.end());
	return first;
}

Fields partyOperand(Label group, int index, bool pointer) {
	Items targets = {
		{0, in("PartyOperandWidget", QT_TRANSLATE_NOOP("PartyOperandWidget", "Entire Party"))},
		{1, in("PartyOperandWidget", QT_TRANSLATE_NOOP("PartyOperandWidget", "Specific"))},
		{2, in("PartyOperandWidget", QT_TRANSLATE_NOOP("PartyOperandWidget", "By Variable"))}};
	if (pointer) {
		// Maniac Patch (Change Condition): 3, the hero in a variable pointer
		targets.push_back({3, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Variable pointer")), Flag::Maniac});
	}
	Fields list = fields(
		section(group),
		choice("target", index, {}, targets).radio(),
		ref(Kind::Actor, "actor", index + 1).when("target", {1}).inlined(),
		variable("actorVariable", index + 1).when("target", {2}).inlined());
	if (pointer) {
		append(list, variable("actorPointer", index + 1).when("target", {3}).inlined().maniac());
	}
	return list;
}

Item pointerItem() {
	return {2, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Variable pointer")), Flag::Maniac};
}

Fields valueOperand(const char* id, Label group, int index, int minimum, int maximum) {
	const char* operand = name(id, "Operand");
	return fields(
		section(group),
		choice(operand, index, {}, {
			{0, in("ValueOperandWidget", QT_TRANSLATE_NOOP("ValueOperandWidget", "Constant"))},
			{1, in("ValueOperandWidget", QT_TRANSLATE_NOOP("ValueOperandWidget", "By Variable"))},
			pointerItem()}).radio(),
		number(id, index + 1, {}, minimum, maximum).when(operand, {0}).inlined(),
		variable(name(id, "Variable"), index + 1).when(operand, {1}).inlined(),
		variable(name(id, "Pointer"), index + 1).when(operand, {2}).inlined().maniac());
}

Fields entryOperand(Kind kind, const char* id, Label group, int index, bool pointer) {
	const char* operand = name(id, "Operand");
	Items items = {
		{0, in("OperandWidget", QT_TRANSLATE_NOOP("OperandWidget", "Specific"))},
		{1, in("OperandWidget", QT_TRANSLATE_NOOP("OperandWidget", "By Variable"))}};
	Fields list = fields(
		section(group),
		choice(operand, index, {}, pointer ? items + Items{pointerItem()} : items).radio(),
		ref(kind, id, index + 1).when(operand, {0}).inlined(),
		variable(name(id, "Variable"), index + 1).when(operand, {1}).inlined());
	if (pointer) {
		append(list, variable(name(id, "Pointer"), index + 1).when(operand, {2}).inlined().maniac());
	}
	return list;
}

Fields switchOperand(Label group, int index) {
	return fields(
		section(group),
		choice("switchOperand", index, {}, {
			{0, in("OperationOperandWidget", QT_TRANSLATE_NOOP("OperationOperandWidget", "Specific"))},
			{1, in("OperationOperandWidget", QT_TRANSLATE_NOOP("OperationOperandWidget", "Range"))},
			{2, in("OperationOperandWidget", QT_TRANSLATE_NOOP("OperationOperandWidget", "By Variable"))}}).radio(),
		ref(Kind::Switch, "switch", index + 1).when("switchOperand", {0}).inlined(),
		// the first and last switch of the range
		number("first", index + 1, in("OperationOperandWidget", QT_TRANSLATE_NOOP("OperationOperandWidget", "From")), 1, 9999)
			.withDefault(1).when("switchOperand", {1}).inlined(),
		number("last", index + 2, in("OperationOperandWidget", QT_TRANSLATE_NOOP("OperationOperandWidget", "To")), 1, 9999)
			.withDefault(1).when("switchOperand", {1}).inlined(),
		variable("switchVariable", index + 1).when("switchOperand", {2}).inlined());
}

Fields timerOperand(Label group, int index) {
	return fields(
		section(group),
		choice("timeOperand", index, {}, {
			{0, in("TimerOperandWidget", QT_TRANSLATE_NOOP("TimerOperandWidget", "Constant"))},
			{1, in("TimerOperandWidget", QT_TRANSLATE_NOOP("TimerOperandWidget", "By Variable"))},
			pointerItem()}).radio(),
		time("time", index + 1).when("timeOperand", {0}).inlined(),
		variable("timeVariable", index + 1).when("timeOperand", {1}).inlined(),
		variable("timePointer", index + 1).when("timeOperand", {2}).inlined().maniac());
}

F audioFile(const char* folder) {
	return file("file", in("MediaAudioWidget", QT_TRANSLATE_NOOP("MediaAudioWidget", "File")), folder).with(Flag::Off);
}

F fadeIn(int index) {
	return number("fadeIn", index, in("MediaAudioWidget", QT_TRANSLATE_NOOP("MediaAudioWidget", "Fade-in Time")), 0, 10000)
		.withSuffix(in("MediaAudioWidget", QT_TRANSLATE_NOOP("MediaAudioWidget", " ms"))).withStep(1000);
}

Fields audio(int volume) {
	return fields(
		number("volume", volume, in("MediaAudioWidget", QT_TRANSLATE_NOOP("MediaAudioWidget", "Volume")), 0, 100)
			.withDefault(100).withSuffix(in("MediaAudioWidget", QT_TRANSLATE_NOOP("MediaAudioWidget", " %"))),
		number("tempo", volume + 1, in("MediaAudioWidget", QT_TRANSLATE_NOOP("MediaAudioWidget", "Tempo")), 50, 150)
			.withDefault(100).withSuffix(in("MediaAudioWidget", QT_TRANSLATE_NOOP("MediaAudioWidget", " %"))),
		number("balance", volume + 2, in("MediaAudioWidget", QT_TRANSLATE_NOOP("MediaAudioWidget", "Balance")), 0, 100)
			.withDefault(50));
}

Fields location(int mode, int map, int x, int y, int modeBits, bool pointer) {
	Fields list = fields(section(in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Location"))));
	if (mode >= 0) {
		// radio buttons under the title, as RPG Maker 2003
		Items items = {
			{0, in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Specific Location"))},
			{1, in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Location Referenced from Variables"))}};
		if (pointer) {
			items.push_back({2, in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Location Referenced from Variable Pointers")),
				Flag::Maniac});
		}
		append(list, choice("locationMode", mode, {}, items).bitsAt(0, modeBits).radio());
	}
	const char* link = map >= 0 ? "map" : nullptr;
	Fields given;
	append(given, field(Kind::Location, "location", StringIndex, {}).withLink(link));
	if (map >= 0) {
		append(given, ref(Kind::Map, "map", map, in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Map"))).hidden());
	}
	append(given, field(Kind::MapX, "x", x, in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "X Coordinate")))
		.withRange(0, 9999).withLink(link).hidden());
	append(given, field(Kind::MapY, "y", y, in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Y Coordinate")))
		.withRange(0, 9999).withLink(link).hidden());
	if (mode < 0) {
		append(list, given);
		return list;
	}
	append(list, onlyWhen(given, "locationMode", {0}));
	// any other mode reads the variables
	Fields variables;
	if (map >= 0) {
		append(variables, variable("mapVariable", map, in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Map ID Stored in"))));
	}
	append(variables, variable("xVariable", x, in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "X Coordinate Stored in"))));
	append(variables, variable("yVariable", y, in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Y Coordinate Stored in"))));
	for (auto& one : variables) {
		one.visible.push_back({"locationMode", {0}, true});
	}
	append(list, variables);
	return list;
}

F facing(int index, bool labelled) {
	return choice("facing", index, labelled ? in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Facing")) : Label(), {
		{0, in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Retain Facing"))},
		{1, in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Up"))},
		{2, in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Right"))},
		{3, in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Down"))},
		{4, in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Left"))}}).radio().rpg2003();
}

Items locationCharacters() {
	return {
		{10005, in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "This Event"))},
		{10001, in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Hero"))},
		{10002, in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Boat"))},
		{10003, in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Ship"))},
		{10004, in("LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Airship"))}};
}

Items pictureCharacters() {
	return {
		{10001, in("PictureWidget", QT_TRANSLATE_NOOP("PictureWidget", "Hero"))},
		{10002, in("PictureWidget", QT_TRANSLATE_NOOP("PictureWidget", "Boat"))},
		{10003, in("PictureWidget", QT_TRANSLATE_NOOP("PictureWidget", "Ship"))},
		{10004, in("PictureWidget", QT_TRANSLATE_NOOP("PictureWidget", "Airship"))},
		{10005, in("PictureWidget", QT_TRANSLATE_NOOP("PictureWidget", "This Event"))}};
}

Items transitions(bool show) {
	const auto t = [](const char* text) { return in("ScreenTransitionWidget", text); };
	Items items = show ? Items{
		{0, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Fade In"))},
		{1, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Reconstitute Blocks"))},
		{2, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Unwipe Downward"))},
		{3, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Unwipe Upward"))}}
	: Items{
		{0, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Fade Out"))},
		{1, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Remove Blocks"))},
		{2, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Wipe Downward"))},
		{3, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Wipe Upward"))}};
	items = items + Items{
		{4, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Venetian Blinds"))},
		{5, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Vertical Blinds"))},
		{6, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Horizontal Blinds"))},
		{7, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Receding Square"))},
		{8, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Expanding Square"))},
		{9, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Screen Moves Up"))},
		{10, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Screen Moves Down"))},
		{11, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Screen Moves Left"))},
		{12, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Screen Moves Right"))}};
	items = items + (show ? Items{
		{13, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Vertical Unify"))},
		{14, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Horizontal Unify"))},
		{15, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Unify Quadrants"))},
		{16, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Zoom Out"))}}
	: Items{
		{13, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Vertical Division"))},
		{14, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Horizontal Division"))},
		{15, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Quadrasection"))},
		{16, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Zoom In"))}});
	return items + Items{
		{17, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Mosaic"))},
		{18, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Waver Screen"))},
		{19, t(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Instantaneous"))}};
}

F monster(const char* id, int index) {
	return choice(id, index, {}, numbered(in("SceneCommandWidget", QT_TRANSLATE_NOOP("SceneCommandWidget", "Monster %1")), 8, 0));
}

Label maniac(const char* text, int number) {
	return in("ManiacCommandWidget", text, number);
}

Modes numberModes() {
	return {{0, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Constant")), Kind::Number},
		{1, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Variable")), Kind::Variable},
		{2, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Variable pointer")), Kind::Variable}};
}

Modes targetModes() {
	return {{0, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Variable")), Kind::Variable},
		{1, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Variable pointer")), Kind::Variable}};
}

Modes stringModes() {
	return {{0, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Text")), Kind::String},
		{1, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "String")), Kind::StringId},
		{2, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "String pointer")), Kind::Variable}};
}

Modes operator+(Modes first, const Modes& second) {
	first.insert(first.end(), second.begin(), second.end());
	return first;
}

F mode(const char* id, Label label, int index, int slot, const Modes& modes) {
	Items items;
	for (const auto& one : modes) {
		items.push_back({one.mode, one.label});
	}
	auto result = choice(id, index, label, std::move(items));
	if (slot >= 0) {
		result.bitsAt(slot * 4, 4);
	}
	return result;
}

Fields modeValue(const char* id, const char* modeId, int index, int minimum, int maximum, const Modes& modes,
	Label label) {
	std::vector<Kind> kinds;
	for (const auto& one : modes) {
		if (std::find(kinds.begin(), kinds.end(), one.kind) == kinds.end()) {
			kinds.push_back(one.kind);
		}
	}
	Fields list;
	for (Kind kind : kinds) {
		std::vector<int> values;
		for (const auto& one : modes) {
			if (one.kind == kind) {
				values.push_back(one.mode);
			}
		}
		F value;
		switch (kind) {
			case Kind::Number:
				value = number(id, index, {}, minimum, maximum);
				break;
			case Kind::Variable:
				value = variable(name(id, "Variable"), index);
				break;
			case Kind::StringId:
				value = number(name(id, "String"), index, {}, 0, 99999);
				value.kind = Kind::StringId;
				break;
			default:
				// the text is the string of the command
				value = string(name(id, "Text"));
				break;
		}
		if (label.isEmpty()) {
			value.inlined();
		}
		value.label = label;
		if (kinds.size() > 1) {
			value.when(modeId, values);
		}
		list.push_back(value);
	}
	return list;
}

Fields value(const char* id, Label label, int modeIndex, int slot, int index,
	int minimum, int maximum, const Modes& modes) {
	const char* modeId = name(id, "Mode");
	return fields(mode(modeId, label, modeIndex, slot, modes), modeValue(id, modeId, index, minimum, maximum, modes));
}

Items battleTargets() {
	return {{0, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Hero"))},
		{1, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Party member"))},
		{2, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Entire party"))},
		{3, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Enemy"))},
		{4, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "All enemies"))}};
}

Items layers() {
	return {{0, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Lower layer"))},
		{1, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Upper layer"))}};
}

Fields modal(F value, int modeIndex, int slot, const Modes& modes, int index) {
	const char* modeId = name(value.id, "Mode");
	value.mode = modeId;
	// shown with the value: its default written with it (the parameter of
	// the mode has other uses where the value is not shown)
	F modeField = mode(modeId, value.label, modeIndex, slot, modes).hidden().maniac().extension();
	modeField.visible = value.visible;
	modeField.enabled = value.enabled;
	Fields list = fields(modeField, value);
	std::vector<Kind> kinds;
	for (const auto& one : modes) {
		if (one.mode != 0 && std::find(kinds.begin(), kinds.end(), one.kind) == kinds.end()) {
			kinds.push_back(one.kind);
		}
	}
	for (Kind kind : kinds) {
		std::vector<int> values;
		for (const auto& one : modes) {
			if (one.mode != 0 && one.kind == kind) {
				values.push_back(one.mode);
			}
		}
		const int at = index >= 0 ? index : value.index;
		F other = kind == Kind::StringId ? field(Kind::StringId, name(value.id, "String"), at, value.label).withRange(0, 99999).withDefault(1)
			: kind == Kind::Switch ? ref(Kind::Switch, name(value.id, "Switch"), at, value.label)
			: variable(name(value.id, "Variable"), at, value.label);
		other.replaces = value.id;
		other.visible = value.visible;
		other.enabled = value.enabled;
		append(list, other.when(modeId, values).hidden().maniac().extension());
	}
	return list;
}

Fields modalNumber(F value, int modeIndex, int slot) {
	return modal(std::move(value), modeIndex, slot, numberModes());
}

Fields modalText(F value, int modeIndex, int slot, int index) {
	return modal(std::move(value), modeIndex, slot, stringModes(), index);
}

Fields withModes(const Fields& list, int modes, int string) {
	Fields result;
	int slot = 0;
	for (const auto& one : list) {
		if (!one.hasValue()) {
			append(result, one);
			continue;
		}
		F value;
		static_cast<Field&>(value) = one;
		append(result, one.usesString() ? modalText(value, modes, slot, string) : modalNumber(value, modes, slot));
		++slot;
	}
	return result;
}

F stringId(const char* id, int index, Label label) {
	return field(Kind::StringId, id, index, label).withRange(0, int32Max);
}

namespace {
Label resolve(Label label, const char* context) {
	if (!label.isEmpty() && !label.context) {
		label.context = context;
	}
	return label;
}

/** Logs the ids in the rules of the fields that no field of the schema has: a
 *  condition on one never holds, its field is never shown or enabled */
void checkRules(const Schema& schema) {
	for (const auto& one : schema.fields) {
		const auto check = [&](const char* rule, const char* id) {
			if (id && !schema.field(id)) {
				qCritical("Command schema %d (%s): the field \"%s\" (parameter %d) refers to the unknown field \"%s\" (%s)",
					static_cast<int>(schema.code), schema.title.text ? schema.title.text : "", one.id, one.index, id, rule);
			}
		};
		for (const auto& condition : one.visible) {
			check("visible", condition.field);
		}
		for (const auto& condition : one.enabled) {
			check("enabled", condition.field);
		}
		if (one.kind != Kind::Sample) {
			// the link of a sample is its style
			check("link", one.link);
		}
		check("mode", one.mode);
		check("replaces", one.replaces);
		check("relabels", one.relabels);
	}
}
}

void Table::add(Code code, const char* context, Label title, Fields list, Flags flags, bool custom) {
	Schema schema;
	schema.code = code;
	schema.title = resolve(title, context);
	schema.fields = std::move(list);
	schema.flags = flags;
	schema.custom = custom;
	// the notes get ids of their own, for their rules
	static const char* const notes[] = {"note1", "note2", "note3", "note4", "note5", "note6", "note7", "note8",
		"note9", "note10", "note11", "note12", "note13", "note14", "note15", "note16"};
	size_t note = 0;
	for (auto& one : schema.fields) {
		if (one.kind == Kind::Note && !*one.id && note < std::size(notes)) {
			one.id = notes[note++];
		}
		one.label = resolve(one.label, context);
		one.suffix = resolve(one.suffix, context);
		for (auto& item : one.items) {
			item.text = resolve(item.text, context);
		}
		if (one.maniacMinimum == 0 && one.maniacMaximum == 0) {
			// the Maniac Patch takes any int32 where RPG Maker takes the
			// values of its variables
			constexpr int variables = 9999999;
			one.maniacMinimum = one.minimum <= -variables ? std::numeric_limits<int32_t>::min() : one.minimum;
			one.maniacMaximum = one.maximum >= variables ? std::numeric_limits<int32_t>::max() : one.maximum;
		}
	}
	checkRules(schema);
	m_schemas.push_back(std::move(schema));
}

void Table::custom(Code code, const char* context, Label title, Fields list, Flags flags) {
	add(code, context, title, std::move(list), flags, true);
}

std::vector<Schema> Table::take() {
	return std::move(m_schemas);
}
}
