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
#include "defines.h"
#include <algorithm>

namespace CommandSchema::Dsl {
namespace {
Items maniacOrigins() {
	return {{0, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Center"))}, {1, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Top left"))},
		{2, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Bottom left"))}, {3, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Top right"))},
		{4, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Bottom right"))}, {5, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Top"))},
		{6, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Bottom"))}, {7, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Left"))},
		{8, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Right"))}};
}

/** A constant or a variable holding it (no pointer) */
Modes constantOrVariable() {
	return {{0, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Constant")), Kind::Number},
		{1, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Variable")), Kind::Variable}};
}

/** A string variable: its number, or the number in a variable */
Modes stringIdModes() {
	return {{0, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "String")), Kind::StringId},
		{1, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "String pointer")), Kind::Variable}};
}

/** The string variables of the fields up to the largest int32, from minimum */
Fields anyString(Fields list, int minimum = 0) {
	for (auto& one : list) {
		if (one.kind == Kind::StringId) {
			one.minimum = minimum;
			one.maximum = int32Max;
			one.defaultValue = std::max(one.defaultValue, minimum);
		}
	}
	return list;
}

/** The texts typed in the fields name a file of a folder of the project: shown and written as such a name */
Fields fileText(Fields list, const char* folder) {
	for (auto& one : list) {
		if (one.kind == Kind::String) {
			one.folder = folder;
		}
	}
	return list;
}

/** A mode and its value, an int32 by default */
Fields int32Value(const char* id, Label label, int modeIndex, int slot, int index, const Modes& modes = numberModes(),
	int minimum = int32Min, int maximum = int32Max) {
	return anyString(value(id, label, modeIndex, slot, index, minimum, maximum, modes));
}

/** X, Y, width and height (int32s), their modes in the nibbles first.. of modeIndex */
Fields maniacArea(const char* prefix, int modeIndex, int first, int index) {
	return fields(
		int32Value(name(prefix, "X"), maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "X")), modeIndex, first, index),
		int32Value(name(prefix, "Y"), maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Y")), modeIndex, first + 1, index + 1),
		int32Value(name(prefix, "Width"), maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Width")), modeIndex, first + 2, index + 2),
		int32Value(name(prefix, "Height"), maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Height")), modeIndex, first + 3, index + 3));
}

/** A picture number given by a mode */
Fields pictureNumber(const char* id, int modeIndex, int slot, int index) {
	return int32Value(id, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Picture No.")), modeIndex, slot, index, numberModes(), 1, int32Max);
}

/** The constant of a value written when its fields are shown */
Fields startingAt(Fields list, int constant) {
	for (auto& one : list) {
		if (one.kind == Kind::Number) {
			one.defaultValue = constant;
		}
	}
	return list;
}

/** A tile by its ID in the map, given by a mode: a constant is chosen in the
 *  chipset, on the layer of the field layer */
Fields tileValue(const char* id, Label label, int modeIndex, int slot, int index, const char* layer) {
	Fields list = int32Value(id, label, modeIndex, slot, index);
	for (auto& one : list) {
		if (one.kind == Kind::Number) {
			one.kind = Kind::Tile;
			one.link = layer;
			one.flags |= Flag::TileId;
		}
	}
	return list;
}

/** An entry of the database (kind, after the entries specials), or its ID
 *  in a variable or a variable pointer: the mode in the nibble slot of
 *  modeIndex, the value on its row */
Fields entryValue(const char* id, Label label, int modeIndex, int slot, int index, Kind kind, Label entry, Items specials = {}) {
	const char* modeId = name(id, "Mode");
	auto given = ref(kind, id, index).withItems(specials).inlined().when(modeId, {0});
	if (!specials.empty()) {
		given.withDefault(specials.front().value);
	}
	return fields(
		mode(modeId, label, modeIndex, slot, {{0, entry, kind},
			{1, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Variable")), Kind::Variable},
			{2, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Variable pointer")), Kind::Variable}}),
		given,
		variable(name(id, "Variable"), index).inlined().when(modeId, {1, 2}));
}

/** Control Self Variable: the owner of switches, variables and strings (the
 *  game, or an event: its own ones) in the nibble slot of parameter 0, the
 *  modes of its event (index) and map (index + 1) in the next nibbles */
Fields selfOwner(const char* id, Label label, int slot, int index) {
	return fields(
		choice(id, 0, label, {
			{0, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "The game"))},
			{1, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Common event"))},
			{2, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Map event"))},
			{3, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Current event"))},
			{4, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Calling event"))}}).bitsAt(slot * 4, 4),
		onlyWhen(entryValue(name(id, "CommonEvent"), maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Common event")), 0, slot + 1, index,
			Kind::CommonEvent, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Common event"))), id, {1}),
		onlyWhen(startingAt(int32Value(name(id, "Event"), maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Event (10005: this event)")),
			0, slot + 1, index, numberModes(), 1, int32Max), 10005), id, {2}),
		onlyWhen(entryValue(name(id, "Map"), maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Map")), 0, slot + 2, index + 1,
			Kind::Map, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Map"))), id, {2}));
}
}

// Maniac Patch: the layouts EasyRPG Player reads, else those of the EasyRPG
// wiki, of the Maniac Patch's own documents, editor dialogs and TPC; the
// titles of the palette
// The windows are laid out as those of the patch's editor (rpg2003.exe and
// cmdcs.dll): the same groups in the same order, and what it lists beside its
// fields (the variables a command writes, the keys, the layers)
void addManiac(Table& table) {
	const char* context = "ManiacCommandWidget";
	// what the variables of a command get, numbered from its first one
	const char* variables = QT_TRANSLATE_NOOP("ManiacCommandWidget", "Variables, from the First (0)");

	// Get Save Info: the mode of the slot in nibble 0, 16: the name of the
	// first member to a string variable
	table.add(Code::Maniac_GetSaveInfo, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Get Save Info")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Save File")),
		int32Value("slot", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Save slot"), 0, 0, 1, constantOrVariable()),
		below(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Date and Time")),
			variable("date", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Date (YYMMDD)")),
			variable("time", 3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Time (HHMMSS)")))),
		below(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "First Member")),
			variable("level", 4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Level")),
			variable("hp", 5, QT_TRANSLATE_NOOP("ManiacCommandWidget", "HP")),
			check("storeName", 0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Name in a string")).bit(4),
			stringId("name", 6).withDefault(1).enabledUnless("storeName", {0}).inlined())),
		beside(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Faces as Pictures (0: none)")),
			// one mode for the four picture numbers
			mode("faceMode", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Picture numbers"), 7, -1, constantOrVariable()),
			modeValue("face1", "faceMode", 8, 0, int32Max, constantOrVariable(), maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Face %1"), 1)),
			modeValue("face2", "faceMode", 9, 0, int32Max, constantOrVariable(), maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Face %1"), 2)),
			modeValue("face3", "faceMode", 10, 0, int32Max, constantOrVariable(), maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Face %1"), 3)),
			modeValue("face4", "faceMode", 11, 0, int32Max, constantOrVariable(), maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Face %1"), 4))))
	), Flag::Maniac);

	// Save Game
	table.add(Code::Maniac_Save, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Save Game")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Save File")),
		int32Value("slot", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Save slot"), 0, -1, 1, constantOrVariable(), 1, int32Max),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Options")),
		check("storeResult", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Store the result in")),
		variable("result", 3).enabledUnless("storeResult", {0}).inlined()
	), Flag::Maniac);

	// Load Game
	table.add(Code::Maniac_Load, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Load Game")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Save File")),
		int32Value("slot", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Save slot"), 0, -1, 1, constantOrVariable(), 1, int32Max),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Options")),
		check("skipCheck", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Do not check that the save exists")),
		check("noBlackout", 3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Do not black out the screen"))
	), Flag::Maniac);

	// Get Mouse Position: parameter 2 unused
	table.add(Code::Maniac_GetMousePosition, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Get Mouse Position")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Store In")),
		variable("x", 0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "X")),
		variable("y", 1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Y")),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Options")),
		check("ignoreRatio", 3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Ignore the window size ratio"))
	), Flag::Maniac);

	// Set Mouse Position: not run by EasyRPG Player, the layout of the wiki (one mode for both)
	table.add(Code::Maniac_SetMousePosition, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Set Mouse Position")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Position")),
		mode("mode", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Given as"), 0, 0, constantOrVariable()),
		modeValue("x", "mode", 1, int32Min, int32Max, constantOrVariable(), QT_TRANSLATE_NOOP("ManiacCommandWidget", "X")),
		modeValue("y", "mode", 2, int32Min, int32Max, constantOrVariable(), QT_TRANSLATE_NOOP("ManiacCommandWidget", "Y")),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Options")),
		check("ignoreRatio", 3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Ignore the window size ratio"))
	), Flag::Maniac);

	// Show String Picture: its string holds the text, the system graphic and
	// the font, each after its mode + 1 ("\x01text\x01system\x01font")
	table.custom(Code::Maniac_ShowStringPicture, "ManiacShowStringPictureWidget",
		palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Show String Picture")), fields(
		section(QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Text")),
		string("text", QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Text")),
		// the string of the text when its mode (in the string) is not 0
		stringId("textId", 22),
		section(QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Font")),
		value("fontSize", QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Size"), 0, 5, 20, 0, int32Max),
		number("letterSpacing", 14, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Letter spacing"), 0, 255).bitsAt(8, 8),
		number("lineSpacing", 14, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Line spacing"), 0, 255).bitsAt(16, 8),
		check("bold", 13, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Bold")).bit(15),
		check("noShadow", 13, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "No shadow")).bit(14),
		check("noGradient", 13, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "No gradient")).bit(13),
		section(QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Window")),
		mode("sizeMode", QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Size given as"), 0, 4, numberModes()),
		modeValue("width", "sizeMode", 18, 0, int32Max, numberModes(), QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Width (0: fit the text)")),
		modeValue("height", "sizeMode", 19, 0, int32Max, numberModes(), QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Height (0: fit the text)")),
		choice("background", 13, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Background"), {
			{0, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "None")},
			{1, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Stretched")},
			{2, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Tiled")}}).bitsAt(8, 4),
		check("translucent", 14, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Translucent background")).bit(0),
		check("noFrame", 13, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "No frame")).bit(12),
		check("noPadding", 13, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "No padding")).bit(16),
		section(QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Picture")),
		value("picture", QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Picture No."), 0, 0, 1, 1, int32Max),
		mode("positionMode", QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Position given as"), 0, 1, numberModes()),
		modeValue("x", "positionMode", 2, int32Min, int32Max, numberModes(), QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "X")),
		modeValue("y", "positionMode", 3, int32Min, int32Max, numberModes(), QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Y")),
		choice("origin", 0, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Origin"), {
			{0, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Center")}, {1, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Top left")},
			{2, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Bottom left")}, {3, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Top right")},
			{4, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Bottom right")}, {5, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Top")},
			{6, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Bottom")}, {7, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Left")},
			{8, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Right")}}).bitsAt(24, 4),
		check("scroll", 13, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Scrolls with the map")).bit(0),
		number("mapLayer", 15, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Map layer"), 0, 10),
		number("battleLayer", 16, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Battle layer"), 0, 10),
		section(QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Magnification and Transparency")),
		value("magnification", QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Magnification (%)"), 0, 2, 4, 0, int32Max),
		check("separateHeight", 0, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Height magnified apart")).bit(28),
		// the mode of the height: the 3 highest bits, after this flag
		mode("heightMode", QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Height (%)"), 0, -1, numberModes())
			.bitsAt(29, 3).enabledUnless("separateHeight", {0}),
		modeValue("heightMagnification", "heightMode", 23, 0, int32Max, numberModes()),
		value("transparency", QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Transparency (%)"), 0, 3, 5, 0, 100),
		section(QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Options")),
		check("eraseOnMapChange", 17, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Erased when the map changes")).bit(0),
		check("eraseOnBattleEnd", 17, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Erased when the battle ends")).bit(1),
		check("tint", 17, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Affected by Tint Screen")).bit(4),
		check("flash", 17, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Affected by Flash Screen")).bit(5),
		check("shake", 17, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Affected by Shake Screen")).bit(6),
		section(QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Color")),
		number("red", 6, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Red (%)"), 0, 200),
		number("green", 7, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Green (%)"), 0, 200),
		number("blue", 8, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Blue (%)"), 0, 200),
		number("saturation", 9, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Saturation (%)"), 0, 200),
		choice("blend", 12, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Blending"), {
			{0, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Normal")},
			{1, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Multiply")},
			{2, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Additive")},
			{3, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Overlay")}}).bitsAt(0, 4),
		check("flipX", 12, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Flip horizontally")).bit(4),
		check("flipY", 12, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Flip vertically")).bit(5),
		section(QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Effect")),
		choice("effect", 10, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Effect"), {
			{0, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "None")},
			{1, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Rotation")},
			{2, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Wave")},
			{3, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Fixed angle")}}),
		number("power", 11, QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Power"), int32Min, int32Max).when("effect", {1, 2}),
		onlyWhen(int32Value("angle", QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Angle"), 13, 6, 11), "effect", {3}),
		onlyWhen(int32Value("divisor", QT_TRANSLATE_NOOP("ManiacShowStringPictureWidget", "Divided by"), 13, 7, 21), "effect", {3})
	), Flag::Maniac);

	// Get Picture Info
	table.add(Code::Maniac_GetPictureInfo, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Get Picture Info")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Information")),
		choice("info", 1, {}, {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Position and original size")},
			{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Current position and size")},
			{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Target position and size")},
			{3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Pixels")}}).inColumns(1),
		below(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Picture")),
			pictureNumber("picture", 0, 0, 3))),
		// pixels: an area of the picture, written from a variable on
		below(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Area")),
			onlyWhen(maniacArea("pixel", 0, 1, 4), "info", {3}))),
		beside(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Position Of")),
			choice("origin", 2, {}, {
				{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Center")},
				{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Top left")},
				{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Edges (left, top, right, bottom)")}}).inColumns(1).when("info", {0, 1, 2}))),
		below(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Options")),
			check("effects", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "With the effects (tone, flash...)")).bit(0).when("info", {3}),
			check("ignoreAlpha", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Ignore alpha")).bit(1).when("info", {3}))),
		// four variables, named after the position asked
		below(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Store In")),
			onlyWhen(fields(
				variable("storeX", 4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Center X")).when("origin", {0}),
				variable("storeLeftX", 4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "X")).relabeling("storeX").when("origin", {1}),
				variable("storeLeft", 4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Left")).relabeling("storeX").when("origin", {2}),
				variable("storeY", 5, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Center Y")).when("origin", {0}),
				variable("storeTopY", 5, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Y")).relabeling("storeY").when("origin", {1}),
				variable("storeTop", 5, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Top")).relabeling("storeY").when("origin", {2}),
				variable("storeWidth", 6, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Width")).when("origin", {0, 1}),
				variable("storeRight", 6, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Right")).relabeling("storeWidth").when("origin", {2}),
				variable("storeHeight", 7, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Height")).when("origin", {0, 1}),
				variable("storeBottom", 7, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Bottom")).relabeling("storeHeight").when("origin", {2})), "info", {0, 1, 2}),
			onlyWhen(value("pixels", QT_TRANSLATE_NOOP("ManiacCommandWidget", "First variable"), 0, 5, 8, 1, int32Max, targetModes()), "info", {3})))
	), Flag::Maniac);

	// Control Battle
	table.add(Code::Maniac_ControlBattle, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Control Battle")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "When")),
		choice("hook", 0, {}, {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "ATB gauge increases")},
			{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Damage pops up")},
			{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Targets are chosen")},
			{3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "A condition changes")},
			{4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "A parameter changes")}}).inColumns(1),
		below(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Common Event")),
			entryValue("commonEvent", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Common event"), 1, -1, 2, Kind::CommonEvent,
				maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Common event")),
				{{0, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "(None)"))}}),
			variable("variable", 3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "First variable")))),
		beside(fields(
			section(variables),
			note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "0: side (0: party, 1: enemies)\n1: place in its group\n2: gauge\n"
				"3: increase (can be changed)")).when("hook", {0}),
			note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "0: side (0: party, 1: enemies)\n1: place in its group\n2: X\n3: Y\n"
				"4: kind (0: damage, 1: healing, 2: miss)\n5: value")).when("hook", {1}),
			note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "0: side of the user (0: party, 1: enemies)\n1: its place in its group\n"
				"2: action (0: basic, 1: skill, 2: transformation, 3: item)\n3: number of the action\n4: kind of target\n"
				"5: place of the target (can be changed)")).when("hook", {2}),
			note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "0: side (0: party, 1: enemies)\n1: place in its group\n2: condition")).when("hook", {3}),
			note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "0: side (0: party, 1: enemies)\n1: place in its group\n2: X\n3: Y\n"
				"4: parameter (3: MP, 4: attack, 5: defense, 6: mind, 7: agility)\n5: value")).when("hook", {4})))
	), Flag::Maniac);

	// Control ATB Gauge
	table.add(Code::Maniac_ControlAtbGauge, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Control ATB Gauge")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Target")),
		choice("target", 0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Target"), battleTargets()),
		onlyWhen(int32Value("targetId", QT_TRANSLATE_NOOP("ManiacCommandWidget", "ID or position"), 1, -1, 2), "target", {0, 1, 3}),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Operation")),
		choice("operation", 3, {}, {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Set")},
			{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Increase")},
			{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Decrease")}}).radio(),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Value")),
		choice("unit", 4, {}, {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Points")},
			{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Percent of the gauge")}}).radio(),
		int32Value("value", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Value"), 5, -1, 6)
	), Flag::Maniac);

	// Change Battle Commands Ex
	table.add(Code::Maniac_ChangeBattleCommandEx, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Change Battle Commands Ex")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Hero Commands")),
		check("row", 0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Enable Row")).with(Flag::Inverted),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Party Commands")),
		check("fight", 1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Enable Fight")).bit(0).with(Flag::Inverted),
		check("auto", 1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Enable Auto Battle")).bit(1).with(Flag::Inverted),
		check("escape", 1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Enable Escape")).bit(2).with(Flag::Inverted),
		check("win", 1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Enable Win")).bit(3),
		check("lose", 1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Enable Lose")).bit(4)
	), Flag::Maniac);

	// Get Battle Info
	table.add(Code::Maniac_GetBattleInfo, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Get Battle Info")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Target")),
		choice("target", 0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Target"), battleTargets()),
		onlyWhen(int32Value("targetId", QT_TRANSLATE_NOOP("ManiacCommandWidget", "ID or position"), 2, -1, 3), "target", {0, 1, 3}),
		below(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Information")),
			choice("info", 1, {}, {
				{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Parameter changes")},
				{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Conditions")},
				{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Attribute resistances")},
				{3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Position and state")}}).inColumns(1).when("target", {0, 1, 3}),
			choice("groupInfo", 1, {}, {
				{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Members")},
				{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Members alive")},
				{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Members able to act")}}).inColumns(1).when("target", {2, 4}))),
		below(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Store In")),
			variable("variable", 4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "First variable")))),
		beside(fields(
			section(variables),
			onlyWhen(fields(
				note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "0: attack\n1: defense\n2: mind\n3: agility")).when("info", {0}),
				note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "0: number of conditions of the database\n1...: per condition, the turns since it was given "
					"(0: not given)")).when("info", {1}),
				note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "0: number of attributes of the database\n"
					"1...: per attribute, the resistance (0: lowered, 1: normal, "
					"2: raised)")).when("info", {2}),
				note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "0: X\n1: Y\n2: can act (0, 1)\n3: defends (0, 1)\n4: charged (0, 1)\n"
					"5: visible (0, 1)")).when("info", {3})),
				"target", {0, 1, 3}),
			note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "0: number of these members")).when("target", {2, 4})))
	), Flag::Maniac);

	// Control Variable Array: the modes of A, the length and B in nibbles 0-2
	table.add(Code::Maniac_ControlVarArray, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Control Variable Array")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Operation")),
		choice("operation", 0, {}, {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Copy A to B")}, {22, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Copy B to A")},
			{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Swap")},
			{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Sort ascending")}, {3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Sort descending")},
			{4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Shuffle")},
			{21, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Reverse")}, {5, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Enumerate")},
			{20, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Fill with a value")},
			{17, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Sort ascending, B in step")},
			{18, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Sort descending, B in step")},
			{19, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Shuffle, B in step")},
			{6, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Add B")}, {7, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Subtract B")},
			{8, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Multiply by B")},
			{9, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Divide by B")}, {10, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Modulo B")},
			{16, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Dereference B (A = V[B])")},
			{11, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Bitwise OR")}, {12, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Bitwise AND")},
			{13, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Bitwise XOR")},
			{14, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Shift left")}, {15, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Shift right")}}).inColumns(4),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Variable Arrays")),
		value("arrayA", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Array A from"), 1, 0, 2, 1, int32Max, targetModes()),
		// the mode of B is the one of the first value
		onlyWhen(value("arrayB", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Array B from"), 1, 2, 4, 1, int32Max, targetModes()),
			"operation", {0, 1, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 22}),
		onlyWhen(int32Value("start", QT_TRANSLATE_NOOP("ManiacCommandWidget", "First value"), 1, 2, 4), "operation", {5}),
		onlyWhen(int32Value("fill", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Value"), 1, 2, 4), "operation", {20}),
		int32Value("length", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Length"), 1, 1, 3),
		note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "In step: B gets the moves of A (each value of B stays with the one of A at its "
			"place).")).when("operation", {17, 18, 19})
	), Flag::Maniac);

	// Key Input Processing Ex: 0 reads the keys of the list with the keys
	// given to the joypad buttons, 1 without them. The assignment: 16
	// variables, the key given to each button of the joypad
	table.add(Code::Maniac_KeyInputProcEx, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Key Input Processing Ex")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Operation")),
		choice("operation", 0, {}, {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Keyboard keys (with the joypad assignment)")},
			{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Keyboard keys (without the joypad assignment)")},
			{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "One key, by its code")},
			{3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Joypad buttons")},
			{4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Get the joypad assignment")},
			{5, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Set the joypad assignment")}}).inColumns(1),
		below(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Variables")),
			onlyWhen(value("key", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Virtual key code"), 2, -1, 3, 0, 255), "operation", {2}),
			variable("variable", 1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Store in (from)")).unless("operation", {5}),
			variable("source", 1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Read from (from)")).relabeling("variable").when("operation", {5}))),
		beside(fields(
			section(variables),
			note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "0-25: A to Z\n26-35: 0 to 9\n36: Left\n37: Up\n38: Right\n39: Down\n40: Enter\n"
				"41: Shift\n42: Ctrl\n"
				"43: Alt\n44: Space\n45: left mouse button\n46: right mouse button\n47: middle mouse button\n48: wheel up\n"
				"49: wheel down")).when("operation", {0, 1}),
			note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "0: Left\n1: Up\n2: Right\n3: Down\n4-15: buttons 1 to 12")).when("operation", {3, 4, 5}))),
		below(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Assigned Key (-1: none)")),
			note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "0-25: A to Z\n26-35: 0 to 9\n36: Left\n37: Up\n38: Right\n39: Down\n40: Enter\n"
				"41: Shift\n42: Ctrl\n"
				"43: Alt\n44: Space\n45: left mouse button\n46: right mouse button\n47: middle mouse button\n48: wheel up\n"
				"49: wheel down")).when("operation", {4, 5})))
	), Flag::Maniac);

	// Rewrite Map: one tile (a constant, a variable, a pointer), or one per
	// cell from the variables from the tile value (a variable, a pointer)
	table.add(Code::Maniac_RewriteMap, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Rewrite Map")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Layer")),
		choice("layer", 2, {}, layers()).radio(),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Tiles")),
		choice("fromVariables", 1, {}, {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "The same tile everywhere")},
			{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "A tile per cell, from variables")}}).inColumns(1),
		onlyWhen(tileValue("tile", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Tile"), 0, 0, 3, "layer"), "fromVariables", {0}),
		onlyWhen(value("tiles", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Tiles from"), 0, 0, 3, 1, int32Max, targetModes()),
			"fromVariables", {1}),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Area")),
		maniacArea("area", 0, 1, 4),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Options")),
		check("noAutotile", 8, QT_TRANSLATE_NOOP("ManiacCommandWidget", "No autotile update"))
	), Flag::Maniac);

	// Control Global Save: the first switch or variable of the game and of
	// the global save, constants or variables; the count, also a pointer
	table.add(Code::Maniac_ControlGlobalSave, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Control Global Save")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Operation")),
		choice("operation", 0, {}, {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Open")}, {1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Close")},
			{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Save")},
			{3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Save and close")}, {4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Copy to the game")},
			{5, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Copy from the game")}}).inColumns(2),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Data")),
		onlyWhen(fields(
			choice("type", 2, {}, {
				{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Switches")},
				{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Variables")},
				{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Strings")}}).radio(),
			int32Value("game", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Game from"), 1, 0, 3, constantOrVariable()),
			int32Value("global", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Global save from"), 1, 1, 4, constantOrVariable()),
			int32Value("count", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Count"), 1, 2, 5)), "operation", {4, 5})
	), Flag::Maniac);

	// Change Picture ID: the modes of the first picture, the count and the
	// target (or distance) in nibbles 0-2
	table.add(Code::Maniac_ChangePictureId, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Change Picture ID")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Operation")),
		choice("operation", 0, {}, {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Move")},
			{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Swap")},
			{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Slide")}}).radio(),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Pictures")),
		int32Value("first", QT_TRANSLATE_NOOP("ManiacCommandWidget", "First picture"), 1, 0, 2),
		onlyWhen(int32Value("target", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Target picture"), 1, 2, 4), "operation", {0, 1}),
		onlyWhen(int32Value("distance", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Distance"), 1, 2, 4), "operation", {2}),
		int32Value("count", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Count"), 1, 1, 3),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Options")),
		check("ignoreRange", 5, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Ignore out of range"))
	), Flag::Maniac);

	// Set Game Option: the mode of the value in nibble 0 of parameter 0, of
	// the height of the faces in nibble 1
	table.add(Code::Maniac_SetGameOption, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Set Game Option")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Option")),
		choice("option", 1, {}, {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "When the window is inactive")}, {1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Game speed")},
			{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Picture limit")}, {3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Frame skip")},
			{4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Mouse in messages")}, {5, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Battle origin")},
			{6, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Battle animation limit")}, {7, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Face size")}}).inColumns(1),
		// the options without a mode write 0 (the parameters of a fast forward: none)
		number("noMode", 0, {}, 0, 0).hidden().when("option", {0, 3, 4, 5}),
		number("fatal", 3, {}, 0, 0).hidden().when("option", {1}),
		beside(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Setting")),
			choice("inactive", 2, {}, {
				{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Pause")},
				{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Keep running")}}).inColumns(1).when("option", {0}),
			onlyWhen(startingAt(int32Value("fps", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Frames per second"), 0, 0, 2), 60), "option", {1}),
			onlyWhen(startingAt(int32Value("pictures", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Pictures"), 0, 0, 2), 1000), "option", {2}),
			choice("mouse", 2, {}, {
				{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Allowed")},
				{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Not allowed")}}).inColumns(1).when("option", {4}),
			onlyWhen(int32Value("animations", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Animations"), 0, 0, 2), "option", {6}),
			onlyWhen(startingAt(int32Value("faceWidth", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Width"), 0, 0, 2), 48), "option", {7}),
			onlyWhen(startingAt(int32Value("faceHeight", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Height"), 0, 1, 3), 48), "option", {7}),
			choice("testPlay", 3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Test play"), {
				{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Keep")},
				{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Off")},
				{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "On")}}).radio().bitsAt(0, 2).when("option", {1}),
			check("fastText", 3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Right Shift skips the messages")).bit(4).when("option", {1}),
			choice("frameSkip", 2, {}, {
				{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "None")}, {1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "1/5")},
				{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "1/3")}, {3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "1/2")}}).inColumns(1).when("option", {3}),
			choice("origin", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Position"), maniacOrigins()).when("option", {5})))
	), Flag::Maniac);

	// Call Command: the code, the string of the command called (a text, a
	// string), its parameters: variables from a variable (or a pointer), or
	// written in the command (CallCommandEditor): their values from
	// parameter 5, the modes of four of them per parameter from the one in
	// parameter 2; or expressions from parameter 5
	table.custom(Code::Maniac_CallCommand, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Call Command")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Command")),
		int32Value("code", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Command code"), 0, 0, 1, numberModes(), 0, int32Max),
		// the string of the called command: this command's string, or a string
		mode("textMode", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Text"), 0, 3, stringModes()),
		anyString(modeValue("text", "textMode", 4, 0, int32Max, stringModes())),
		// in the editor's section of the parameters, with the values and expressions
		section({}),
		mode("firstMode", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Given as"), 0, 1, {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Variables from"), Kind::Variable},
			{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Variables from pointer"), Kind::Variable},
			{3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Values"), Kind::Number},
			{4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Expressions"), Kind::Expression}}),
		variable("first", 2).when("firstMode", {0, 1}).inlined(),
		onlyWhen(int32Value("count", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Count"), 0, 2, 3, numberModes(), 0, int32Max),
			"firstMode", {0, 1}),
		// written here: their count, the parameter of their first modes
		number("valueCount", 3, {}, 0, int32Max).hidden().when("firstMode", {3}),
		number("modesAt", 2, {}, 0, int32Max).withDefault(5).hidden().when("firstMode", {3}),
		field(Kind::Expression, "expressions", 5, {}).hidden().when("firstMode", {4})
	), Flag::Maniac);

	// Control Strings: the arguments (parameters 4 to 7) depend on the
	// operation; the literal texts of some follow each other in the string
	table.custom(Code::Maniac_ControlStrings, "ManiacControlStringsWidget",
		palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Control Strings")), fields(
		section(QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "String")),
		mode("targetMode", QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Target"), 0, 0, {
			{0, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Single"), Kind::StringId},
			{1, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Range"), Kind::StringId},
			{2, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Pointer"), Kind::Variable},
			{3, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Pointer range"), Kind::Variable}}),
		anyString(modeValue("first", "targetMode", 1, 1, int32Max, {{0, {}, Kind::StringId}, {1, {}, Kind::StringId},
			{2, {}, Kind::Variable}, {3, {}, Kind::Variable}}, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "String")), 1),
		onlyWhen(anyString(modeValue("last", "targetMode", 2, 1, int32Max, {{1, {}, Kind::StringId}, {3, {}, Kind::Variable}},
			QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "To")), 1), "targetMode", {1, 3}),
		section(QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Operation")),
		choice("operation", 3, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Operation"), {
			{0, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Set")}, {1, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Append")},
			{2, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "To number")}, {3, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Get length")},
			{4, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Find")}, {5, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Split")},
			{7, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Save to file")},
			{8, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Remove first line")},
			{9, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Find (regular expression)")},
			{10, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Match (regular expression)")}}).bitsAt(0, 8),
		choice("function", 3, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Value"), {
			{0, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Text")}, {1, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Number")},
			{2, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Switch")}, {3, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Database name")},
			{4, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Database description")},
			{6, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Concatenation")}, {7, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Insertion")},
			{8, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Replacement")}, {9, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Part of a text")},
			{10, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Strings joined")},
			{12, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "File contents")},
			{13, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Text without a part")},
			{14, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Replacement (regular expression)")}}).bitsAt(8, 8).when("operation", {0, 1}),
		check("extract", 3, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Evaluate the control codes (\\V, \\T...)")).bit(18),
		check("hex", 3, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Hexadecimal")).bit(17),
		check("firstOnly", 3, QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Replace the first match only")).bit(19)
			.when("operation", {0, 1}).when("function", {14}),
		// arguments of the operation: modes in the nibbles 1-4 of parameter 0
		section(QT_TRANSLATE_NOOP("ManiacControlStringsWidget", "Arguments"))
	), Flag::Maniac);

	// Get Game Info
	table.add(Code::Maniac_GetGameInfo, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Get Game Info")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Information")),
		choice("info", 1, {}, {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Map size")}, {1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Tiles")},
			{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Window size")}, {3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Screen pixels")},
			{4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Event processing state")}, {5, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Chipset ID")},
			{6, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Face graphic")}, {7, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Character graphic")},
			{8, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Screen position")}, {9, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Screen shake")},
			{10, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Current BGM")}}).inColumns(1),
		beside(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Settings")),
			choice("layer", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Layer"), layers()).radio().when("info", {1}),
			onlyWhen(maniacArea("area", 0, 0, 3), "info", {1, 3}),
			check("ignoreAlpha", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Ignore alpha")).bit(0).when("info", {3}),
			onlyWhen(int32Value("nest", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Levels up"), 0, 2, 4, numberModes(), 0, int32Max), "info", {4}),
			// the face of a hero or of the messages, the charset of a hero or
			// of an event: 0 a hero in both
			choice("face", 4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Of"), {
				{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Hero")},
				{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Message")}}).radio().when("info", {6}),
			choice("character", 4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Of"), {
				{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Hero")},
				{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Event")}}).radio().when("info", {7}),
			onlyWhen(onlyWhen(entryValue("actor", QT_TRANSLATE_NOOP("ManiacCommandWidget", "ID"), 0, 0, 5, Kind::Actor,
				maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Hero"))), "face", {0}), "info", {6, 7}),
			onlyWhen(onlyWhen(entryValue("event", QT_TRANSLATE_NOOP("ManiacCommandWidget", "ID"), 0, 0, 5, Kind::Character,
				maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Event")),
				locationCharacters()), "character", {1}), "info", {7}),
			choice("dynamic", 6, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Graphic"), {
				{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Original")},
				{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Current")}}).radio().when("info", {6, 7}))),
		below(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Store In")),
			variable("variable", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "First variable")).when("info", {0, 2, 4, 5, 8, 9}),
			variable("first", 7, QT_TRANSLATE_NOOP("ManiacCommandWidget", "First variable")).when("info", {1, 3}),
			stringId("fileName", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "File name")).when("info", {6, 7, 10}),
			variable("index", 3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Index")).when("info", {6, 7}),
			variable("bgm", 3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Fade, volume, tempo, balance from")).when("info", {10})))
	), Flag::Maniac);

	// Edit Picture
	table.add(Code::Maniac_EditPicture, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Edit Picture")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Picture")),
		pictureNumber("picture", 0, 0, 1),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Area")),
		maniacArea("area", 0, 1, 2),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Pixels")),
		value("pixels", QT_TRANSLATE_NOOP("ManiacCommandWidget", "From variable"), 0, 5, 6, 1, int32Max, targetModes()),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Options")),
		check("opaque", 7, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Opaque (replace the pixels)")).bit(0),
		check("skipTransparent", 7, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Skip transparent pixels")).bit(1)
	), Flag::Maniac);

	// Write Picture
	table.add(Code::Maniac_WritePicture, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Write Picture")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Image")),
		choice("target", 1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Save"), {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Screen")},
			{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Picture")}}).radio(),
		onlyWhen(pictureNumber("picture", 0, 0, 2), "target", {1}),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "File (PNG)")),
		mode("fileMode", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Name given as"), 0, 1, stringModes()),
		fileText(anyString(modeValue("file", "fileMode", 3, 0, int32Max, stringModes(), QT_TRANSLATE_NOOP("ManiacCommandWidget", "Name"))), PICTURE),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Options")),
		onlyWhen(fields(
			check("dynamic", 4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "With the effects (tone, flash...)")).bit(0),
			check("opaque", 4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Opaque")).bit(1)), "target", {1})
	), Flag::Maniac);

	// Add Move Route: a step added to the route of the Set Move Route just
	// before it (it works there only), its values given by variables. The
	// modes of the action p1 and of the values p2-p4 in nibbles 0-3, of the
	// file name (the string, p5) in nibble 4. An action in a variable takes
	// the values as they are
	{
		auto forAction = [](Fields list, const std::vector<int>& actions) {
			return onlyWhen(onlyWhen(std::move(list), "actionMode", {0}), "action", actions);
		};
		table.add(Code::Maniac_AddMoveRoute, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Add Move Route")), fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Step")),
			mode("actionMode", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Action"), 0, 0, numberModes()),
			choice("action", 1, {}, {
				{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Move")}, {1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Face")},
				{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Wait")}, {3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Jump")},
				{4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Turn on or off")}, {5, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Set a value")},
				{6, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Switch")}, {7, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Change graphic")},
				{8, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Play sound effect")}}).inlined().when("actionMode", {0}),
			variable("actionVariable", 1).inlined().when("actionMode", {1, 2}),
			note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Works right after a Set Move Route command only: the step is added to its route.")),
			// Move, Face: a direction (the codes of the moves of RPG Maker) or a value
			forAction(fields(
				mode("directionMode", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Direction"), 0, 1, numberModes()),
				choice("move", 2, {}, {
					{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Up")}, {1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Right")},
					{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Down")}, {3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Left")},
					{4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Up-right")}, {5, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Down-right")},
					{6, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Down-left")}, {7, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Up-left")},
					{8, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Random")}, {9, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Toward the hero")},
					{10, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Away from the hero")}, {11, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Forward")}})
					.inlined().when("action", {0}).when("directionMode", {0}),
				choice("face", 2, {}, {
					{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Up")}, {1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Right")},
					{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Down")}, {3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Left")},
					{4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Turn 90° right")}, {5, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Turn 90° left")},
					{6, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Turn 180°")}, {7, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Turn 90° left or right")},
					{8, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Random")}, {9, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Toward the hero")},
					{10, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Away from the hero")}})
					.inlined().when("action", {1}).when("directionMode", {0}),
				variable("directionVariable", 2).inlined().when("directionMode", {1, 2})), {0, 1}),
			forAction(startingAt(int32Value("steps", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Steps"), 0, 2, 3), 1), {0}),
			forAction(fields(
				int32Value("jumpX", QT_TRANSLATE_NOOP("ManiacCommandWidget", "X"), 0, 1, 2),
				int32Value("jumpY", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Y"), 0, 2, 3)), {3}),
			// Turn on or off: 1 begins the jump, fixes the direction, the phasing
			forAction(fields(
				choice("state", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Setting"), {
					{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Jump (begin, end)")}, {1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Fixed direction")},
					{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Phasing")}, {3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Stepping animation")}}),
				choice("on", 3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Value"), {
					{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "On")}, {0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Off")}}).radio(),
				note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Stepping animation: the Maniac Patch's editor writes On to resume it, "
					"its TPC to pause it.")).when("state", {3})), {4}),
			forAction(fields(
				choice("setting", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Setting"), {
					{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Movement speed")}, {1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Movement frequency")},
					{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Transparency")}}),
				int32Value("settingValue", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Value"), 0, 2, 3)), {5}),
			forAction(fields(
				mode("switchMode", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Switch"), 0, 1, {
					{0, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Switch")), Kind::Switch},
					{1, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Switch pointer")), Kind::Variable}}),
				ref(Kind::Switch, "switch", 2).inlined().when("switchMode", {0}),
				variable("switchVariable", 2).inlined().when("switchMode", {1}),
				int32Value("switchValue", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Value"), 0, 2, 3)), {6}),
			// Change graphic, Play sound effect: a file named by the string
			forAction(fields(
				mode("fileMode", QT_TRANSLATE_NOOP("ManiacCommandWidget", "File"), 0, 4, stringModes()),
				file("graphicFile", {}, CHARSET).inlined().when("action", {7}).when("fileMode", {0}),
				file("soundFile", {}, SOUND).with(Flag::Off).inlined().when("action", {8}).when("fileMode", {0}),
				stringId("fileString", 5).withDefault(1).inlined().when("fileMode", {1}),
				variable("fileVariable", 5).inlined().when("fileMode", {2})), {7, 8}),
			forAction(int32Value("graphicIndex", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Index in the file"), 0, 1, 2), {7}),
			forAction(fields(
				startingAt(int32Value("volume", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Volume"), 0, 1, 2), 100),
				startingAt(int32Value("tempo", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Tempo"), 0, 2, 3), 100),
				startingAt(int32Value("balance", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Balance"), 0, 3, 4), 50)), {8}),
			// an action in a variable: the values of the actions above, by their place
			onlyWhen(fields(
				int32Value("value1", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Value 1"), 0, 1, 2),
				int32Value("value2", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Value 2"), 0, 2, 3),
				int32Value("value3", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Value 3"), 0, 3, 4),
				// a charset or a sound, as the action
				fileText(anyString(value("name", QT_TRANSLATE_NOOP("ManiacCommandWidget", "File"), 0, 4, 5, 0, int32Max, stringModes())), CHARSET)),
				"actionMode", {1, 2})
		), Flag::Maniac);
	}

	// Edit Tile (Edit Picture (Tile) in the Maniac Patch's editor): tiles of
	// a chipset drawn in a picture, at x, y (pixels), w x h tiles: one tile,
	// or a tile per cell from variables (p8). The modes of the picture, the
	// area, the tile, the chipset and the animation frame in nibbles 0-7
	table.add(Code::Maniac_EditTile, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Edit Tile")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Picture")),
		pictureNumber("picture", 0, 0, 1),
		below(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Area")),
			int32Value("x", QT_TRANSLATE_NOOP("ManiacCommandWidget", "X (pixels)"), 0, 1, 2),
			int32Value("y", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Y (pixels)"), 0, 2, 3),
			int32Value("width", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Width (tiles)"), 0, 3, 4),
			int32Value("height", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Height (tiles)"), 0, 4, 5))),
		below(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Tiles")),
			choice("fromVariables", 8, {}, {
				{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "The same tile")},
				{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "A tile per cell, from variables")}}).inColumns(1),
			onlyWhen(tileValue("tile", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Tile"), 0, 5, 6, "layer"), "fromVariables", {0}),
			onlyWhen(value("tiles", QT_TRANSLATE_NOOP("ManiacCommandWidget", "From variable"), 0, 5, 6, 1, int32Max, targetModes()),
				"fromVariables", {1}))),
		beside(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Layer")),
			choice("layer", 9, {}, layers()).radio())),
		below(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Chipset")),
			entryValue("chipset", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Chipset"), 0, 6, 10, Kind::Chipset,
				maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Chipset")),
				{{0, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "(The map's)"))}}),
			startingAt(int32Value("pattern", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Frame (-1: current)"), 0, 7, 11), -1))),
		below(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Options")),
			check("autotile", 7, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Autotile")).bit(0).with(Flag::Inverted),
			check("clear", 7, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Clear the pixels before drawing")).bit(1)))
	), Flag::Maniac);

	// Control Text Processing (Control Message in the Maniac Patch's
	// editor): a common event the messages call (p1: when), its mode in
	// nibble 0 (newer builds: 3-5 by its name, a text or a string), the
	// first variables and strings that get its arguments (0: none). What
	// each call gives, in tabs: ControlTextProcessingEditor
	table.custom(Code::Maniac_ControlTextProcessing, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Control Text Processing")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Called")),
		check("onMarker", 1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "User event (\\e[] in a message)")).bit(0),
		check("onOpen", 1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Window created")).bit(1),
		check("onClose", 1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Window destroyed")).bit(2),
		check("onCharacter", 1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Each character drawn")).bit(3),
		beside(fields(section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Common Event")))),
		mode("eventMode", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Common event"), 0, 0, {
			{0, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Common event")), Kind::CommonEvent},
			{1, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Variable")), Kind::Variable},
			{2, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Variable pointer")), Kind::Variable},
			{3, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Name")), Kind::String},
			{4, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Name in a string")), Kind::StringId},
			{5, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Name in a string pointer")), Kind::Variable}}),
		ref(Kind::CommonEvent, "event", 2).withItems({{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "(None)")}}).withDefault(0)
			.inlined().when("eventMode", {0}),
		variable("eventVariable", 2).inlined().when("eventMode", {1, 2, 5}),
		string("eventName").inlined().when("eventMode", {3}),
		stringId("eventString", 2).withDefault(1).inlined().when("eventMode", {4}),
		below(fields(section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Arguments")))),
		variable("systemNumbers", 3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "System numbers from"))
			.withItems({{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "(None)")}}).withDefault(0),
		stringId("systemTexts", 4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "System texts from"))
			.withItems({{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "(None)")}}),
		variable("userNumbers", 5, QT_TRANSLATE_NOOP("ManiacCommandWidget", "User numbers from"))
			.withItems({{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "(None)")}}).withDefault(0),
		stringId("userTexts", 6, QT_TRANSLATE_NOOP("ManiacCommandWidget", "User texts from"))
			.withItems({{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "(None)")}})
	), Flag::Maniac);

	// Script: JavaScript, its code in the string and in its next lines
	// (Maniac_Script_2), or in a string; the values it returns to the
	// targets from parameter 5, their count in parameter 4: a kind (switch,
	// variable, string, each by a pointer too), a number (ScriptEditor)
	table.custom(Code::Maniac_Script, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Script")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Code")),
		mode("sourceMode", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Code"), 0, -1, {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Text"), Kind::Lines},
			{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "String"), Kind::StringId},
			{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "String pointer"), Kind::Variable}}),
		field(Kind::Lines, "code", StringIndex, {}).when("sourceMode", {0}),
		stringId("codeString", 1).withDefault(1).when("sourceMode", {1}),
		variable("codeVariable", 1).when("sourceMode", {2}),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Returned Values")),
		number("returns", 4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Count"), 0, int32Max).hidden()
	), Flag::Maniac);

	// Zoom: not run by EasyRPG Player; the modes of x, y, magnification,
	// duration and layer in nibbles 0-4. Laid out as in the patch's editor:
	// the values, the layers at their right (those of the pictures)
	table.add(Code::Maniac_Zoom, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Zoom")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Zoom")),
		int32Value("x", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Center X"), 0, 0, 1),
		int32Value("y", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Center Y"), 0, 1, 2),
		startingAt(int32Value("scale", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Magnification (%, from 100)"), 0, 2, 3), 100),
		int32Value("layer", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Zoomed up to layer"), 0, 4, 5),
		int32Value("duration", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Duration (frames)"), 0, 3, 4, numberModes(), 0, int32Max),
		check("wait", 6, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Wait for completion")),
		beside(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Layers")),
			note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "0: ends the zoom\n1: panorama\n2: lower tiles\n3: events below the hero\n"
				"4: hero and events at the same level\n5: upper tiles\n6: events above the hero\n7: weather\n"
				"8: battle animations\n9: windows\n10: timers"))))
	), Flag::Maniac);

	// Console: the modes in nibbles 2 (the text, the string of the input,
	// the text color) and 3 (the length of the input, the background color).
	// A text of several lines (ConsoleEditor): its lines end with "\r\n"
	table.custom(Code::Maniac_Console, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Console")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Operation")),
		choice("operation", 1, {}, {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Open")}, {1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Close")},
			{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Write a text")}, {3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Read a text")},
			{4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Set the text color")}}).inColumns(1),
		// in the editor's section of the text
		section({}),
		onlyWhen(anyString(value("text", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Text"), 0, 2, 3, 0, int32Max, stringModes())),
			"operation", {2}),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Input")),
		onlyWhen(anyString(value("input", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Store in"), 0, 2, 3, 0, int32Max, stringIdModes()), 1),
			"operation", {3}),
		onlyWhen(int32Value("length", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Maximum length (0: none)"), 0, 3, 4), "operation", {3}),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Options")),
		check("extract", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Evaluate the control codes (\\V, \\N, \\T...)")).bit(0)
			.when("operation", {2, 3}),
		check("hex", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Hexadecimal")).bit(1).when("operation", {2, 3}),
		check("noLineBreak", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "No line break after the text")).bit(2).when("operation", {2}),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Changes")),
		check("changeFront", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Change the text color")).bit(3).when("operation", {4}),
		onlyWhen(int32Value("front", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Text color"), 0, 2, 3), "operation", {4}),
		check("changeBack", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Change the background color")).bit(4).when("operation", {4}),
		onlyWhen(int32Value("back", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Background color"), 0, 3, 4), "operation", {4}),
		beside(fields(
			section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Colors")),
			note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "0: black\n1: blue\n2: green\n3: aqua\n4: red\n5: purple\n6: yellow\n7: white\n8: gray\n"
				"9-15: the light ones, from blue to white")).when("operation", {4})))
	), Flag::Maniac);

	// Control Self Variable (newer builds of the Maniac Patch; the layout
	// read from the commands of games): the switches, variables or strings
	// of an event (its own ones, from 1) or of the game. p0: nibbles 0-3 the
	// target (its owner, the modes of its event p1, its map p2 and the first
	// one p3: 1 a number, 2 in a variable), nibbles 4-7 the value (the owner
	// of the one copied, the modes of its event p4 and map p5, the mode of
	// the value p6); p7: the mode of the count p8 in bits 0-3, the data in
	// bits 4-5, bit 8 an array copied; p9 the operation. A text set has its
	// length in p6 (CommandEditorRegistry)
	table.add(Code::Maniac_ControlSelfVariable, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Control Self Variable")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Operation")),
		choice("operation", 9, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Operation"), {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Set")},
			{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Reset (0, OFF, empty)")},
			{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Reset all, event by event")}}).radio(),
		choice("data", 7, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Data"), {
			{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Switches")}, {0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Variables")},
			{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Strings")},
			{3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "All of them (reset only)")}}).bitsAt(4, 2),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Target")),
		selfOwner("owner", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Owner"), 0, 1),
		onlyWhen(fields(
			mode("firstMode", QT_TRANSLATE_NOOP("ManiacCommandWidget", "First"), 0, 3, {
				{1, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Constant")), Kind::Number},
				{2, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Variable")), Kind::Variable}}).withDefault(1),
			startingAt(modeValue("first", "firstMode", 3, int32Min, int32Max, {
				{1, {}, Kind::Number}, {2, {}, Kind::Variable}}), 1),
			startingAt(int32Value("count", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Count"), 7, 0, 8), 1)), "operation", {0, 1}),
		onlyWhen(fields(
			startingAt(int32Value("events", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Events"), 7, 0, 8), 1),
			note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Events: the owner and the next ones, this many (0: none; less "
				"than 0: all of them)."))), "operation", {2}),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Value")),
		onlyWhen(fields(
			mode("valueMode", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Value"), 0, 7, {
				{0, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Constant")), Kind::Number},
				{1, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Copy of")), Kind::Number},
				{2, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Copy of the one in")), Kind::Variable}}),
			number("value", 6, {}, int32Min, int32Max).inlined().when("valueMode", {0}).unless("data", {1}),
			string("text").inlined().when("valueMode", {0}).when("data", {1}),
			number("from", 6, {}, int32Min, int32Max).withDefault(1).inlined().when("valueMode", {1}),
			variable("fromVariable", 6).inlined().when("valueMode", {2}),
			onlyWhen(fields(
				selfOwner("source", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Of"), 4, 4),
				check("array", 7, QT_TRANSLATE_NOOP("ManiacCommandWidget", "An array: a value per item, from this one")).bit(8)),
				"valueMode", {1, 2}),
			note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Switches: 0 is OFF, another value ON. A copy is of the data chosen above."))),
			"operation", {0})
	), Flag::Maniac);

	// Control Media Option: get a setting of the engine into a variable (a
	// variable or a pointer), or set it (a constant, a variable or a
	// pointer), the mode in nibble 2
	table.add(Code::Maniac_ControlMediaOption, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Control Media Option")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Media Option")),
		choice("operation", 1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Operation"), {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Get")},
			{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Set")}}).radio(),
		choice("setting", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Setting"), {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Screen mode (0: window, 1: full screen)")},
			{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Window: zoom (1-4)")},
			{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Window: interpolation (0, 1)")},
			{3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Window: keep within the display (0, 1)")},
			{4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Full screen: interpolation (0, 1)")},
			{5, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Full screen: uneven pixel size (0, 1)")},
			{6, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Full screen: stretch, ignoring the aspect ratio (0, 1)")},
			{7, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Show the frame rate (0, 1)")},
			{8, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Save the settings as the default (0, 1)")},
			{9, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Audio volume (0-100)")}}),
		onlyWhen(value("target", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Store in"), 0, 2, 3, 1, int32Max, targetModes()),
			"operation", {0}),
		onlyWhen(int32Value("value", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Value"), 0, 2, 3), "operation", {1})
	), Flag::Maniac);
}
}
