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
#include <initializer_list>
#include <string_view>

namespace CommandSchema::Dsl {
namespace {
// Show Picture and Move Picture: the fields of RPG Maker
// 2003 and the Maniac Patch tab. With Maniac Patch a value can be given by a
// variable: its mode is in bits of p17, p20, p21 or the angle modes
Fields pictureFields(bool move) {
	// low byte: bottom transparency; above: Maniac Patch blend mode and flips
	const int flags = move ? 16 : 14;
	// the modes of the effect's angle and its divisor
	const int angleModes = move ? 4 : 16;
	auto pictureLabel = [](const char* text) { return Label("PictureWidget", text); };
	// the mode of a value (Maniac Patch), in bits of a parameter. Those of
	// the picture, its magnification and its transparency are RPG Maker
	// 2003 1.12's (a number or a variable: rpg2003e), their pointer the
	// Maniac Patch's
	auto valueMode = [&](const char* id, int index, int shift, int bits, bool rpg2003e = false) {
		Items items;
		for (const auto& one : numberModes()) {
			items.push_back({one.mode, one.label, rpg2003e && one.mode >= 2 ? Flags(Flag::Maniac) : Flags()});
		}
		return choice(id, index, pictureLabel(QT_TRANSLATE_NOOP("PictureWidget", "Given as")), std::move(items))
			.bitsAt(shift, bits).with(rpg2003e ? Flag::Rpg2003E : Flag::Maniac)
			.with(index >= flags ? Flags(Flag::Extension) : Flags());
	};
	// the variable a value is in, for the modes other than a number
	auto valueVariable = [&](const char* id, int index, const char* modeId, Label label, bool rpg2003e = false) {
		return variable(id, index, label).unless(modeId, {0}).with(rpg2003e ? Flag::Rpg2003E : Flag::Maniac);
	};
	Fields list = fields(
		section(QT_TRANSLATE_NOOP("PictureWidget", "Picture No.")),
		valueMode("pictureMode", 17, 0, move ? 8 : 4, true),
		number("picture", 0, QT_TRANSLATE_NOOP("PictureWidget", "Picture No."), 1, 9999).withDefault(1).when("pictureMode", {0}),
		valueVariable("pictureVariable", 0, "pictureMode", pictureLabel(QT_TRANSLATE_NOOP("PictureWidget", "Picture No.")), true));
	if (!move) {
		append(list, fields(
			section(QT_TRANSLATE_NOOP("PictureWidget", "Image File")),
			file("file", {}, PICTURE),
			// RPG Maker 2003 1.12: the last p18 characters of the name
			// replaced by the value of the variable p19 (0: none), padded
			// with zeros. Without a variable RPG Maker leaves anything in
			// p18. The check first: a grown command gets its 0
			check("replace", 19, QT_TRANSLATE_NOOP("PictureWidget", "Replace the end of the name"))
				.extension().rpg2003e(),
			number("replaceCount", 18, QT_TRANSLATE_NOOP("PictureWidget", "Characters"), 1, 9).withDefault(1)
				.unless("replace", {0}).extension().rpg2003e(),
			variable("replaceVariable", 19, QT_TRANSLATE_NOOP("PictureWidget", "Variable")).unless("replace", {0})
				.extension().rpg2003e()));
	}
	append(list, fields(
		section(move ? QT_TRANSLATE_NOOP("PictureWidget", "Target Coordinates") : QT_TRANSLATE_NOOP("PictureWidget", "Display Coordinates")),
		// the upper bits are the origin of Maniac Patch
		choice("position", 1, {}, {
			{0, QT_TRANSLATE_NOOP("PictureWidget", "Specific Coordinates")},
			{1, QT_TRANSLATE_NOOP("PictureWidget", "Variable Reference")},
			{2, QT_TRANSLATE_NOOP("PictureWidget", "Variable Pointer"), Flag::Maniac}}).bitsAt(0, 8).radio(),
		number("x", 2, QT_TRANSLATE_NOOP("PictureWidget", "X"), -10000, 10000).withDefault(160).unless("position", {1, 2}),
		number("y", 3, QT_TRANSLATE_NOOP("PictureWidget", "Y"), -10000, 10000).withDefault(120).unless("position", {1, 2}),
		variable("xVariable", 2, QT_TRANSLATE_NOOP("PictureWidget", "X")).when("position", {1, 2}),
		variable("yVariable", 3, QT_TRANSLATE_NOOP("PictureWidget", "Y")).when("position", {1, 2})));
	if (!move) {
		append(list, fields(
			check("scroll", 4, QT_TRANSLATE_NOOP("PictureWidget", "Picture Scrolls with Map")),
			section(QT_TRANSLATE_NOOP("PictureWidget", "Transparent Color")),
			choice("transparentColor", 7, {}, {
				{1, QT_TRANSLATE_NOOP("PictureWidget", "Use")},
				{0, QT_TRANSLATE_NOOP("PictureWidget", "None")}}).withDefault(1)));
	}
	append(list, fields(
		section(QT_TRANSLATE_NOOP("PictureWidget", "Magnification")),
		// p20: the width's mode, bit 4 for a separate height, then the height's mode
		valueMode("magnificationMode", 20, 0, 4, true),
		number("magnification", 5, {}, 0, 2000).withDefault(100).withSuffix(QT_TRANSLATE_NOOP("PictureWidget", "%"))
			.when("magnificationMode", {0}),
		valueVariable("magnificationVariable", 5, "magnificationMode", {}, true),
		check("separateHeight", 20, QT_TRANSLATE_NOOP("PictureWidget", "Separate height")).bit(4).maniac().extension(),
		valueMode("heightMode", 20, 5, 4).enabledWhen("separateHeight", {1}),
		number("height", move ? 18 : 31, QT_TRANSLATE_NOOP("PictureWidget", "Height"), 0, 2000).withDefault(100)
			.withSuffix(QT_TRANSLATE_NOOP("PictureWidget", "%")).when("heightMode", {0}).enabledWhen("separateHeight", {1})
			.maniac().extension(),
		valueVariable("heightVariable", move ? 18 : 31, "heightMode", pictureLabel(QT_TRANSLATE_NOOP("PictureWidget", "Height")))
			.enabledWhen("separateHeight", {1}).extension(),
		section(QT_TRANSLATE_NOOP("PictureWidget", "Transparency")),
		valueMode("topMode", 21, 0, 32, true),
		number("top", 6, QT_TRANSLATE_NOOP("PictureWidget", "Top Half"), 0, 100).withSuffix(QT_TRANSLATE_NOOP("PictureWidget", "%"))
			.when("topMode", {0}),
		valueVariable("topVariable", 6, "topMode", pictureLabel(QT_TRANSLATE_NOOP("PictureWidget", "Top Half")), true),
		// a missing one is the top's, and gets it when the command grows
		number("bottom", flags, QT_TRANSLATE_NOOP("PictureWidget", "Bottom Half"), 0, 100).bitsAt(0, 8).copying(6)
			.withSuffix(QT_TRANSLATE_NOOP("PictureWidget", "%")).engine2003().extension()));
	if (move) {
		append(list, fields(
			section(QT_TRANSLATE_NOOP("PictureWidget", "Transition Time")),
			valueMode("durationMode", 17, 8, 4),
			// Maniac Patch: a negative time is in frames
			number("duration", 14, {}, 0, 10000).maniacRange(-10000, 10000)
				.withSuffix(QT_TRANSLATE_NOOP("PictureWidget", " × 0.1 s")).when("durationMode", {0}),
			valueVariable("durationVariable", 14, "durationMode", {}),
			section(QT_TRANSLATE_NOOP("PictureWidget", "Option")),
			// the other bits: the Maniac Patch options below
			check("wait", 15, QT_TRANSLATE_NOOP("PictureWidget", "Wait for completion")).bit(0)));
	}
	append(list, fields(
		section(QT_TRANSLATE_NOOP("PictureWidget", "Color Tint")),
		// one mode for the four values
		valueMode("colorMode", 17, 12, 4)));
	const char* colors[] = {"red", "green", "blue", "saturation"};
	const char* colorVariables[] = {"redVariable", "greenVariable", "blueVariable", "saturationVariable"};
	const char* colorNames[] = {QT_TRANSLATE_NOOP("PictureWidget", "Red"), QT_TRANSLATE_NOOP("PictureWidget", "Green"),
		QT_TRANSLATE_NOOP("PictureWidget", "Blue"), QT_TRANSLATE_NOOP("PictureWidget", "Saturation")};
	for (int i = 0; i < 4; ++i) {
		append(list, fields(
			number(colors[i], 8 + i, pictureLabel(colorNames[i]), 0, 200).withDefault(100)
				.withSuffix(QT_TRANSLATE_NOOP("PictureWidget", "%")).when("colorMode", {0}),
			valueVariable(colorVariables[i], 8 + i, "colorMode", pictureLabel(colorNames[i]))));
	}
	append(list, fields(
		section(QT_TRANSLATE_NOOP("PictureWidget", "Effects")),
		choice("effect", 12, QT_TRANSLATE_NOOP("PictureWidget", "Effect"), {
			{0, QT_TRANSLATE_NOOP("PictureWidget", "None")},
			{1, QT_TRANSLATE_NOOP("PictureWidget", "Rotation")},
			{2, QT_TRANSLATE_NOOP("PictureWidget", "Waver")},
			{3, QT_TRANSLATE_NOOP("PictureWidget", "Fixed Angle"), Flag::Maniac}}),
		valueMode("powerMode", angleModes, 0, 4).enabledUnless("effect", {0}),
		// the name of the power follows the effect. Below 0 (the Maniac
		// Patch's): turning the other way, the wave the other way round
		number("speed", 13, QT_TRANSLATE_NOOP("PictureWidget", "Speed"), 0, 10000).maniacRange(-10000, 10000).when("effect", {1}).when("powerMode", {0}),
		number("magnitude", 13, QT_TRANSLATE_NOOP("PictureWidget", "Magnitude"), 0, 10000).maniacRange(-10000, 10000).unless("effect", {1, 3})
			.enabledUnless("effect", {0}).when("powerMode", {0}),
		number("angle", 13, QT_TRANSLATE_NOOP("PictureWidget", "Angle"), -10000, 10000).when("effect", {3}).when("powerMode", {0}).maniac(),
		valueVariable("powerVariable", 13, "powerMode", pictureLabel(QT_TRANSLATE_NOOP("PictureWidget", "Magnitude")))
			.enabledUnless("effect", {0}),
		// Maniac Patch, fixed angle: angle / divisor
		valueMode("divisorMode", angleModes, 4, 4).when("effect", {3}),
		number("divisor", move ? 7 : 15, QT_TRANSLATE_NOOP("PictureWidget", "Divisor"), -10000, 10000)
			.when("effect", {3}).when("divisorMode", {0}).maniac().with(move ? Flags() : Flags(Flag::Extension)),
		valueVariable("divisorVariable", move ? 7 : 15, "divisorMode", pictureLabel(QT_TRANSLATE_NOOP("PictureWidget", "Divisor")))
			.when("effect", {3}).with(move ? Flags() : Flags(Flag::Extension))));

	// the spritesheet and the layers of Show Picture
	Fields sheet;
	Fields maniac = fields(
		section(QT_TRANSLATE_NOOP("PictureWidget", "Maniac Patch")),
		section(QT_TRANSLATE_NOOP("PictureWidget", "Display")),
		choice("origin", 1, QT_TRANSLATE_NOOP("PictureWidget", "Origin"), {
			{0, QT_TRANSLATE_NOOP("PictureWidget", "Center")}, {1, QT_TRANSLATE_NOOP("PictureWidget", "Top left")},
			{2, QT_TRANSLATE_NOOP("PictureWidget", "Bottom left")}, {3, QT_TRANSLATE_NOOP("PictureWidget", "Top right")},
			{4, QT_TRANSLATE_NOOP("PictureWidget", "Bottom right")}, {5, QT_TRANSLATE_NOOP("PictureWidget", "Top")},
			{6, QT_TRANSLATE_NOOP("PictureWidget", "Bottom")}, {7, QT_TRANSLATE_NOOP("PictureWidget", "Left")},
			{8, QT_TRANSLATE_NOOP("PictureWidget", "Right")}}).bitsAt(8, 24),
		choice("blend", flags, QT_TRANSLATE_NOOP("PictureWidget", "Blend mode"), {
			{0, QT_TRANSLATE_NOOP("PictureWidget", "Normal")}, {1, QT_TRANSLATE_NOOP("PictureWidget", "Multiply")},
			{2, QT_TRANSLATE_NOOP("PictureWidget", "Additive")}, {3, QT_TRANSLATE_NOOP("PictureWidget", "Overlay")}}).bitsAt(8, 2).extension(),
		check("flipX", flags, QT_TRANSLATE_NOOP("PictureWidget", "Flip horizontally")).bit(12).extension(),
		check("flipY", flags, QT_TRANSLATE_NOOP("PictureWidget", "Flip vertically")).bit(13).extension());
	if (move) {
		// bit 0 is "wait"; EasyRPG Player reads the others but does not use them yet
		append(maniac, fields(
			section(QT_TRANSLATE_NOOP("PictureWidget", "Option")),
			check("relative", 15, QT_TRANSLATE_NOOP("PictureWidget", "Relative to the current position")).bit(1),
			check("keepTint", 15, QT_TRANSLATE_NOOP("PictureWidget", "Keep the color tint")).bit(2),
			check("keepEffect", 15, QT_TRANSLATE_NOOP("PictureWidget", "Keep the effect")).bit(3),
			check("keepBlend", 15, QT_TRANSLATE_NOOP("PictureWidget", "Keep the blend mode")).bit(4),
			check("keepFlips", 15, QT_TRANSLATE_NOOP("PictureWidget", "Keep the flips")).bit(5),
			check("keepTime", 15, QT_TRANSLATE_NOOP("PictureWidget", "Keep the transition time")).bit(6),
			check("magnifiedPosition", 15, QT_TRANSLATE_NOOP("PictureWidget", "Position of the magnified picture")).bit(8)));
	} else {
		// slot 2 of p17: the file name, from this command or from a string (p30)
		append(maniac, fields(
			section(QT_TRANSLATE_NOOP("PictureWidget", "Image File")),
			choice("nameMode", 17, QT_TRANSLATE_NOOP("PictureWidget", "Name given as"), {
				{0, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Text"))},
				{1, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "String"))},
				{2, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "String pointer"))}}).bitsAt(8, 4).extension(),
			number("nameString", 30, QT_TRANSLATE_NOOP("PictureWidget", "Name"), 0, 99999).when("nameMode", {1}).extension(),
			variable("nameVariable", 30, QT_TRANSLATE_NOOP("PictureWidget", "Name")).when("nameMode", {2}).extension()));
		// RPG Maker 2003 1.12's (EasyRPG Player reads them with its commands
		// or the Maniac Patch). p24: 2 animates the frames, else the mode of
		// the frame number (from 1)
		append(sheet, only(fields(
			section(QT_TRANSLATE_NOOP("PictureWidget", "Spritesheet")),
			number("columns", 22, QT_TRANSLATE_NOOP("PictureWidget", "Columns (0: none)"), 0, 999),
			// without columns, no spritesheet: EasyRPG Player reads none of the rest
			number("rows", 23, QT_TRANSLATE_NOOP("PictureWidget", "Rows"), 0, 999).enabledUnless("columns", {0}),
			choice("frameMode", 24, QT_TRANSLATE_NOOP("PictureWidget", "Show"), {
				{0, QT_TRANSLATE_NOOP("PictureWidget", "Frame")},
				{1, QT_TRANSLATE_NOOP("PictureWidget", "Frame in variable")},
				{2, QT_TRANSLATE_NOOP("PictureWidget", "Animation")}}).enabledUnless("columns", {0}),
			number("frame", 25, QT_TRANSLATE_NOOP("PictureWidget", "Frame or speed"), 0, 99999).when("frameMode", {0, 2})
				.enabledUnless("columns", {0}),
			variable("frameVariable", 25, QT_TRANSLATE_NOOP("PictureWidget", "Frame or speed")).when("frameMode", {1})
				.enabledUnless("columns", {0}),
			check("once", 26, QT_TRANSLATE_NOOP("PictureWidget", "Play once")).when("frameMode", {2}).enabledUnless("columns", {0}),
			section(QT_TRANSLATE_NOOP("PictureWidget", "Layer")),
			// what the picture is drawn above (lcf SavePicture::MapLayer and
			// BattleLayer), 0: not there. EasyRPG Player draws a picture with
			// both at 0 (an older command) above the weather of the map
			choice("mapLayer", 27, QT_TRANSLATE_NOOP("PictureWidget", "On the map"), {
				{0, QT_TRANSLATE_NOOP("PictureWidget", "Not shown")},
				{1, QT_TRANSLATE_NOOP("PictureWidget", "Above the panorama")},
				{2, QT_TRANSLATE_NOOP("PictureWidget", "Above the lower tiles")},
				{3, QT_TRANSLATE_NOOP("PictureWidget", "Above the events below the hero")},
				{4, QT_TRANSLATE_NOOP("PictureWidget", "Above the hero")},
				{5, QT_TRANSLATE_NOOP("PictureWidget", "Above the upper tiles")},
				{6, QT_TRANSLATE_NOOP("PictureWidget", "Above the events above the hero")},
				{7, QT_TRANSLATE_NOOP("PictureWidget", "Above the weather effects")},
				{8, QT_TRANSLATE_NOOP("PictureWidget", "Above the battle animations")},
				{9, QT_TRANSLATE_NOOP("PictureWidget", "Above the windows")},
				{10, QT_TRANSLATE_NOOP("PictureWidget", "Above the timers")}}),
			choice("battleLayer", 28, QT_TRANSLATE_NOOP("PictureWidget", "In battle"), {
				{0, QT_TRANSLATE_NOOP("PictureWidget", "Not shown")},
				{1, QT_TRANSLATE_NOOP("PictureWidget", "Above the background")},
				{2, QT_TRANSLATE_NOOP("PictureWidget", "Above the battlers and animations")},
				{3, QT_TRANSLATE_NOOP("PictureWidget", "Above the weather effects")},
				{4, QT_TRANSLATE_NOOP("PictureWidget", "Above the windows and the status")},
				{5, QT_TRANSLATE_NOOP("PictureWidget", "Above the timers")}}),
			// a missing parameter is 1 | 32 | 64 for EasyRPG Player
			check("eraseOnMapChange", 29, QT_TRANSLATE_NOOP("PictureWidget", "Erase on map change")).bit(0).withDefault(1),
			check("eraseOnBattleEnd", 29, QT_TRANSLATE_NOOP("PictureWidget", "Erase when the battle ends")).bit(1),
			check("tint", 29, QT_TRANSLATE_NOOP("PictureWidget", "Affected by the screen tint")).bit(4),
			check("flash", 29, QT_TRANSLATE_NOOP("PictureWidget", "Affected by the screen flash")).bit(5).withDefault(1),
			check("shake", 29, QT_TRANSLATE_NOOP("PictureWidget", "Affected by the screen shake")).bit(6).withDefault(1)),
			Flag::Extension | Flag::Rpg2003E));
	}
	append(list, only(maniac, Flag::Maniac));
	append(list, sheet);
	return list;
}
}

// Locations, screen effects, pictures and characters
void addMapAndScreen(Table& table) {
	const char* context = "LocationCommandWidget";

	// Teleport
	table.add(Code::Teleport, context, QT_TRANSLATE_NOOP("LocationCommandWidget", "Teleport"), fields(
		location(-1, 0, 1, 2),
		section(QT_TRANSLATE_NOOP("LocationCommandWidget", "Character Facing")),
		facing(3, false)
	));

	// Memorize Location
	table.add(Code::MemorizeLocation, context, QT_TRANSLATE_NOOP("LocationCommandWidget", "Memorize Position"), fields(
		section(QT_TRANSLATE_NOOP("LocationCommandWidget", "Storage Locations")),
		variable("mapVariable", 0, QT_TRANSLATE_NOOP("LocationCommandWidget", "Store Map ID in")),
		variable("xVariable", 1, QT_TRANSLATE_NOOP("LocationCommandWidget", "Store X Coordinate in")),
		variable("yVariable", 2, QT_TRANSLATE_NOOP("LocationCommandWidget", "Store Y Coordinate in"))
	));

	// Recall to Location
	table.add(Code::RecallToLocation, context, QT_TRANSLATE_NOOP("LocationCommandWidget", "Recall to Memorized Position"), fields(
		section(QT_TRANSLATE_NOOP("LocationCommandWidget", "Recall Location")),
		variable("mapVariable", 0, QT_TRANSLATE_NOOP("LocationCommandWidget", "Map ID Stored in")),
		variable("xVariable", 1, QT_TRANSLATE_NOOP("LocationCommandWidget", "X Coordinate Stored in")),
		variable("yVariable", 2, QT_TRANSLATE_NOOP("LocationCommandWidget", "Y Coordinate Stored in"))
	));

	// Set Vehicle Location
	table.add(Code::SetVehicleLocation, context, QT_TRANSLATE_NOOP("LocationCommandWidget", "Set Vehicle Location"), fields(
		section(QT_TRANSLATE_NOOP("LocationCommandWidget", "Vehicle")),
		choice("vehicle", 0, {}, {
			{0, QT_TRANSLATE_NOOP("LocationCommandWidget", "Boat")},
			{1, QT_TRANSLATE_NOOP("LocationCommandWidget", "Ship")},
			{2, QT_TRANSLATE_NOOP("LocationCommandWidget", "Airship")},
			// the party itself: RPG_RT moves it (the Maniac Patch's option)
			{-1, QT_TRANSLATE_NOOP("LocationCommandWidget", "Party"), Flag::Maniac}}).radio(),
		location(1, 2, 3, 4),
		// Maniac Patch: the facing after the move
		section(QT_TRANSLATE_NOOP("LocationCommandWidget", "Character Facing")),
		facing(5, false).maniacOnly().extension()
	));

	// Set Event Location: the cell on the map of the event. The cell's mode
	// is the low byte of p1; Maniac Patch: the event's mode in its nibble 2
	// (256 a variable, 512 a variable pointer)
	table.add(Code::ChangeEventLocation, context, QT_TRANSLATE_NOOP("LocationCommandWidget", "Change Event Location"), fields(
		section(QT_TRANSLATE_NOOP("LocationCommandWidget", "Event")),
		modalNumber(character("event", 0, QT_TRANSLATE_NOOP("LocationCommandWidget", "Event"), locationCharacters()), 1, 2),
		location(1, -1, 2, 3, 8),
		facing(4).enabledWhen("locationMode", {0})
	));

	// Swap Event Locations: Maniac Patch: the modes of the events in the
	// nibbles of p2 (a variable, a variable pointer)
	table.add(Code::TradeEventLocations, context, QT_TRANSLATE_NOOP("LocationCommandWidget", "Trade Event Locations"), fields(
		section(QT_TRANSLATE_NOOP("LocationCommandWidget", "First Event")),
		modalNumber(character("first", 0, QT_TRANSLATE_NOOP("LocationCommandWidget", "Event"), locationCharacters()), 2, 0),
		section(QT_TRANSLATE_NOOP("LocationCommandWidget", "Second Event")),
		modalNumber(character("second", 1, QT_TRANSLATE_NOOP("LocationCommandWidget", "Event"), locationCharacters()), 2, 1)
	));

	// Get Terrain ID
	table.add(Code::StoreTerrainID, context, QT_TRANSLATE_NOOP("LocationCommandWidget", "Store Terrain ID"), fields(
		location(0, -1, 1, 2, 32, true),
		section(QT_TRANSLATE_NOOP("LocationCommandWidget", "Storage Location")),
		variable("result", 3, QT_TRANSLATE_NOOP("LocationCommandWidget", "Store Terrain ID in Variable"))
	));

	// Get Event ID
	table.add(Code::StoreEventID, context, QT_TRANSLATE_NOOP("LocationCommandWidget", "Store Event ID"), fields(
		location(0, -1, 1, 2, 32, true),
		section(QT_TRANSLATE_NOOP("LocationCommandWidget", "Storage Location")),
		variable("result", 3, QT_TRANSLATE_NOOP("LocationCommandWidget", "Store Event ID in Variable"))
	));

	// Erase Screen
	table.add(Code::EraseScreen, "ScreenTransitionWidget", in("EraseScreenWidget", QT_TRANSLATE_NOOP("EraseScreenWidget", "Erase Screen")), fields(
		section(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Transition Method")),
		// Maniac Patch: the transition in a variable (its mode in p1)
		modalNumber(choice("transition", 0, {}, Items{{-1, QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Use Default")}} + transitions(false))
			.withDefault(-1), 1, -1)
	));

	// Show Screen
	table.add(Code::ShowScreen, "ScreenTransitionWidget", in("ShowScreenWidget", QT_TRANSLATE_NOOP("ShowScreenWidget", "Show Screen")), fields(
		section(QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Transition Method")),
		modalNumber(choice("transition", 0, {}, Items{{-1, QT_TRANSLATE_NOOP("ScreenTransitionWidget", "Use Default")}} + transitions(true))
			.withDefault(-1), 1, -1)
	));

	// Tint Screen
	table.add(Code::TintScreen, "TintScreenWidget", palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Tint Screen")), fields(
		section(QT_TRANSLATE_NOOP("TintScreenWidget", "Color Tone")),
		number("red", 0, QT_TRANSLATE_NOOP("TintScreenWidget", "Red:"), 0, 200).slider().withSuffix(QT_TRANSLATE_NOOP("TintScreenWidget", " %")),
		number("green", 1, QT_TRANSLATE_NOOP("TintScreenWidget", "Green:"), 0, 200).slider().withSuffix(QT_TRANSLATE_NOOP("TintScreenWidget", " %")),
		number("blue", 2, QT_TRANSLATE_NOOP("TintScreenWidget", "Blue:"), 0, 200).slider().withSuffix(QT_TRANSLATE_NOOP("TintScreenWidget", " %")),
		number("saturation", 3, QT_TRANSLATE_NOOP("TintScreenWidget", "Saturation:"), 0, 200).slider()
			.withSuffix(QT_TRANSLATE_NOOP("TintScreenWidget", " %")),
		// RPG Maker's sample: colours with the tint
		sample("tint"),
		section(QT_TRANSLATE_NOOP("TintScreenWidget", "Transition Time")),
		number("time", 4, {}, 0, 1000).withSuffix(QT_TRANSLATE_NOOP("TintScreenWidget", "x0.1 sec")),
		section(QT_TRANSLATE_NOOP("TintScreenWidget", "Option")),
		check("wait", 5, QT_TRANSLATE_NOOP("TintScreenWidget", "Wait for Completion"))
	));

	// Flash Screen: colors of 0-31; beginning and ending a flash (parameter 6)
	// is RPG Maker 2003's
	table.add(Code::FlashScreen, "FlashScreenWidget", palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Flash Screen")), fields(
		section(QT_TRANSLATE_NOOP("FlashScreenWidget", "Options")),
		choice("mode", 6, {}, {
			{0, QT_TRANSLATE_NOOP("FlashScreenWidget", "Flash Once")},
			{1, QT_TRANSLATE_NOOP("FlashScreenWidget", "Begin Flash"), Flag::Rpg2003},
			{2, QT_TRANSLATE_NOOP("FlashScreenWidget", "End Flash"), Flag::Rpg2003}}).radio(),
		// only a single flash is waited for
		check("wait", 5, QT_TRANSLATE_NOOP("FlashScreenWidget", "Wait for Completion")).enabledWhen("mode", {0}),
		number("time", 4, QT_TRANSLATE_NOOP("FlashScreenWidget", "Duration:"), 0, 1000)
			.withSuffix(QT_TRANSLATE_NOOP("FlashScreenWidget", "x0.1 sec")).enabledUnless("mode", {2}),
		section(QT_TRANSLATE_NOOP("FlashScreenWidget", "Flash Color")).enabledUnless("mode", {2}),
		sample("flash").enabledUnless("mode", {2}),
		number("red", 0, QT_TRANSLATE_NOOP("FlashScreenWidget", "Red:"), 0, 31).slider().enabledUnless("mode", {2}),
		number("green", 1, QT_TRANSLATE_NOOP("FlashScreenWidget", "Green:"), 0, 31).slider().enabledUnless("mode", {2}),
		number("blue", 2, QT_TRANSLATE_NOOP("FlashScreenWidget", "Blue:"), 0, 31).slider().enabledUnless("mode", {2}),
		number("strength", 3, QT_TRANSLATE_NOOP("FlashScreenWidget", "Strength:"), 0, 31).slider().enabledUnless("mode", {2})
	));

	// Shake Screen: the mode (parameter 4) is RPG Maker 2003's
	table.add(Code::ShakeScreen, "ShakeScreenWidget", palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Shake Screen")), fields(
		section(QT_TRANSLATE_NOOP("ShakeScreenWidget", "Options")),
		choice("mode", 4, {}, {
			{0, QT_TRANSLATE_NOOP("ShakeScreenWidget", "Shake Once")},
			{1, QT_TRANSLATE_NOOP("ShakeScreenWidget", "Begin Shake"), Flag::Rpg2003},
			{2, QT_TRANSLATE_NOOP("ShakeScreenWidget", "End Shake"), Flag::Rpg2003}}).radio().extension(),
		check("wait", 3, QT_TRANSLATE_NOOP("ShakeScreenWidget", "Wait for Completion")).enabledWhen("mode", {0}),
		number("time", 2, QT_TRANSLATE_NOOP("ShakeScreenWidget", "Duration:"), 0, 1000)
			.withSuffix(QT_TRANSLATE_NOOP("ShakeScreenWidget", "x0.1 sec")).enabledWhen("mode", {0}),
		// from "Weak" to "Strong"
		section(QT_TRANSLATE_NOOP("ShakeScreenWidget", "Strength")).enabledUnless("mode", {2}),
		number("strength", 0, {}, 0, 8).ticks().enabledUnless("mode", {2}),
		section(QT_TRANSLATE_NOOP("ShakeScreenWidget", "Speed")).enabledUnless("mode", {2}),
		number("speed", 1, {}, 0, 8).ticks().enabledUnless("mode", {2})
	));

	// Pan Screen
	table.add(Code::PanScreen, "PanScreenWidget", QT_TRANSLATE_NOOP("PanScreenWidget", "Pan Screen"), fields(
		section(QT_TRANSLATE_NOOP("PanScreenWidget", "Operation")),
		// Maniac Patch: a lock that teleports do not move (9), and the
		// scrolling by pixels: shifted or to a position, at a speed (0.001
		// pixel a frame) or in a number of frames (4 to 7)
		choice("operation", 0, {}, {
			{0, QT_TRANSLATE_NOOP("PanScreenWidget", "Lock Pan State")},
			{9, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Lock Even When Teleporting")), Flag::Maniac},
			{1, QT_TRANSLATE_NOOP("PanScreenWidget", "Unlock Pan State")},
			{2, QT_TRANSLATE_NOOP("PanScreenWidget", "Pan Screen")},
			{3, QT_TRANSLATE_NOOP("PanScreenWidget", "Return to Origin")},
			{4, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Shift by Pixels")), Flag::Maniac},
			{5, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Shift by Pixels in Frames")), Flag::Maniac},
			{6, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Scroll to Pixel Position")), Flag::Maniac},
			{7, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Scroll to Pixel Position in Frames")), Flag::Maniac}})
			.radio().withDefault(2).maniacColumns(3),
		// a cross of radio buttons, as RPG Maker 2003
		section(QT_TRANSLATE_NOOP("PanScreenWidget", "Direction")),
		choice("direction", 1, {}, {
			{0, QT_TRANSLATE_NOOP("PanScreenWidget", "Up")},
			{3, QT_TRANSLATE_NOOP("PanScreenWidget", "Left")},
			{1, QT_TRANSLATE_NOOP("PanScreenWidget", "Right")},
			{2, QT_TRANSLATE_NOOP("PanScreenWidget", "Down")}}).cross().enabledWhen("operation", {2}),
		section(QT_TRANSLATE_NOOP("PanScreenWidget", "Tiles")),
		number("distance", 2, {}, 0, 9999).withDefault(1).enabledWhen("operation", {2}),
		section(QT_TRANSLATE_NOOP("PanScreenWidget", "Transition Speed")),
		choice("speed", 3, {}, {
			{1, QT_TRANSLATE_NOOP("PanScreenWidget", "1: One-Eighth Normal")},
			{2, QT_TRANSLATE_NOOP("PanScreenWidget", "2: One-Fourth Normal")},
			{3, QT_TRANSLATE_NOOP("PanScreenWidget", "3: One-Half Normal")},
			{4, QT_TRANSLATE_NOOP("PanScreenWidget", "4: Normal")},
			{5, QT_TRANSLATE_NOOP("PanScreenWidget", "5: Twice Normal")},
			{6, QT_TRANSLATE_NOOP("PanScreenWidget", "6: Four Times Normal")},
			{0, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "0: Instantly")), Flag::Maniac}})
			.withDefault(4).enabledWhen("operation", {2, 3}),
		check("wait", 4, QT_TRANSLATE_NOOP("PanScreenWidget", "Wait for completion")).bit(0).enabledWhen("operation", {2, 3, 4, 5, 6, 7}),
		// Maniac Patch: the pixels, their modes in the nibbles of p1
		section(in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Pixel Scrolling"))),
		modalNumber(number("pixelX", 2, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "X (pixels)")), -9999999, 9999999)
			.when("operation", {4, 5, 6, 7}).maniacOnly(), 1, 0),
		modalNumber(number("pixelY", 3, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Y (pixels)")), -9999999, 9999999)
			.when("operation", {4, 5, 6, 7}).maniacOnly(), 1, 1),
		// 0.001 pixel a frame, or frames
		modalNumber(number("pixelSpeed", 5, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Speed or frames")), -9999999, 9999999)
			.when("operation", {4, 5, 6, 7}).maniacOnly().extension(), 1, 2),
		check("centered", 4, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Position of the center of the screen")))
			.bit(1).when("operation", {6, 7}).maniacOnly(),
		check("relative", 4, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Relative to the current position")))
			.bit(2).when("operation", {6, 7}).maniacOnly()
	));

	// Weather Effects: fog and sandstorm are RPG Maker 2003's
	table.add(Code::WeatherEffects, "WeatherEffectsWidget", palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Weather Effects")), fields(
		section(QT_TRANSLATE_NOOP("WeatherEffectsWidget", "Type")),
		choice("type", 0, {}, {
			{0, QT_TRANSLATE_NOOP("WeatherEffectsWidget", "No Weather")},
			{1, QT_TRANSLATE_NOOP("WeatherEffectsWidget", "Rain")},
			{2, QT_TRANSLATE_NOOP("WeatherEffectsWidget", "Snow")},
			{3, QT_TRANSLATE_NOOP("WeatherEffectsWidget", "Fog"), Flag::Rpg2003},
			{4, QT_TRANSLATE_NOOP("WeatherEffectsWidget", "Sandstorm"), Flag::Rpg2003}}).radio(),
		section(QT_TRANSLATE_NOOP("WeatherEffectsWidget", "Power")),
		choice("power", 1, {}, {
			{0, QT_TRANSLATE_NOOP("WeatherEffectsWidget", "Weak")},
			{1, QT_TRANSLATE_NOOP("WeatherEffectsWidget", "Medium")},
			{2, QT_TRANSLATE_NOOP("WeatherEffectsWidget", "Strong")}}).radio()
	));

	// Show Picture: RPG Maker 2003 1.12 and Maniac Patch add parameters 14-31
	// (a shorter command gets the values EasyRPG Player uses when they grow);
	// with RPG Maker 2003 1.12 the picture, its magnification and its
	// transparency can come from variables (modes in p17, p20, p21), with the
	// Maniac Patch the other values too, and from pointers
	table.custom(Code::ShowPicture, "PictureWidget", in("ShowPictureWidget", QT_TRANSLATE_NOOP("ShowPictureWidget", "Show Picture")),
		pictureFields(false), Flag::NoFlag);

	// Move Picture
	table.custom(Code::MovePicture, "PictureWidget", in("MovePictureWidget", QT_TRANSLATE_NOOP("MovePictureWidget", "Move Picture")),
		pictureFields(true), Flag::NoFlag);

	// Erase Picture: the selection of RPG Maker 2003 (1.12) and Maniac Patch
	table.custom(Code::ErasePicture, "ErasePictureWidget", QT_TRANSLATE_NOOP("ErasePictureWidget", "Erase Picture"), fields(
		section(QT_TRANSLATE_NOOP("ErasePictureWidget", "Picture No.")),
		choice("selection", 1, QT_TRANSLATE_NOOP("ErasePictureWidget", "Selection"), {
			{0, QT_TRANSLATE_NOOP("ErasePictureWidget", "Specific Picture")},
			{1, QT_TRANSLATE_NOOP("ErasePictureWidget", "Variable Reference")},
			{2, QT_TRANSLATE_NOOP("ErasePictureWidget", "Range")},
			{3, QT_TRANSLATE_NOOP("ErasePictureWidget", "Range from Variables"), Flag::Maniac},
			{4, QT_TRANSLATE_NOOP("ErasePictureWidget", "Indirect Variable Reference"), Flag::Maniac},
			{5, QT_TRANSLATE_NOOP("ErasePictureWidget", "All Pictures"), Flag::Maniac}}).extension().rpg2003e(),
		number("picture", 0, QT_TRANSLATE_NOOP("ErasePictureWidget", "Picture No."), 1, 9999).withDefault(1).when("selection", {0, 2}),
		number("last", 2, QT_TRANSLATE_NOOP("ErasePictureWidget", "Through Picture No."), 1, 9999).withDefault(1)
			.when("selection", {2}).extension().rpg2003e(),
		variable("variable", 0, QT_TRANSLATE_NOOP("ErasePictureWidget", "Variable")).when("selection", {1, 3, 4}).rpg2003e(),
		variable("lastVariable", 2, QT_TRANSLATE_NOOP("ErasePictureWidget", "Through Variable")).when("selection", {3}).extension().rpg2003e()
	));

	// Show Battle Animation. Maniac Patch: where it is shown in p3 (an event,
	// on the entire map with "Global Scope", a picture, a position, the one
	// in two variables), the cache of its file in bit 1 of p2, a buffer (p5,
	// several animations at once), the position (p6, p7) and the flip (p8);
	// the modes of the values in the nibbles of p4
	table.add(Code::ShowBattleAnimation, "ShowBattleAnimationWidget", QT_TRANSLATE_NOOP("ShowBattleAnimationWidget", "Show Battle Animation"), fields(
		section(QT_TRANSLATE_NOOP("ShowBattleAnimationWidget", "Battle Animation")),
		modalNumber(ref(Kind::Animation, "animation", 0).preview(), 4, 0),
		section(QT_TRANSLATE_NOOP("ShowBattleAnimationWidget", "Target")),
		choice("placement", 3, {}, {
			{0, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Follow Map Event"))},
			{1, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Follow Map Event, on the Entire Map"))},
			{2, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Follow Picture")), Flag::Maniac},
			{3, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Fixed Position")), Flag::Maniac},
			{4, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Binding")), Flag::Maniac}}).maniacOnly(),
		modalNumber(character("target", 1, {}, pictureCharacters()).when("placement", {0, 1}), 4, 1),
		modalNumber(number("picture", 1, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Picture")), 1, 9999999)
			.withDefault(1).when("placement", {2}).maniacOnly(), 4, 1),
		modalNumber(number("x", 6, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "X")), -9999999, 9999999)
			.when("placement", {3}).maniacOnly().extension(), 4, 3),
		modalNumber(number("y", 7, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Y")), -9999999, 9999999)
			.when("placement", {3}).maniacOnly().extension(), 4, 4),
		modal(variable("bindX", 6, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "X"))).when("placement", {4}).maniacOnly().extension(), 4, 3, targetModes()),
		modal(variable("bindY", 7, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Y"))).when("placement", {4}).maniacOnly().extension(), 4, 4, targetModes()),
		section(QT_TRANSLATE_NOOP("ShowBattleAnimationWidget", "Options")),
		check("wait", 2, QT_TRANSLATE_NOOP("ShowBattleAnimationWidget", "Wait for completion")).bit(0),
		check("global", 3, QT_TRANSLATE_NOOP("ShowBattleAnimationWidget", "Global Scope")).notManiac(),
		check("cache", 2, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Cache Source"))).bit(1).maniacOnly(),
		modalNumber(check("flip", 8, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Flip"))).maniacOnly().extension(), 4, 5),
		modalNumber(number("buffer", 5, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Buffer")), 0, 9999999).maniacOnly().extension(), 4, 2)
	));

	// Hero Transparency
	table.add(Code::PlayerVisibility, "PlayerVisibilityWidget", QT_TRANSLATE_NOOP("PlayerVisibilityWidget", "Player Visibility"), fields(
		section(QT_TRANSLATE_NOOP("PlayerVisibilityWidget", "Transparency State")),
		choice("state", 0, {}, {
			{0, QT_TRANSLATE_NOOP("PlayerVisibilityWidget", "Transparent")},
			{1, QT_TRANSLATE_NOOP("PlayerVisibilityWidget", "Opaque")}}).radio().withDefault(1)
	));

	// Flash Event: colors of 0-31. Maniac Patch: the modes of the event and
	// of the colors in the nibbles of p7
	table.add(Code::FlashSprite, "FlashSpriteWidget", QT_TRANSLATE_NOOP("FlashSpriteWidget", "Flash Sprite"), fields(
		section(QT_TRANSLATE_NOOP("FlashSpriteWidget", "Target")),
		modalNumber(character("target", 0, {}, pictureCharacters()), 7, 0),
		section(QT_TRANSLATE_NOOP("FlashSpriteWidget", "Color")),
		// as Flash Screen: the sample at the left of the sliders
		sample("flash"),
		modalNumber(number("red", 1, QT_TRANSLATE_NOOP("FlashSpriteWidget", "Red"), 0, 31).slider().withDefault(31), 7, 1),
		modalNumber(number("green", 2, QT_TRANSLATE_NOOP("FlashSpriteWidget", "Green"), 0, 31).slider().withDefault(31), 7, 2),
		modalNumber(number("blue", 3, QT_TRANSLATE_NOOP("FlashSpriteWidget", "Blue"), 0, 31).slider().withDefault(31), 7, 3),
		modalNumber(number("strength", 4, QT_TRANSLATE_NOOP("FlashSpriteWidget", "Strength"), 0, 31).slider().withDefault(31), 7, 4),
		section(QT_TRANSLATE_NOOP("FlashSpriteWidget", "Flash Cycle Time")),
		number("time", 5, {}, 0, 10000).withDefault(5).withSuffix(QT_TRANSLATE_NOOP("FlashSpriteWidget", " × 0.1 s")),
		section(QT_TRANSLATE_NOOP("FlashSpriteWidget", "Option")),
		check("wait", 6, QT_TRANSLATE_NOOP("FlashSpriteWidget", "Wait for completion"))
	));

	// Move Event: the moves after the four parameters (MoveRouteCodec)
	table.custom(Code::MoveEvent, "MoveRouteDialog", QT_TRANSLATE_NOOP("MoveRouteDialog", "Move Event"), fields(
		character("target", 0, QT_TRANSLATE_NOOP("MoveRouteDialog", "Target"), {
			{10001, QT_TRANSLATE_NOOP("MoveRouteDialog", "Hero")},
			{10002, QT_TRANSLATE_NOOP("MoveRouteDialog", "Boat")},
			{10003, QT_TRANSLATE_NOOP("MoveRouteDialog", "Ship")},
			{10004, QT_TRANSLATE_NOOP("MoveRouteDialog", "Airship")},
			{10005, QT_TRANSLATE_NOOP("MoveRouteDialog", "This Event")}}).withDefault(10005),
		choice("frequency", 1, QT_TRANSLATE_NOOP("MoveRouteDialog", "Frequency"), {
			{1, literal("1")}, {2, literal("2")}, {3, literal("3")}, {4, literal("4")},
			{5, literal("5")}, {6, literal("6")}, {7, literal("7")}, {8, literal("8")}}).withDefault(6),
		field(Kind::MoveRoute, "route", 4, {}),
		// the other bits of parameter 2 are Maniac Patch flags, kept: bits 8-11
		// the target's mode (a variable, a variable pointer), set by the editor
		check("repeat", 2, QT_TRANSLATE_NOOP("MoveRouteDialog", "Repeat the moves")).bit(0),
		mode("targetMode", QT_TRANSLATE_NOOP("MoveRouteDialog", "Target"), 2, 2, numberModes()).hidden().maniac(),
		check("skippable", 3, QT_TRANSLATE_NOOP("MoveRouteDialog", "Skip moves that cannot be done"))
	));
}

namespace {
/** Fields among list enabled only when the field id has one of values */
Fields enabledOnlyWhen(Fields list, std::initializer_list<std::string_view> ids, const char* id, const std::vector<int>& values) {
	for (auto& one : list) {
		if (std::find(ids.begin(), ids.end(), one.id) != ids.end()) {
			one.enabled.push_back({id, values, false});
		}
	}
	return list;
}

// Enable Teleport, Escape, Saving and System Menu
void access(Table& table, Code code, const char* title) {
	table.add(code, "EnableDisableWidget", palette(title), fields(
		choice("access", 0, {}, {
			{0, QT_TRANSLATE_NOOP("EnableDisableWidget", "Forbid")},
			{1, QT_TRANSLATE_NOOP("EnableDisableWidget", "Allow")}}).radio()
	));
}
}

// Wait, music and sounds, keys, and the settings of the map
void addMediaAndMap(Table& table) {
	// Wait: a time, or (RPG Maker 2003) until a key is pressed. Maniac
	// Patch: frames (bit 8 of p1: 256), the time's mode in p2
	table.add(Code::Wait, "WaitWidget", QT_TRANSLATE_NOOP("WaitWidget", "Wait"), fields(
		choice("mode", 1, {}, {
			{0, QT_TRANSLATE_NOOP("WaitWidget", "Wait for")},
			{1, QT_TRANSLATE_NOOP("WaitWidget", "Wait until a key is pressed"), Flag::Rpg2003}}).bitsAt(0, 8).radio(),
		// one of them on the row, in the unit chosen
		modalNumber(number("time", 0, {}, 0, 9999).withSuffix(QT_TRANSLATE_NOOP("WaitWidget", " × 0.1 s"))
			.unless("inFrames", {1}).enabledWhen("mode", {0}).inlined(), 2, -1),
		modalNumber(number("frames", 0, {}, 0, 9999).withSuffix(in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", " frames")))
			.when("inFrames", {1}).enabledWhen("mode", {0}).inlined().maniacOnly(), 2, -1),
		check("inFrames", 1, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "In frames (1/60 s)")))
			.bit(8).enabledWhen("mode", {0}).maniacOnly()
	));

	// Play BGM
	table.add(Code::PlayBGM, "MediaAudioWidget", in("PlayBGMWidget", QT_TRANSLATE_NOOP("PlayBGMWidget", "Play BGM")), fields(
		section(QT_TRANSLATE_NOOP("MediaAudioWidget", "BGM")),
		// Maniac Patch: modes in p4, the file's string in p5
		withModes(fields(audioFile(MUSIC), fadeIn(0), audio(1)), 4, 5)
	));

	// Fade Out BGM
	table.add(Code::FadeOutBGM, "FadeOutBGMWidget", QT_TRANSLATE_NOOP("FadeOutBGMWidget", "Fade Out BGM"), fields(
		section(QT_TRANSLATE_NOOP("FadeOutBGMWidget", "Fade Out Time")),
		// RPG Maker's slider of 0 to 20 seconds, with buttons to hear it.
		// Maniac Patch: the time in a variable (its mode in p1)
		modalNumber(number("time", 0, {}, 0, 20000).ticks()
			.withSuffix(QT_TRANSLATE_NOOP("FadeOutBGMWidget", " ms")).withStep(1000), 1, -1),
		sample("fade").inlined()
	));

	// Play Sound Effect
	table.add(Code::PlaySound, "MediaAudioWidget", in("PlaySoundWidget", QT_TRANSLATE_NOOP("PlaySoundWidget", "Play Sound Effect")), fields(
		section(QT_TRANSLATE_NOOP("MediaAudioWidget", "Sound Effect")),
		// Maniac Patch: modes in p3, the file's string in p4
		withModes(fields(audioFile(SOUND), audio(0)), 3, 4)
	));

	// Play Movie: the position, or the variables holding it
	table.add(Code::PlayMovie, "PlayMovieWidget", QT_TRANSLATE_NOOP("PlayMovieWidget", "Play Movie"), fields(
		section(QT_TRANSLATE_NOOP("PlayMovieWidget", "Movie File")),
		file("movie", {}, MOVIE),
		section(QT_TRANSLATE_NOOP("PlayMovieWidget", "Resolution")),
		number("width", 3, QT_TRANSLATE_NOOP("PlayMovieWidget", "Width"), 1, 9999).withDefault(320),
		number("height", 4, QT_TRANSLATE_NOOP("PlayMovieWidget", "Height"), 1, 9999).withDefault(240),
		section(QT_TRANSLATE_NOOP("PlayMovieWidget", "Coordinates of Upper-Left Pixel")),
		choice("position", 0, {}, {
			{0, QT_TRANSLATE_NOOP("PlayMovieWidget", "Specific Coordinates")},
			{1, QT_TRANSLATE_NOOP("PlayMovieWidget", "Variable Reference")},
			{2, in("PictureWidget", QT_TRANSLATE_NOOP("PictureWidget", "Variable Pointer")), Flag::Maniac}}).radio(),
		number("x", 1, QT_TRANSLATE_NOOP("PlayMovieWidget", "X"), -9999, 9999).when("position", {0}),
		number("y", 2, QT_TRANSLATE_NOOP("PlayMovieWidget", "Y"), -9999, 9999).when("position", {0}),
		variable("xVariable", 1, QT_TRANSLATE_NOOP("PlayMovieWidget", "X")).when("position", {1, 2}),
		variable("yVariable", 2, QT_TRANSLATE_NOOP("PlayMovieWidget", "Y")).when("position", {1, 2})
	));

	// Key Input Processing: the place of each key depends on the engine and
	// on the number of parameters (RPG Maker 2000, 2003 before and after
	// 1.08). The fields are the ten parameters of a new command, read by
	// both engines; the 2003 layouts also have the number and operator keys
	// and the time taken, and pack the decision and cancel keys in bit 0
	table.custom(Code::KeyInputProc, "KeyInputProcWidget", QT_TRANSLATE_NOOP("KeyInputProcWidget", "Key Input Processing"), fields(
		section(QT_TRANSLATE_NOOP("KeyInputProcWidget", "Store Key Code in")),
		variable("variable", 0, QT_TRANSLATE_NOOP("KeyInputProcWidget", "Variable")),
		section(QT_TRANSLATE_NOOP("KeyInputProcWidget", "Option")),
		check("wait", 1, QT_TRANSLATE_NOOP("KeyInputProcWidget", "Wait Until Key Pressed")),
		section(QT_TRANSLATE_NOOP("KeyInputProcWidget", "Keys to Process")),
		check("down", 6, QT_TRANSLATE_NOOP("KeyInputProcWidget", "Down Key (1)")),
		check("left", 7, QT_TRANSLATE_NOOP("KeyInputProcWidget", "Left Key (2)")),
		check("right", 8, QT_TRANSLATE_NOOP("KeyInputProcWidget", "Right Key (3)")),
		check("up", 9, QT_TRANSLATE_NOOP("KeyInputProcWidget", "Up Key (4)")),
		check("decision", 3, QT_TRANSLATE_NOOP("KeyInputProcWidget", "Decision Key (5)")).bit(0),
		check("cancel", 4, QT_TRANSLATE_NOOP("KeyInputProcWidget", "Cancel Key (6)")).bit(0),
		check("shift", 5, QT_TRANSLATE_NOOP("KeyInputProcWidget", "Shift Key (7)")),
		// Maniac Patch: the mouse, in bit 1 of the decision, cancel, Shift,
		// down and up keys of RPG Maker 2003's newer layout
		section(in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Mouse"))),
		check("mouseLeft", 3, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Left Button (1005)"))).bit(1).maniacOnly(),
		check("mouseRight", 4, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Right Button (1006)"))).bit(1).maniacOnly(),
		check("mouseMiddle", 9, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Middle Button (1007)"))).bit(1).maniacOnly(),
		check("wheelDown", 10, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Wheel Down (1001)"))).bit(1).maniacOnly(),
		check("wheelUp", 13, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Wheel Up (1004)"))).bit(1).maniacOnly()
	));

	// Change Chipset: the Maniac Patch's mode of the chipset in p1 (bit 0 alone:
	// a variable, also in other engines)
	table.add(Code::ChangeMapTileset, "LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Change Map Tileset"), fields(
		section(QT_TRANSLATE_NOOP("LocationCommandWidget", "New Tileset")),
		modalNumber(ref(Kind::Chipset, "chipset", 0, QT_TRANSLATE_NOOP("LocationCommandWidget", "Tileset")), 1, 0)
	));

	// Change Panorama: the Maniac Patch's modes of the name (nibble 0 of
	// p6, its string in p7) and of the speeds (nibbles 4 and 6)
	table.add(Code::ChangePBG, "LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Change Parallax Background"), fields(
		section(QT_TRANSLATE_NOOP("LocationCommandWidget", "Graphic")),
		modalText(file("graphic", {}, PANORAMA).preview(), 6, 0, 7),
		section(QT_TRANSLATE_NOOP("LocationCommandWidget", "Options")),
		check("horizontal", 0, QT_TRANSLATE_NOOP("LocationCommandWidget", "Horizontal Scrolling")),
		check("horizontalAuto", 2, QT_TRANSLATE_NOOP("LocationCommandWidget", "Horizontal Autoscroll")).enabledUnless("horizontal", {0}),
		modalNumber(number("horizontalSpeed", 3, QT_TRANSLATE_NOOP("LocationCommandWidget", "Horizontal Speed"), -8, 8)
			.enabledUnless("horizontal", {0}).enabledUnless("horizontalAuto", {0}), 6, 4),
		check("vertical", 1, QT_TRANSLATE_NOOP("LocationCommandWidget", "Vertical Scrolling")),
		check("verticalAuto", 4, QT_TRANSLATE_NOOP("LocationCommandWidget", "Vertical Autoscroll")).enabledUnless("vertical", {0}),
		modalNumber(number("verticalSpeed", 5, QT_TRANSLATE_NOOP("LocationCommandWidget", "Vertical Speed"), -8, 8)
			.enabledUnless("vertical", {0}).enabledUnless("verticalAuto", {0}), 6, 6)
	));

	// Change Encounter Rate
	table.add(Code::ChangeEncounterSteps, "LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Change Encounter Rate"), fields(
		section(QT_TRANSLATE_NOOP("LocationCommandWidget", "New Rate")),
		number("steps", 0, QT_TRANSLATE_NOOP("LocationCommandWidget", "Steps Between Encounters"), 0, 9999)
	));

	// Change Single Tile
	table.add(Code::TileSubstitution, "LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Tile Substitution"), fields(
		section(QT_TRANSLATE_NOOP("LocationCommandWidget", "Tile Layer")),
		choice("layer", 0, {}, {
			{0, QT_TRANSLATE_NOOP("LocationCommandWidget", "Lower Layer")},
			{1, QT_TRANSLATE_NOOP("LocationCommandWidget", "Upper Layer")}}).radio(),
		section(QT_TRANSLATE_NOOP("LocationCommandWidget", "Original Tile")),
		field(Kind::Tile, "original", 1, {}).withRange(0, 143).withLink("layer").preview(),
		section(QT_TRANSLATE_NOOP("LocationCommandWidget", "Substituted Tile")),
		field(Kind::Tile, "substitute", 2, {}).withRange(0, 143).withLink("layer").preview()
	));

	// Set Teleport Location
	table.add(Code::TeleportTargets, "LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Teleport Target Management"), fields(
		section(QT_TRANSLATE_NOOP("LocationCommandWidget", "Operation")),
		choice("operation", 0, {}, {
			{0, QT_TRANSLATE_NOOP("LocationCommandWidget", "Add Teleport Target")},
			{1, QT_TRANSLATE_NOOP("LocationCommandWidget", "Delete Teleport Target")}}).radio(),
		// deleting a target needs only its map
		enabledOnlyWhen(location(-1, 1, 2, 3), {"x", "y"}, "operation", {0}),
		section(QT_TRANSLATE_NOOP("LocationCommandWidget", "Turn Switch ON After Teleporting")),
		check("switchOn", 4, QT_TRANSLATE_NOOP("LocationCommandWidget", "Turn on")).enabledWhen("operation", {0}),
		ref(Kind::Switch, "switch", 5, QT_TRANSLATE_NOOP("LocationCommandWidget", "Switch"))
			.enabledWhen("operation", {0}).enabledUnless("switchOn", {0})
	));
	// Enable Teleport
	access(table, Code::ChangeTeleportAccess, QT_TRANSLATE_NOOP("EventCommandPalette", "Enable Teleport"));

	// Set Escape Location
	table.add(Code::EscapeTarget, "LocationCommandWidget", QT_TRANSLATE_NOOP("LocationCommandWidget", "Set Escape Target"), fields(
		location(-1, 0, 1, 2),
		section(QT_TRANSLATE_NOOP("LocationCommandWidget", "Turn Switch ON After Escaping")),
		check("switchOn", 3, QT_TRANSLATE_NOOP("LocationCommandWidget", "Turn on")),
		ref(Kind::Switch, "switch", 4, QT_TRANSLATE_NOOP("LocationCommandWidget", "Switch")).enabledUnless("switchOn", {0})
	));

	// Enable Escape
	access(table, Code::ChangeEscapeAccess, QT_TRANSLATE_NOOP("EventCommandPalette", "Enable Escape"));

	// Enable Saving
	// Enable Saving. Maniac Patch: Control System Functions (-1), the
	// functions the player cannot open in the bits of p1
	const auto allowed = [](const char* id, int bit, const char* text) {
		return check(id, 1, in("ManiacCommandWidget", text)).bit(bit).with(Flag::Inverted).when("access", {-1}).maniacOnly();
	};
	table.add(Code::ChangeSaveAccess, "EnableDisableWidget", palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Enable Saving")), fields(
		choice("access", 0, {}, {
			{0, QT_TRANSLATE_NOOP("EnableDisableWidget", "Forbid")},
			{1, QT_TRANSLATE_NOOP("EnableDisableWidget", "Allow")},
			{-1, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Control System Functions")), Flag::Maniac}}).radio(),
		section(in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Functions Allowed"))),
		allowed("allowSave", 0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Save menu")),
		allowed("allowMenu", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Party menu")),
		allowed("allowScreenMode", 3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Window and full screen (F4)")),
		allowed("allowOptions", 4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Media options (F5)")),
		allowed("allowDebug", 5, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Debug menu (F9)")),
		allowed("allowReset", 7, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Reset (F12)"))
	));

	// Enable System Menu
	access(table, Code::ChangeMainMenuAccess, QT_TRANSLATE_NOOP("EventCommandPalette", "Enable System Menu"));
}
}
