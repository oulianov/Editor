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

namespace CommandSchema::Dsl {
// RPG Maker 2003 battle commands
void addBattle2003(Table& table) {
	// Call Common Event
	table.add(Code::CallCommonEvent, "CallCommonEventWidget", QT_TRANSLATE_NOOP("CallCommonEventWidget", "Call Common Event"), fields(
		section(QT_TRANSLATE_NOOP("CallCommonEventWidget", "Event to Call")),
		ref(Kind::CommonEvent, "commonEvent", 0)
	), Flag::Rpg2003);

	// Force Flee
	table.add(Code::ForceFlee, "ForceFleeWidget", QT_TRANSLATE_NOOP("ForceFleeWidget", "Force Flee"), fields(
		section(QT_TRANSLATE_NOOP("ForceFleeWidget", "Target")),
		choice("target", 0, {}, {
			{0, QT_TRANSLATE_NOOP("ForceFleeWidget", "Party Flees")},
			{1, QT_TRANSLATE_NOOP("ForceFleeWidget", "All Monsters Flee")},
			{2, QT_TRANSLATE_NOOP("ForceFleeWidget", "Only this Monster Flees")}}).radio(),
		// Maniac Patch: the monster's mode in p3
		modalNumber(monster("monster", 1).enabledWhen("target", {2}).inlined(), 3, 0),
		section(QT_TRANSLATE_NOOP("ForceFleeWidget", "Option")),
		// checked (1, as RPG Maker 2003 writes it), a surrounded target (the
		// party: in a pincers attack) does not flee
		check("ignoreSurrounded", 2, QT_TRANSLATE_NOOP("ForceFleeWidget", "Ignore if Target is Surrounded"))
	), Flag::Rpg2003);

	// Enable Combo
	table.add(Code::EnableCombo, "EnableComboWidget", QT_TRANSLATE_NOOP("EnableComboWidget", "Enable Combo"), fields(
		section(QT_TRANSLATE_NOOP("EnableComboWidget", "Parameters")),
		// Maniac Patch: their modes in p3
		modalNumber(ref(Kind::Actor, "hero", 0, QT_TRANSLATE_NOOP("EnableComboWidget", "Target Hero")), 3, 0),
		modalNumber(ref(Kind::BattleCommand, "command", 1, QT_TRANSLATE_NOOP("EnableComboWidget", "Target Battle Command")), 3, 1),
		modalNumber(number("repetitions", 2, QT_TRANSLATE_NOOP("EnableComboWidget", "Number of Repetitions"), 1, 99), 3, 2)
	), Flag::Rpg2003);

	// Change Class
	table.add(Code::ChangeClass, "HeroCommandWidget", QT_TRANSLATE_NOOP("HeroCommandWidget", "Change Class"), fields(
		partyOperand(QT_TRANSLATE_NOOP("HeroCommandWidget", "Target"), 0),
		section(QT_TRANSLATE_NOOP("HeroCommandWidget", "Class")),
		// Maniac Patch: its mode in nibble 1 of p7
		modalNumber(ref(Kind::Class, "class", 2)
			.withItems({{0, QT_TRANSLATE_NOOP("HeroCommandWidget", "(None)")}}).withDefault(0), 7, 1),
		section(QT_TRANSLATE_NOOP("HeroCommandWidget", "Level")),
		choice("level", 3, {}, {
			{0, QT_TRANSLATE_NOOP("HeroCommandWidget", "Retain Current Level")},
			{1, QT_TRANSLATE_NOOP("HeroCommandWidget", "Character Becomes Level 1")}}).inColumns(1),
		section(QT_TRANSLATE_NOOP("HeroCommandWidget", "Learned Skills")),
		choice("skills", 4, {}, {
			{0, QT_TRANSLATE_NOOP("HeroCommandWidget", "No Change in Skills")},
			{1, QT_TRANSLATE_NOOP("HeroCommandWidget", "Add Skills up to Current Level in New Class and Delete Old Skills")},
			{2, QT_TRANSLATE_NOOP("HeroCommandWidget", "Add Skills up to Current Level in New Class to Old Skills")}}).inColumns(1),
		section(QT_TRANSLATE_NOOP("HeroCommandWidget", "Base Statistics")),
		choice("statistics", 5, {}, {
			{0, QT_TRANSLATE_NOOP("HeroCommandWidget", "No Change in Statistics")},
			{1, QT_TRANSLATE_NOOP("HeroCommandWidget", "Halve Statistics")},
			{2, QT_TRANSLATE_NOOP("HeroCommandWidget", "Change Statistics to Level 1 in New Class")},
			{3, QT_TRANSLATE_NOOP("HeroCommandWidget", "Change Statistics to Current Level in New Class")}}).inColumns(1),
		section(QT_TRANSLATE_NOOP("HeroCommandWidget", "Option")),
		check("message", 6, QT_TRANSLATE_NOOP("HeroCommandWidget", "Show Level-up Message if Level Differs After Class Change"))
	), Flag::Rpg2003);

	// Change Battle Commands
	table.add(Code::ChangeBattleCommands, "HeroCommandWidget", QT_TRANSLATE_NOOP("HeroCommandWidget", "Change Battle Commands"), fields(
		partyOperand(QT_TRANSLATE_NOOP("HeroCommandWidget", "Target"), 0),
		section(QT_TRANSLATE_NOOP("HeroCommandWidget", "Battle Command")),
		// "All" (0) only means something for Remove
		// Maniac Patch: its mode in nibble 1 of p4
		modalNumber(ref(Kind::BattleCommand, "command", 2, QT_TRANSLATE_NOOP("HeroCommandWidget", "Command:"))
			.withItems({{0, QT_TRANSLATE_NOOP("HeroCommandWidget", "All")}}), 4, 1),
		choice("operation", 3, QT_TRANSLATE_NOOP("HeroCommandWidget", "Operation:"), {
			{0, QT_TRANSLATE_NOOP("HeroCommandWidget", "Remove")},
			{1, QT_TRANSLATE_NOOP("HeroCommandWidget", "Add")}})
	), Flag::Rpg2003);
}

// Messages, switches, variables, money, items, party and heroes
void addMessagesAndParty(Table& table) {
	// Show Message: its text over several lines, with the message codes
	table.custom(Code::ShowMessage, "ShowMessageWidget", QT_TRANSLATE_NOOP("ShowMessageWidget", "Show message"), fields(
		field(Kind::Lines, "message", StringIndex, {})
	));

	// Message Options
	table.add(Code::MessageOptions, "MessageOptionsWidget", QT_TRANSLATE_NOOP("MessageOptionsWidget", "Message Options"), fields(
		section(QT_TRANSLATE_NOOP("MessageOptionsWidget", "Window type")),
		choice("type", 0, {}, {
			{0, QT_TRANSLATE_NOOP("MessageOptionsWidget", "Normal")},
			{1, QT_TRANSLATE_NOOP("MessageOptionsWidget", "Transparent")}}).radio(),
		section(QT_TRANSLATE_NOOP("MessageOptionsWidget", "Window position")),
		choice("position", 1, {}, {
			{0, QT_TRANSLATE_NOOP("MessageOptionsWidget", "Top")},
			{1, QT_TRANSLATE_NOOP("MessageOptionsWidget", "Middle")},
			{2, QT_TRANSLATE_NOOP("MessageOptionsWidget", "Bottom")}}).radio(),
		section(QT_TRANSLATE_NOOP("MessageOptionsWidget", "Options")),
		check("autoPosition", 2, QT_TRANSLATE_NOOP("MessageOptionsWidget", "Autoselect window position to prevent hero from being obscure")),
		check("parallel", 3, QT_TRANSLATE_NOOP("MessageOptionsWidget", "Allow other events to continue while message is shown")),
		// Maniac Patch: the size of the window, the font and the spacing, their
		// modes in the nibbles of p4 (the font's name: the string of the
		// command, or T[p7]); 0 keeps a value, -1 restores its default (a
		// font name: empty, "*"), a spacing is written plus 1
		section(maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Window Size"))),
		modalNumber(number("width", 5, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Width:")), -1, 9999999).maniacOnly().extension(), 4, 0),
		modalNumber(number("height", 6, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Height:")), -1, 9999999).maniacOnly().extension(), 4, 1),
		section(maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Font"))),
		modalText(string("fontName", maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Name:"))).maniacOnly(), 4, 2, 7),
		modalNumber(number("fontSize", 8, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Size:")), -1, 9999999).maniacOnly().extension(), 4, 3),
		section(maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Spacing"))),
		modalNumber(number("charSpacing", 9, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Char:")), -9999999, 9999999).maniacOnly().extension(), 4, 4),
		modalNumber(number("lineSpacing", 10, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Line:")), -9999999, 9999999).maniacOnly().extension(), 4, 5),
		note(maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "0 keeps a value, -1 restores its default; a spacing is written plus 1"))).maniacOnly()
	));

	// Select Face Graphic: a picker with the face and its index
	table.custom(Code::ChangeFaceGraphic, "ChangeFaceGraphicWidget", QT_TRANSLATE_NOOP("ChangeFaceGraphicWidget", "Face Graphics"), fields(
		section(QT_TRANSLATE_NOOP("ChangeFaceGraphicWidget", "Face Graphic")),
		graphic(Kind::Face, "face", 0, FACESET),
		section(QT_TRANSLATE_NOOP("ChangeFaceGraphicWidget", "Display Position")),
		// EasyRPG Player: 0 left, any other value right
		choice("position", 1, {}, {
			{0, QT_TRANSLATE_NOOP("ChangeFaceGraphicWidget", "Left")},
			{1, QT_TRANSLATE_NOOP("ChangeFaceGraphicWidget", "Right")}}).radio(),
		section(QT_TRANSLATE_NOOP("ChangeFaceGraphicWidget", "Option")),
		check("flip", 2, QT_TRANSLATE_NOOP("ChangeFaceGraphicWidget", "Flip Image Horizontally")),
		// Maniac Patch: the file from a string variable, the index from a
		// variable (their modes in p3); the face picker edits the same values
		section(in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Maniac Patch"))),
		modalText(string("fileName", QT_TRANSLATE_NOOP("ChangeFaceGraphicWidget", "File")), 3, 0, 4),
		modalNumber(number("fileIndex", 0, QT_TRANSLATE_NOOP("ChangeFaceGraphicWidget", "Index"), 0, 15), 3, 1),
		// and an animation from the index to the end index (p6), its
		// options in the bits of p5, the modes of its values in p3
		section(maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Animation"))),
		check("animated", 5, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Animation"))).bit(1).maniacOnly().extension(),
		modalNumber(number("endIndex", 6, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Animation End Index")), 0, 15)
			.maniacOnly().extension().enabledWhen("animated", {1}), 3, 2),
		modalNumber(number("interval", 7, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Animation Interval")), 0, 9999999)
			.maniacOnly().extension().enabledWhen("animated", {1}), 3, 3),
		modalNumber(number("intervalVariation", 8, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Interval Variation")), 0, 9999999)
			.maniacOnly().extension().enabledWhen("animated", {1}), 3, 4),
		modalNumber(number("framesPerCell", 9, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Frame Per Cell")), 0, 9999999)
			.maniacOnly().extension().enabledWhen("animated", {1}), 3, 5),
		modalNumber(number("framesVariation", 10, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Fpc Variation")), 0, 9999999)
			.maniacOnly().extension().enabledWhen("animated", {1}), 3, 6),
		check("forceUpdate", 5, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Force Update"))).bit(0).maniacOnly().extension(),
		check("turnaround", 5, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Enable Turnaround"))).bit(2).maniacOnly().extension()
			.enabledWhen("animated", {1}),
		check("once", 5, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Once"))).bit(3).maniacOnly().extension().enabledWhen("animated", {1}),
		check("intervalPositive", 5, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Limit Interval Variation to Positive Number")))
			.bit(4).maniacOnly().extension().enabledWhen("animated", {1}),
		check("framesPositive", 5, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Limit Fpc Variation to Positive Number")))
			.bit(5).maniacOnly().extension().enabledWhen("animated", {1}),
		check("turnaroundInterval", 5, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Apply Interval at Turnaround")))
			.bit(6).maniacOnly().extension().enabledWhen("animated", {1})
	));

	// Show Choices: the choices are the texts of its option lines, the
	// branches follow them
	table.custom(Code::ShowChoice, "ShowChoiceWidget", QT_TRANSLATE_NOOP("ShowChoiceWidget", "Show Choices"), fields(
		section(QT_TRANSLATE_NOOP("ShowChoiceWidget", "Choices")),
		section(QT_TRANSLATE_NOOP("ShowChoiceWidget", "Cancellation Behavior")),
		choice("cancel", 0, {}, {
			{0, QT_TRANSLATE_NOOP("ShowChoiceWidget", "Ignore")},
			{1, QT_TRANSLATE_NOOP("ShowChoiceWidget", "Select Choice 1")},
			{2, QT_TRANSLATE_NOOP("ShowChoiceWidget", "Select Choice 2")},
			{3, QT_TRANSLATE_NOOP("ShowChoiceWidget", "Select Choice 3")},
			{4, QT_TRANSLATE_NOOP("ShowChoiceWidget", "Select Choice 4")},
			{5, QT_TRANSLATE_NOOP("ShowChoiceWidget", "Execute Handler")}}).radio()
	));

	// Input Number: 1 to 6 digits in RPG Maker, 9 with Maniac Patch
	table.add(Code::InputNumber, "InputNumberWidget", QT_TRANSLATE_NOOP("InputNumberWidget", "Input Number"), fields(
		number("digits", 0, QT_TRANSLATE_NOOP("InputNumberWidget", "Digits Allowed"), 1, 6).withDefault(1).maniacRange(1, 9),
		variable("variable", 1, QT_TRANSLATE_NOOP("InputNumberWidget", "Store in Variable"))
	));

	// Control Switches
	table.add(Code::ControlSwitches, "SwitchOperationsWidget", palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Control Switches")), fields(
		switchOperand(QT_TRANSLATE_NOOP("SwitchOperationsWidget", "Switch"), 0),
		section(QT_TRANSLATE_NOOP("SwitchOperationsWidget", "Operation")),
		choice("operation", 3, {}, {
			{0, QT_TRANSLATE_NOOP("SwitchOperationsWidget", "Turn On")},
			{1, QT_TRANSLATE_NOOP("SwitchOperationsWidget", "Turn Off")},
			{2, QT_TRANSLATE_NOOP("SwitchOperationsWidget", "Toggle between On and Off")}}).radio()
	));

	// the values of a hero, or of a member of the party
	const Items heroFields = {
		{0, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Level")}, {1, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Experience")},
		{2, QT_TRANSLATE_NOOP("VariableOperationsWidget", "HP")}, {3, QT_TRANSLATE_NOOP("VariableOperationsWidget", "MP")},
		{4, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Maximum HP")}, {5, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Maximum MP")},
		{6, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Attack")}, {7, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Defense")},
		{8, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Intelligence")}, {9, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Agility")},
		{10, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Weapon number")}, {11, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Shield number")},
		{12, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Armor number")}, {13, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Helmet number")},
		{14, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Accessory number")},
		{15, QT_TRANSLATE_NOOP("VariableOperationsWidget", "ID"), Flag::Maniac},
		{16, QT_TRANSLATE_NOOP("VariableOperationsWidget", "ATB gauge"), Flag::Maniac},
		{17, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Experience to next level"), Flag::Maniac}};
	// Control Variables: with Maniac Patch, expressions are placed after the
	// parameters of the operand (layoutExpressions), and the arguments of the
	// functions (operands 11-25) have their modes in parameters 5 to 10
	table.custom(Code::ControlVars, "VariableOperationsWidget", palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Control Variables")), fields(
		section(QT_TRANSLATE_NOOP("VariableOperationsWidget", "Variable to change")),
		choice("target", 0, {}, {
			{0, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Specific")},
			{1, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Range")},
			{2, QT_TRANSLATE_NOOP("VariableOperationsWidget", "By Variable")},
			{3, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Range by Variables"), Flag::Maniac},
			// the expression is after the parameters of the operand, parameter 1 says where
			{4, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Expression"), Flag::Maniac}}).radio(),
		variable("variable", 1).when("target", {0}).inlined(),
		number("first", 1, {}, 1, 9999).withDefault(1).when("target", {1}).inlined(),
		number("last", 2, {}, 1, 9999).withDefault(1).when("target", {1}).inlined(),
		variable("pointer", 1).when("target", {2}).inlined(),
		variable("firstPointer", 1).when("target", {3}).inlined().maniac(),
		variable("lastPointer", 2).when("target", {3}).inlined().maniac(),
		section(QT_TRANSLATE_NOOP("VariableOperationsWidget", "Operation")),
		choice("operation", 3, {}, {
			{0, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Set e&qual")},
			{1, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Add")},
			{2, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Subtract")},
			{3, QT_TRANSLATE_NOOP("VariableOperationsWidget", "&Multiply")},
			{4, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Divide")},
			{5, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Modulus")},
			{6, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Bitwise OR"), Flag::Maniac},
			{7, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Bitwise AND"), Flag::Maniac},
			{8, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Bitwise XOR"), Flag::Maniac},
			{9, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Shift left"), Flag::Maniac},
			{10, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Shift right"), Flag::Maniac}}).radio(),
		section(QT_TRANSLATE_NOOP("VariableOperationsWidget", "Operand")),
		choice("operand", 4, {}, {
			{0, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Number")},
			{1, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Va&lue of variable")},
			{2, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Value stored in inde&x")},
			{3, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Random number between")},
			{4, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Item")},
			{5, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Hero")},
			{6, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Sprite")},
			{7, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Other")},
			{8, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Monster"), Flag::Rpg2003},
			{9, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Party member"), Flag::Maniac},
			{10, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Switch (0 or 1)"), Flag::Maniac},
			{11, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Power"), Flag::Maniac},
			{12, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Square root"), Flag::Maniac},
			{13, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Sine"), Flag::Maniac},
			{14, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Cosine"), Flag::Maniac},
			{15, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Arc tangent (atan2)"), Flag::Maniac},
			{16, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Minimum"), Flag::Maniac},
			{17, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Maximum"), Flag::Maniac},
			{18, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Absolute value"), Flag::Maniac},
			{19, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Binary operation"), Flag::Maniac},
			{20, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Comparison (ternary)"), Flag::Maniac},
			{21, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Expression"), Flag::Maniac},
			{22, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Linear interpolation"), Flag::Maniac},
			{23, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Sum of variables"), Flag::Maniac},
			{24, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Minimum of variables"), Flag::Maniac},
			{25, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Maximum of variables"), Flag::Maniac}}).radio(),
		number("number", 5, {}, -9999999, 9999999).when("operand", {0}).inlined(),
		variable("operandVariable", 5).when("operand", {1}).inlined(),
		variable("operandPointer", 5).when("operand", {2}).inlined(),
		number("randomFrom", 5, {}, -9999999, 9999999).when("operand", {3}).inlined(),
		number("randomTo", 6, {}, -9999999, 9999999).when("operand", {3}).inlined(),
		ref(Kind::Item, "item", 5).when("operand", {4}).inlined(),
		choice("itemCount", 6, {}, {
			{0, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Number held")},
			{1, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Number equipped")}}).when("operand", {4}).inlined(),
		ref(Kind::Actor, "hero", 5).when("operand", {5}).inlined(),
		choice("heroField", 6, {}, heroFields).when("operand", {5}).inlined(),
		// the same values of a member of the party
		choice("memberField", 6, {}, heroFields).when("operand", {9}).inlined().maniac(),
		character("sprite", 5, {}, {
			{10001, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Hero")},
			{10002, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Boat")},
			{10003, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Ship")},
			{10004, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Airship")},
			{10005, QT_TRANSLATE_NOOP("VariableOperationsWidget", "This Event")}}).when("operand", {6}).inlined(),
		choice("spriteField", 6, {}, {
			{0, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Map ID")}, {1, QT_TRANSLATE_NOOP("VariableOperationsWidget", "X coordinate")},
			{2, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Y coordinate")}, {3, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Facing")},
			{4, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Screen-relative X")}, {5, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Screen-relative Y")},
			{6, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Event ID"), Flag::Maniac}}).when("operand", {6}).inlined(),
		choice("other", 5, {}, {
			{0, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Money")}, {1, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Timer 1 seconds")},
			{2, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Size of party")}, {3, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Number of saves")},
			{4, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Number of battles")}, {5, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Number of victories")},
			{6, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Number of defeats")}, {7, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Number of escapes")},
			{8, QT_TRANSLATE_NOOP("VariableOperationsWidget", "MIDI ticks")}, {9, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Timer 2 seconds")},
			{10, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Date (YYMMDD)"), Flag::Maniac},
			{11, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Time (HHMMSS)"), Flag::Maniac},
			{12, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Frames"), Flag::Maniac},
			{13, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Maniac Patch version"), Flag::Maniac}}).when("operand", {7}).inlined(),
		// the monsters of the battle (troop slots from 0)
		choice("monster", 5, {}, numbered(QT_TRANSLATE_NOOP("VariableOperationsWidget", "Monster %1"), 8, 0)).when("operand", {8}).inlined(),
		choice("monsterField", 6, {}, {
			{0, QT_TRANSLATE_NOOP("VariableOperationsWidget", "HP")}, {1, QT_TRANSLATE_NOOP("VariableOperationsWidget", "MP")},
			{2, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Maximum HP")}, {3, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Maximum MP")},
			{4, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Attack")}, {5, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Defense")},
			{6, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Intelligence")}, {7, QT_TRANSLATE_NOOP("VariableOperationsWidget", "Agility")},
			{8, QT_TRANSLATE_NOOP("VariableOperationsWidget", "ID"), Flag::Maniac},
			{9, QT_TRANSLATE_NOOP("VariableOperationsWidget", "ATB gauge"), Flag::Maniac}}).when("operand", {8}).inlined(),
		choice("member", 5, {}, numbered(QT_TRANSLATE_NOOP("VariableOperationsWidget", "Member %1"), 4, 0)).when("operand", {9}).inlined().maniac(),
		ref(Kind::Switch, "switch", 5).when("operand", {10}).inlined().maniac(),
		// the words of the expression after their count in parameter 5
		field(Kind::Expression, "expression", 6, {}).when("operand", {21}).maniac()
	));

	// Timer Operations: the second timer (parameter 5) is RPG Maker 2003's
	table.add(Code::TimerOperation, "TimerOperationWidget", palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Timer Operations")), fields(
		section(QT_TRANSLATE_NOOP("TimerOperationWidget", "Select Timer")),
		choice("timer", 5, {}, {
			{0, QT_TRANSLATE_NOOP("TimerOperationWidget", "Timer 1")},
			{1, QT_TRANSLATE_NOOP("TimerOperationWidget", "Timer 2"), Flag::Rpg2003}}).radio(),
		section(QT_TRANSLATE_NOOP("TimerOperationWidget", "Operation")),
		choice("operation", 0, {}, {
			{0, QT_TRANSLATE_NOOP("TimerOperationWidget", "Set Time")},
			{1, QT_TRANSLATE_NOOP("TimerOperationWidget", "Start Timer")},
			{2, QT_TRANSLATE_NOOP("TimerOperationWidget", "Stop Timer")}}).radio(),
		onlyWhen(timerOperand(QT_TRANSLATE_NOOP("TimerOperationWidget", "Operand"), 1), "operation", {0}),
		onlyWhen(fields(
			section(QT_TRANSLATE_NOOP("TimerOperationWidget", "Options")),
			check("showTimer", 3, QT_TRANSLATE_NOOP("TimerOperationWidget", "Show Timer on Screen")),
			check("battleTimer", 4, QT_TRANSLATE_NOOP("TimerOperationWidget", "Continue Timer in Battle"))), "operation", {1})
	));

	// Change Money
	table.add(Code::ChangeGold, "ChangeMoneyWidget", palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Change Money")), fields(
		section(QT_TRANSLATE_NOOP("ChangeMoneyWidget", "Operation")),
		choice("operation", 0, {}, {
			{0, QT_TRANSLATE_NOOP("ChangeMoneyWidget", "Increase Money")},
			{1, QT_TRANSLATE_NOOP("ChangeMoneyWidget", "Decrease Money")}}).radio(),
		valueOperand("amount", QT_TRANSLATE_NOOP("ChangeMoneyWidget", "Amount"), 1)
	));

	// Change Items
	table.add(Code::ChangeItems, "ChangeItemWidget", palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Change Items")), fields(
		section(QT_TRANSLATE_NOOP("ChangeItemWidget", "Operation")),
		choice("operation", 0, {}, {
			{0, QT_TRANSLATE_NOOP("ChangeItemWidget", "Add item")},
			{1, QT_TRANSLATE_NOOP("ChangeItemWidget", "Remo&ve item")}}).radio(),
		entryOperand(Kind::Item, "item", QT_TRANSLATE_NOOP("ChangeItemWidget", "Select item"), 1),
		valueOperand("amount", QT_TRANSLATE_NOOP("ChangeItemWidget", "Amount"), 3)
	));

	// Change Party
	table.add(Code::ChangePartyMembers, "ChangePartyWidget", palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Change Party")), fields(
		section(QT_TRANSLATE_NOOP("ChangePartyWidget", "Operation")),
		choice("operation", 0, {}, {
			{0, QT_TRANSLATE_NOOP("ChangePartyWidget", "Add member")},
			{1, QT_TRANSLATE_NOOP("ChangePartyWidget", "Remo&ve member")}}).radio(),
		entryOperand(Kind::Actor, "hero", QT_TRANSLATE_NOOP("ChangePartyWidget", "Select Actor"), 1)
	));

	// Change Experience
	table.add(Code::ChangeExp, "ChangeExperienceWidget", palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Change Experience")), fields(
		partyOperand(QT_TRANSLATE_NOOP("ChangeExperienceWidget", "Actor"), 0),
		section(QT_TRANSLATE_NOOP("ChangeExperienceWidget", "Operation")),
		choice("operation", 2, {}, {
			{0, QT_TRANSLATE_NOOP("ChangeExperienceWidget", "Increase")},
			{1, QT_TRANSLATE_NOOP("ChangeExperienceWidget", "Decrease")}}).radio(),
		valueOperand("amount", QT_TRANSLATE_NOOP("ChangeExperienceWidget", "Amount"), 3),
		check("message", 5, QT_TRANSLATE_NOOP("ChangeExperienceWidget", "Show Level Up Message")).enabledWhen("operation", {0})
	));

	// Change Level
	table.add(Code::ChangeLevel, "ChangeLevelWidget", palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Change Level")), fields(
		partyOperand(QT_TRANSLATE_NOOP("ChangeLevelWidget", "Actor"), 0),
		section(QT_TRANSLATE_NOOP("ChangeLevelWidget", "Operation")),
		choice("operation", 2, {}, {
			{0, QT_TRANSLATE_NOOP("ChangeLevelWidget", "Increase")},
			{1, QT_TRANSLATE_NOOP("ChangeLevelWidget", "Decrease")}}).radio(),
		valueOperand("amount", QT_TRANSLATE_NOOP("ChangeLevelWidget", "Amount"), 3),
		check("message", 5, QT_TRANSLATE_NOOP("ChangeLevelWidget", "Show Level Up Message")).enabledWhen("operation", {0})
	));

	// Change Parameters (amounts from 0)
	table.add(Code::ChangeParameters, "HeroCommandWidget", QT_TRANSLATE_NOOP("HeroCommandWidget", "Change Base Statistics"), fields(
		partyOperand(QT_TRANSLATE_NOOP("HeroCommandWidget", "Target"), 0),
		section(QT_TRANSLATE_NOOP("HeroCommandWidget", "Operation")),
		choice("operation", 2, {}, {
			{0, QT_TRANSLATE_NOOP("HeroCommandWidget", "Increase Statistic")},
			{1, QT_TRANSLATE_NOOP("HeroCommandWidget", "Decrease Statistic")}}).radio(),
		section(QT_TRANSLATE_NOOP("HeroCommandWidget", "Statistic")),
		choice("statistic", 3, {}, {
			{0, QT_TRANSLATE_NOOP("HeroCommandWidget", "Maximum HP")}, {1, QT_TRANSLATE_NOOP("HeroCommandWidget", "Maximum MP")},
			{2, QT_TRANSLATE_NOOP("HeroCommandWidget", "Attack")}, {3, QT_TRANSLATE_NOOP("HeroCommandWidget", "Defense")},
			{4, QT_TRANSLATE_NOOP("HeroCommandWidget", "Intelligence")}, {5, QT_TRANSLATE_NOOP("HeroCommandWidget", "Agility")}}),
		valueOperand("amount", QT_TRANSLATE_NOOP("HeroCommandWidget", "Amount of Points"), 4, 0, 9999999)
	));

	// Change Skills
	table.add(Code::ChangeSkills, "HeroCommandWidget", QT_TRANSLATE_NOOP("HeroCommandWidget", "Change Skills"), fields(
		partyOperand(QT_TRANSLATE_NOOP("HeroCommandWidget", "Target"), 0),
		section(QT_TRANSLATE_NOOP("HeroCommandWidget", "Operation")),
		choice("operation", 2, {}, {
			{0, QT_TRANSLATE_NOOP("HeroCommandWidget", "Add Skill")},
			{1, QT_TRANSLATE_NOOP("HeroCommandWidget", "Remove Skill")}}).radio(),
		entryOperand(Kind::Skill, "skill", QT_TRANSLATE_NOOP("HeroCommandWidget", "Skill"), 3)
	));

	// Change Equipment: parameter 3 is the item source when equipping, the
	// slot when unequipping
	table.add(Code::ChangeEquipment, "HeroCommandWidget", QT_TRANSLATE_NOOP("HeroCommandWidget", "Change Equipped Items"), fields(
		partyOperand(QT_TRANSLATE_NOOP("HeroCommandWidget", "Target"), 0),
		section(QT_TRANSLATE_NOOP("HeroCommandWidget", "Operation")),
		choice("operation", 2, {}, {
			{0, QT_TRANSLATE_NOOP("HeroCommandWidget", "Equip Item")},
			{1, QT_TRANSLATE_NOOP("HeroCommandWidget", "Unequip Item")}}).radio(),
		onlyWhen(fields(
			section(QT_TRANSLATE_NOOP("HeroCommandWidget", "Item")),
			choice("source", 3, {}, {
				{0, QT_TRANSLATE_NOOP("HeroCommandWidget", "Specific Item")},
				{1, QT_TRANSLATE_NOOP("HeroCommandWidget", "Item with ID Stored in")}}).radio(),
			ref(Kind::Item, "item", 4).with(Flag::Equipment).when("source", {0}).inlined(),
			variable("itemVariable", 4).when("source", {1}).inlined()), "operation", {0}),
		onlyWhen(fields(
			section(QT_TRANSLATE_NOOP("HeroCommandWidget", "Slot from which to Unequip Item")),
			choice("slot", 3, {}, {
				{5, QT_TRANSLATE_NOOP("HeroCommandWidget", "All")}, {0, QT_TRANSLATE_NOOP("HeroCommandWidget", "Weapon")},
				{1, QT_TRANSLATE_NOOP("HeroCommandWidget", "Shield")}, {2, QT_TRANSLATE_NOOP("HeroCommandWidget", "Armor")},
				{3, QT_TRANSLATE_NOOP("HeroCommandWidget", "Helmet")}, {4, QT_TRANSLATE_NOOP("HeroCommandWidget", "Accessory")}})
				.inColumns(3).withDefault(5)), "operation", {1})
	));

	// Change HP
	table.add(Code::ChangeHP, "HeroCommandWidget", QT_TRANSLATE_NOOP("HeroCommandWidget", "Change HP"), fields(
		partyOperand(QT_TRANSLATE_NOOP("HeroCommandWidget", "Target"), 0),
		section(QT_TRANSLATE_NOOP("HeroCommandWidget", "Operation")),
		choice("operation", 2, {}, {
			{0, QT_TRANSLATE_NOOP("HeroCommandWidget", "Increase HP")},
			{1, QT_TRANSLATE_NOOP("HeroCommandWidget", "Decrease HP")}}).radio(),
		valueOperand("amount", QT_TRANSLATE_NOOP("HeroCommandWidget", "Amount"), 3, 0, 9999999),
		section(QT_TRANSLATE_NOOP("HeroCommandWidget", "Option")),
		// only a decrease can kill
		check("lethal", 5, QT_TRANSLATE_NOOP("HeroCommandWidget", "HP Reduction can Kill Target")).enabledWhen("operation", {1})
	));

	// Change MP
	table.add(Code::ChangeSP, "HeroCommandWidget", QT_TRANSLATE_NOOP("HeroCommandWidget", "Change MP"), fields(
		partyOperand(QT_TRANSLATE_NOOP("HeroCommandWidget", "Target"), 0),
		section(QT_TRANSLATE_NOOP("HeroCommandWidget", "Operation")),
		choice("operation", 2, {}, {
			{0, QT_TRANSLATE_NOOP("HeroCommandWidget", "Increase MP")},
			{1, QT_TRANSLATE_NOOP("HeroCommandWidget", "Decrease MP")}}).radio(),
		valueOperand("amount", QT_TRANSLATE_NOOP("HeroCommandWidget", "Amount"), 3, 0, 9999999)
	));

	// Change Condition
	// Maniac Patch: the hero in a variable pointer, the condition's mode in p4
	table.add(Code::ChangeCondition, "HeroCommandWidget", QT_TRANSLATE_NOOP("HeroCommandWidget", "Change Character Condition"), fields(
		partyOperand(QT_TRANSLATE_NOOP("HeroCommandWidget", "Target"), 0, true),
		section(QT_TRANSLATE_NOOP("HeroCommandWidget", "Operation")),
		choice("operation", 2, {}, {
			{0, QT_TRANSLATE_NOOP("HeroCommandWidget", "Add Condition")},
			{1, QT_TRANSLATE_NOOP("HeroCommandWidget", "Remove Condition")}}).radio(),
		section(QT_TRANSLATE_NOOP("HeroCommandWidget", "Condition")),
		modalNumber(ref(Kind::State, "condition", 3), 4, -1)
	));

	// Full Recovery
	table.add(Code::FullHeal, "FullHealWidget", palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Full Recovery")), fields(
		partyOperand(QT_TRANSLATE_NOOP("FullHealWidget", "Actor"), 0)
	));

	// Damage Hero
	table.add(Code::SimulatedAttack, "HeroCommandWidget", QT_TRANSLATE_NOOP("HeroCommandWidget", "Simulated Enemy Attack"), fields(
		partyOperand(QT_TRANSLATE_NOOP("HeroCommandWidget", "Target"), 0),
		section(QT_TRANSLATE_NOOP("HeroCommandWidget", "Attack")),
		number("attack", 2, QT_TRANSLATE_NOOP("HeroCommandWidget", "Attack Power:"), 0, 9999),
		number("defense", 3, QT_TRANSLATE_NOOP("HeroCommandWidget", "Defense Effect:"), 0, 100)
			.withSuffix(QT_TRANSLATE_NOOP("HeroCommandWidget", " %")),
		number("intelligence", 4, QT_TRANSLATE_NOOP("HeroCommandWidget", "Intelligence Effect:"), 0, 100)
			.withSuffix(QT_TRANSLATE_NOOP("HeroCommandWidget", " %")),
		number("variance", 5, QT_TRANSLATE_NOOP("HeroCommandWidget", "Variance:"), 0, 10),
		section(QT_TRANSLATE_NOOP("HeroCommandWidget", "Store Amount of Damage Dealt")),
		check("store", 6, QT_TRANSLATE_NOOP("HeroCommandWidget", "Store in Variable")),
		variable("variable", 7, QT_TRANSLATE_NOOP("HeroCommandWidget", "Variable:")).enabledUnless("store", {0})
	));

	// Change Hero Name: a new hero suggests its name, unless one was typed.
	// Maniac Patch: the hero from a variable, the name from a string (modes in p1)
	table.add(Code::ChangeHeroName, "ChangeActorNameWidget", palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Change Hero Name")), fields(
		modalNumber(ref(Kind::Actor, "hero", 0, QT_TRANSLATE_NOOP("ChangeActorNameWidget", "Actor:")), 1, 0),
		// the length of a hero's name in the database
		modalText(string("name", QT_TRANSLATE_NOOP("ChangeActorNameWidget", "New Name:")).withLimit(12), 1, 1, 2)
	));

	// Change Hero Title: the same with the title
	table.add(Code::ChangeHeroTitle, "ChangeActorTitleWidget", palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Change Hero Title")), fields(
		modalNumber(ref(Kind::Actor, "hero", 0, QT_TRANSLATE_NOOP("ChangeActorTitleWidget", "Actor:")), 1, 0),
		modalText(string("title", QT_TRANSLATE_NOOP("ChangeActorTitleWidget", "New Title:")).withLimit(12), 1, 1, 2)
	));

	// Change Hero Graphic: a picker; a new hero shows its graphic. Maniac
	// Patch: the modes of the hero, the file (a string, in p4) and the index in p3
	table.custom(Code::ChangeSpriteAssociation, "ChangeActorGraphicWidget", palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Change Hero Graphic")), fields(
		section(QT_TRANSLATE_NOOP("ChangeActorGraphicWidget", "Actor")),
		modalNumber(ref(Kind::Actor, "hero", 0), 3, 0),
		section(QT_TRANSLATE_NOOP("ChangeActorGraphicWidget", "Character Graphic")),
		graphic(Kind::Charset, "graphic", 1, CHARSET),
		check("translucent", 2, QT_TRANSLATE_NOOP("ChangeActorGraphicWidget", "Translucent")),
		section(in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Maniac Patch"))),
		modalText(string("fileName", QT_TRANSLATE_NOOP("ChangeActorGraphicWidget", "File")), 3, 1, 4),
		modalNumber(number("fileIndex", 1, QT_TRANSLATE_NOOP("ChangeActorGraphicWidget", "Index"), 0, 7), 3, 2)
	));

	// Change Hero Face: a picker; a new hero shows its face. Maniac Patch:
	// the modes of the hero, the file (a string, in p3) and the index in p2
	table.custom(Code::ChangeActorFace, "ChangeActorFaceWidget", palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Change Hero Face")), fields(
		section(QT_TRANSLATE_NOOP("ChangeActorFaceWidget", "Actor")),
		modalNumber(ref(Kind::Actor, "hero", 0), 2, 0),
		section(QT_TRANSLATE_NOOP("ChangeActorFaceWidget", "Faceset")),
		graphic(Kind::Face, "face", 1, FACESET),
		section(in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Maniac Patch"))),
		modalText(string("fileName", QT_TRANSLATE_NOOP("ChangeActorFaceWidget", "File")), 2, 1, 3),
		modalNumber(number("fileIndex", 1, QT_TRANSLATE_NOOP("ChangeActorFaceWidget", "Index"), 0, 15), 2, 2)
	));

	// Change Vehicle Graphic: a picker; a new vehicle shows its graphic
	table.custom(Code::ChangeVehicleGraphic, "ChangeVehicleGraphicWidget", palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Change Vehicle Graphic")), fields(
		section(QT_TRANSLATE_NOOP("ChangeVehicleGraphicWidget", "Vehicle")),
		choice("vehicle", 0, {}, {
			{0, QT_TRANSLATE_NOOP("ChangeVehicleGraphicWidget", "Boat")},
			{1, QT_TRANSLATE_NOOP("ChangeVehicleGraphicWidget", "Ship")},
			{2, QT_TRANSLATE_NOOP("ChangeVehicleGraphicWidget", "Airship")}}).radio(),
		section(QT_TRANSLATE_NOOP("ChangeVehicleGraphicWidget", "Graphic")),
		graphic(Kind::Charset, "graphic", 1, CHARSET)
	));
}

// System settings, battles, shops and inns
void addSystemAndScenes(Table& table) {
	// Change System BGM
	table.add(Code::ChangeSystemBGM, "MediaAudioWidget", in("ChangeSystemBGMWidget", QT_TRANSLATE_NOOP("ChangeSystemBGMWidget", "Change System BGM")), fields(
		section(QT_TRANSLATE_NOOP("MediaAudioWidget", "Event")),
		choice("event", 0, {}, {
			{0, QT_TRANSLATE_NOOP("MediaAudioWidget", "Battle")}, {1, QT_TRANSLATE_NOOP("MediaAudioWidget", "Victory")},
			{2, QT_TRANSLATE_NOOP("MediaAudioWidget", "Inn")}, {3, QT_TRANSLATE_NOOP("MediaAudioWidget", "Skiff")},
			{4, QT_TRANSLATE_NOOP("MediaAudioWidget", "Ship")}, {5, QT_TRANSLATE_NOOP("MediaAudioWidget", "Airship")},
			{6, QT_TRANSLATE_NOOP("MediaAudioWidget", "Game Over")}}),
		section(QT_TRANSLATE_NOOP("MediaAudioWidget", "Associated BGM")),
		// Maniac Patch: modes in p5, the file's string in p6
		withModes(fields(audioFile(MUSIC), fadeIn(1), audio(2)), 5, 6)
	));

	// Change System SE
	table.add(Code::ChangeSystemSFX, "MediaAudioWidget", in("ChangeSystemSFXWidget", QT_TRANSLATE_NOOP("ChangeSystemSFXWidget", "Change System Sound Effects")), fields(
		section(QT_TRANSLATE_NOOP("MediaAudioWidget", "Event")),
		choice("event", 0, {}, {
			{0, QT_TRANSLATE_NOOP("MediaAudioWidget", "Cursor")}, {1, QT_TRANSLATE_NOOP("MediaAudioWidget", "Decision")},
			{2, QT_TRANSLATE_NOOP("MediaAudioWidget", "Cancel")}, {3, QT_TRANSLATE_NOOP("MediaAudioWidget", "Buzzer")},
			{4, QT_TRANSLATE_NOOP("MediaAudioWidget", "Begin Battle")}, {5, QT_TRANSLATE_NOOP("MediaAudioWidget", "Escape")},
			{6, QT_TRANSLATE_NOOP("MediaAudioWidget", "Enemy Attacks")}, {7, QT_TRANSLATE_NOOP("MediaAudioWidget", "Enemy Damage")},
			{8, QT_TRANSLATE_NOOP("MediaAudioWidget", "Ally Damage")}, {9, QT_TRANSLATE_NOOP("MediaAudioWidget", "Evasion")},
			{10, QT_TRANSLATE_NOOP("MediaAudioWidget", "Enemy Defeated")}, {11, QT_TRANSLATE_NOOP("MediaAudioWidget", "Use Item")}}),
		section(QT_TRANSLATE_NOOP("MediaAudioWidget", "Associated Sound")),
		// Maniac Patch: modes in p4, the file's string in p5
		withModes(fields(audioFile(SOUND), audio(1)), 4, 5)
	));

	// Change System Graphics: the Maniac Patch's mode of the file in p2, its string in p3
	table.add(Code::ChangeSystemGraphics, "ChangeSystemGraphicsWidget", QT_TRANSLATE_NOOP("ChangeSystemGraphicsWidget", "Change System Graphics"), fields(
		section(QT_TRANSLATE_NOOP("ChangeSystemGraphicsWidget", "System Graphic")),
		modalText(file("graphic", {}, SYSTEM), 2, 0, 3),
		section(QT_TRANSLATE_NOOP("ChangeSystemGraphicsWidget", "Graphic Pattern")),
		choice("pattern", 0, {}, {
			{0, QT_TRANSLATE_NOOP("ChangeSystemGraphicsWidget", "Stretch to Fit")},
			{1, QT_TRANSLATE_NOOP("ChangeSystemGraphicsWidget", "Tiled Display")}}).radio(),
		section(QT_TRANSLATE_NOOP("ChangeSystemGraphicsWidget", "Text Font")),
		choice("font", 1, {}, {
			{0, QT_TRANSLATE_NOOP("ChangeSystemGraphicsWidget", "MS Gothic")},
			{1, QT_TRANSLATE_NOOP("ChangeSystemGraphicsWidget", "MS Mincho")}}).radio()
	));

	// Change Screen Transitions: the transitions that show the screen for the odd events
	table.add(Code::ChangeScreenTransitions, "ChangeScreenTransitionsWidget",
		QT_TRANSLATE_NOOP("ChangeScreenTransitionsWidget", "Change Screen Transitions"), fields(
		section(QT_TRANSLATE_NOOP("ChangeScreenTransitionsWidget", "Event")),
		choice("event", 0, {}, {
			{0, QT_TRANSLATE_NOOP("ChangeScreenTransitionsWidget", "Teleport/Erase")},
			{1, QT_TRANSLATE_NOOP("ChangeScreenTransitionsWidget", "Teleport/Show")},
			{2, QT_TRANSLATE_NOOP("ChangeScreenTransitionsWidget", "Begin Battle/Erase")},
			{3, QT_TRANSLATE_NOOP("ChangeScreenTransitionsWidget", "Begin Battle/Show")},
			{4, QT_TRANSLATE_NOOP("ChangeScreenTransitionsWidget", "End Battle/Erase")},
			{5, QT_TRANSLATE_NOOP("ChangeScreenTransitionsWidget", "End Battle/Show")}}),
		section(QT_TRANSLATE_NOOP("ChangeScreenTransitionsWidget", "Associated Transition")),
		choice("erase", 1, {}, transitions(false) + Items{
			{20, in("ScreenTransitionWidget", QT_TRANSLATE_NOOP("ScreenTransitionWidget", "No Transition"))}}).unless("event", {1, 3, 5}),
		choice("show", 1, {}, transitions(true) + Items{
			{20, in("ScreenTransitionWidget", QT_TRANSLATE_NOOP("ScreenTransitionWidget", "No Transition"))}}).when("event", {1, 3, 5})
	));

	// Start Combat: the victory, escape and defeat branches follow it when
	// a handler is custom
	table.custom(Code::EnemyEncounter, "EnemyEncounterWidget", QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Enemy Encounter"), fields(
		section(QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Monster Group")),
		choice("troopKind", 0, {}, {
			{0, QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Specific Monster Group")},
			{1, QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Monster Group with ID Stored in")},
			pointerItem()}).radio(),
		ref(Kind::Troop, "troop", 1).when("troopKind", {0}).inlined(),
		variable("troopVariable", 1).when("troopKind", {1}).inlined(),
		variable("troopPointer", 1).when("troopKind", {2}).inlined().maniac(),
		section(QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Battle Background")),
		choice("background", 2, {}, {
			{0, QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Use Background Defined in Map or Terrain Settings")},
			{1, QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Specific Background")},
			{2, QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Use Background Associated with"), Flag::Rpg2003}}).radio(),
		file("backgroundFile", {}, BACKDROP).enabledWhen("background", {1}).inlined(),
		ref(Kind::Terrain, "terrain", 8).enabledWhen("background", {2}).inlined().rpg2003(),
		// 0 (the terrain's formation) is not offered by RPG Maker
		choice("formation", 7, QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Formation"), {
			{1, QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Loose Formation")},
			{2, QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Tight Formation")}}).withDefault(1).enabledWhen("background", {1}).engine2003(),
		section(QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Option")),
		check("firstStrike", 5, QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Begin Battle with First Strike without Affecting Enemy Disposition")),
		// Maniac Patch: bit 0 of p9
		check("noFlash", 9, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "No Flash Before the Battle"))).bit(0).maniacOnly().extension(),
		section(QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Escape Handler")),
		choice("escape", 3, {}, {
			{0, QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Disallow Escape")},
			{1, QT_TRANSLATE_NOOP("EnemyEncounterWidget", "End Event Processing")},
			{2, QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Execute Custom Handler")}}).radio(),
		section(QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Defeat Handler")),
		choice("defeat", 4, {}, {
			{0, QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Game Over")},
			{1, QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Execute Custom Handler")}}).radio(),
		section(QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Special Battle Conditions")),
		choice("condition", 6, {}, {
			{0, QT_TRANSLATE_NOOP("EnemyEncounterWidget", "No Special Conditions")},
			{1, QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Initiative")},
			{2, QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Back Attack")},
			{3, QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Surround Attack")},
			{4, QT_TRANSLATE_NOOP("EnemyEncounterWidget", "Pincers Attack")}}).radio().engine2003()
	));

	// Call Shop: the goods are the parameters after the fourth; the
	// transaction branches follow it when its handlers are custom
	table.custom(Code::OpenShop, "OpenShopWidget", QT_TRANSLATE_NOOP("OpenShopWidget", "Open Shop Window"), fields(
		section(QT_TRANSLATE_NOOP("OpenShopWidget", "Transactions Available")),
		choice("transactions", 0, {}, {
			{0, QT_TRANSLATE_NOOP("OpenShopWidget", "Buy and Sell")},
			{1, QT_TRANSLATE_NOOP("OpenShopWidget", "Buy Only")},
			{2, QT_TRANSLATE_NOOP("OpenShopWidget", "Sell Only")}}).radio(),
		section(QT_TRANSLATE_NOOP("OpenShopWidget", "Shop Message Set")),
		choice("messages", 1, {}, {
			{0, QT_TRANSLATE_NOOP("OpenShopWidget", "A")},
			{1, QT_TRANSLATE_NOOP("OpenShopWidget", "B")},
			{2, QT_TRANSLATE_NOOP("OpenShopWidget", "C")}}).bitsAt(0, 8),
		section(QT_TRANSLATE_NOOP("OpenShopWidget", "Option")),
		check("handlers", 2, QT_TRANSLATE_NOOP("OpenShopWidget", "Define Custom Handlers for \"Transaction Made\" and \"Transaction not Made\"")),
		// a shop that only buys sells nothing
		section(QT_TRANSLATE_NOOP("OpenShopWidget", "Goods for Sale")).enabledUnless("transactions", {2}),
		// Maniac Patch: the item IDs in variables from p3 (or from the one in
		// p3: a pointer), as many as p4 (its mode in nibble 3 of p1)
		choice("goodsMode", 1, {}, {
			{0, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Item list"))},
			{1, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Item IDs in variables")), Flag::Maniac},
			{2, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Item IDs in variables from a variable pointer")), Flag::Maniac}})
			.bitsAt(8, 4).maniacOnly().enabledUnless("transactions", {2}),
		field(Kind::ItemList, "goods", 4, {}).when("goodsMode", {0}).enabledUnless("transactions", {2}),
		variable("goodsVariable", 3, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "From"))).when("goodsMode", {1, 2}).maniac()
			.enabledUnless("transactions", {2}),
		modalNumber(number("goodsCount", 4, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Count")), 0, 9999999).withDefault(1)
			.when("goodsMode", {1, 2}).maniac().enabledUnless("transactions", {2}), 1, 3)
	));

	// Call Inn: the stay branches follow it when its handler is custom
	table.add(Code::ShowInn, "ShowInnWidget", QT_TRANSLATE_NOOP("ShowInnWidget", "Show Inn Message"), fields(
		section(QT_TRANSLATE_NOOP("ShowInnWidget", "Inn Message Set")),
		choice("messages", 0, {}, {
			{0, QT_TRANSLATE_NOOP("ShowInnWidget", "A")},
			{1, QT_TRANSLATE_NOOP("ShowInnWidget", "B")}}),
		section(QT_TRANSLATE_NOOP("ShowInnWidget", "Price")),
		number("price", 1, {}, 0, 999999),
		section(QT_TRANSLATE_NOOP("ShowInnWidget", "Option")),
		check("handlers", 2, QT_TRANSLATE_NOOP("ShowInnWidget", "Use Custom Inn Handler"))
	));

	// Enter Hero Name: the first page of the keyboard depends on the encoding.
	// Maniac Patch: the modes of the hero and of the character limit in p3
	table.add(Code::EnterHeroName, "EnterHeroNameWidget", QT_TRANSLATE_NOOP("EnterHeroNameWidget", "Enter Hero Name"), fields(
		section(QT_TRANSLATE_NOOP("EnterHeroNameWidget", "Hero")),
		modalNumber(ref(Kind::Actor, "hero", 0), 3, 0),
		// 1 to 30 characters, 0: RPG Maker's limit
		modalNumber(number("limit", 4, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Character limit (0: default)")), 0, 30)
			.maniacOnly().extension(), 3, 4),
		section(QT_TRANSLATE_NOOP("EnterHeroNameWidget", "Initial Character Set")),
		// the pages of the other encodings: Hiragana, Katakana, Hangul 1...
		field(Kind::CharacterSet, "characterSet", 1, {}).withItems({
			{0, QT_TRANSLATE_NOOP("EnterHeroNameWidget", "Letters")},
			{1, QT_TRANSLATE_NOOP("EnterHeroNameWidget", "Symbols")}}).radio(),
		section(QT_TRANSLATE_NOOP("EnterHeroNameWidget", "Option")),
		check("showDefault", 2, QT_TRANSLATE_NOOP("EnterHeroNameWidget", "Show Default Name in Entry Area"))
	));
}

namespace {
// The conditions of Conditional Branch, map and battle:
// the parameters 1 to 4 of each type, as EasyRPG Player reads them
Fields conditionFields(bool battle) {
	Items types = {
		{0, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Switch")},
		{1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Variable")}};
	if (battle) {
		types = types + Items{
			{2, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Hero is able to act")},
			{3, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Monster is able to act")},
			{4, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Monster is the current target"), Flag::Rpg2003},
			{5, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Hero uses the battle command"), Flag::Rpg2003}};
	} else {
		types = types + Items{
			{2, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Timer 1")},
			{3, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Money")},
			{4, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Item")},
			{5, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Hero")},
			{6, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Sprite direction")},
			{7, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Party is Riding")},
			{8, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Event was Started Using Action Key")},
			{9, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "BGM has Played Through Once")},
			{10, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Timer 2"), Flag::Rpg2003},
			{11, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Other (RPG Maker 2003)"), Flag::Rpg2003E},
			{12, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Other (Maniac Patch)"), Flag::Maniac},
			{13, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Switch of Variable"), Flag::Maniac},
			{14, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Variable of Variable"), Flag::Maniac},
			{15, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "String"), Flag::Maniac},
			{16, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Expression"), Flag::Maniac}};
	}
	const Items onOff = {{0, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "ON")}, {1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "OFF")}};
	const Items comparisons = {
		{0, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Equal to")},
		{1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Greater than or Equal to")},
		{2, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Less than or Equal to")},
		{3, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Greater than")},
		{4, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Less than")},
		{5, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Not Equal to")}};

	Fields list = fields(
		section(QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Condition")),
		choice("type", 0, {}, types),
		// Switch
		ref(Kind::Switch, "switch", 1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Switch")).when("type", {0}),
		choice("switchState", 2, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "is"), onOff).when("type", {0}),
		// Variable: with Maniac Patch, a variable pointer too
		variable("variable", 1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Variable")).when("type", {1}),
		choice("comparison", 4, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Comparison"), comparisons).when("type", {1}),
		choice("operandType", 2, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Compare with"), {
			{0, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Number")},
			{1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Variable Reference")},
			{2, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Variable Pointer"), Flag::Maniac}}).when("type", {1}),
		number("operandNumber", 3, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Number"), -9999999, 9999999)
			.when("type", {1}).when("operandType", {0}),
		variable("operandVariable", 3, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Variable Reference"))
			.when("type", {1}).unless("operandType", {0}));
	if (battle) {
		append(list, fields(
			ref(Kind::Actor, "hero", 1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Hero is able to act")).when("type", {2}),
			// the monsters of the troop, from 0
			choice("monster", 1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Monster"),
				numbered(QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Monster %1"), 8, 0)).when("type", {3}),
			choice("target", 1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Monster is the current target"),
				numbered(QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Monster %1"), 8, 0)).when("type", {4}).rpg2003(),
			ref(Kind::Actor, "commandHero", 1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Hero")).when("type", {5}).rpg2003(),
			ref(Kind::BattleCommand, "battleCommand", 2, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Battle command"))
				.when("type", {5}).rpg2003()));
	} else {
		append(list, fields(
			// Timer 1 and 2: seconds, at least or at most
			time("timer", 1).when("type", {2, 10}),
			choice("timerComparison", 2, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Comparison"), {
				{0, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "or more")},
				{1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "or less")}}).when("type", {2, 10}),
			number("money", 1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Money"), 0, 9999999).when("type", {3}),
			choice("moneyComparison", 2, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Comparison"), {
				{0, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "at least")},
				{1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "at most")}}).when("type", {3}),
			// Item, Hero, Sprite: with Maniac Patch, the ID can be in a variable
			// (its mode in parameter 3 for an item or a sprite, 4 for a hero)
			mode("itemMode", QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Given as"), 3, -1, numberModes()).when("type", {4}).maniac(),
			ref(Kind::Item, "item", 1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Item")).when("type", {4}).when("itemMode", {0}),
			variable("itemVariable", 1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Variable")).when("type", {4})
				.unless("itemMode", {0}).maniac(),
			choice("possession", 2, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Condition"), {
				{0, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Party Possesses")},
				{1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Party Does Not Possess")}}).when("type", {4}),
			mode("heroMode", QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Given as"), 4, -1, numberModes()).when("type", {5}).maniac(),
			ref(Kind::Actor, "hero", 1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Hero")).when("type", {5}).when("heroMode", {0}),
			variable("heroVariable", 1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Variable")).when("type", {5})
				.unless("heroMode", {0}).maniac(),
			choice("heroTest", 2, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Condition"), {
				{0, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "In the Party")},
				{1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Name")},
				{2, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Level at least")},
				{3, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "HP at least")},
				{4, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Skill learned")},
				{5, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Item equipped")},
				{6, in("HeroCommandWidget", QT_TRANSLATE_NOOP("HeroCommandWidget", "Condition"))}}).when("type", {5}),
			string("heroName", QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Name")).when("type", {5}).when("heroTest", {1}),
			number("heroLevel", 3, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Level at least"), 1, 99).withDefault(1)
				.when("type", {5}).when("heroTest", {2}),
			number("heroHp", 3, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "HP at least"), 0, 9999999).when("type", {5}).when("heroTest", {3}),
			ref(Kind::Skill, "heroSkill", 3, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Skill learned")).when("type", {5}).when("heroTest", {4}),
			ref(Kind::Item, "heroItem", 3, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Item equipped")).when("type", {5}).when("heroTest", {5}),
			ref(Kind::State, "heroCondition", 3, in("HeroCommandWidget", QT_TRANSLATE_NOOP("HeroCommandWidget", "Condition"))).when("type", {5}).when("heroTest", {6}),
			mode("characterMode", QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Given as"), 3, -1, numberModes()).when("type", {6}).maniac(),
			character("character", 1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Sprite"), {
				{10001, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Hero")},
				{10002, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Boat")},
				{10003, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Ship")},
				{10004, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Airship")},
				{10005, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "This Event")}}).when("type", {6}).when("characterMode", {0}),
			variable("characterVariable", 1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Variable")).when("type", {6})
				.unless("characterMode", {0}).maniac(),
			choice("direction", 2, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "is Facing"), {
				{0, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Up")},
				{1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Right")},
				{2, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Down")},
				{3, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Left")}}).when("type", {6}).enabledUnless("characterExists", {1}),
			// p4 = 1: only whether the event exists
			check("characterExists", 4, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Only check that the event exists"))
				.when("type", {6}).maniac(),
			choice("vehicle", 1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Party is Riding"), {
				{0, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Boat")},
				{1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Ship")},
				{2, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Airship")}}).when("type", {7}),
			choice("other", 1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Condition"), {
				{0, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "A save file exists")},
				{1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Test Play mode is active")},
				{2, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "ATB Wait mode is active")},
				{3, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Fullscreen is active")}}).when("type", {11}).rpg2003e(),
			// Maniac Patch
			choice("maniacOther", 1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Condition"), {
				{0, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "A save was loaded this frame")},
				{1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "A joypad is used")},
				{2, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "The window has the focus")},
				{3, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Files can be written")}}).when("type", {12}).maniac(),
			variable("switchPointer", 1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Switch of variable")).when("type", {13}).maniac(),
			choice("switchPointerState", 2, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "is"), onOff).when("type", {13}).maniac(),
			variable("variablePointer", 1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Variable of variable")).when("type", {14}).maniac(),
			choice("pointerComparison", 4, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Comparison"), comparisons).when("type", {14}).maniac(),
			only(onlyWhen(fields(
				mode("pointerOperandMode", QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Compare with"), 2, -1, numberModes()),
				modeValue("pointerOperand", "pointerOperandMode", 3, -99999999, 99999999, numberModes())), "type", {14}), Flag::Maniac),
			// strings: the left one T[x] or T[V[x]], the right one also a text
			only(onlyWhen(fields(
				mode("leftMode", QT_TRANSLATE_NOOP("ConditionalBranchWidget", "String"), 1, 0, {
					{0, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "String"), Kind::StringId},
					{1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "String pointer"), Kind::Variable}}),
				modeValue("left", "leftMode", 2, 0, 99999, {{0, {}, Kind::StringId}, {1, {}, Kind::Variable}}),
				choice("stringComparison", 4, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Comparison"), {
					{0, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Equal to")},
					{1, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Not Equal to")},
					{2, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Contains")},
					{3, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Does not contain")}}).bitsAt(0, 2),
				mode("rightMode", QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Compare with"), 1, 1, stringModes()),
				modeValue("right", "rightMode", 3, 0, 99999, stringModes()),
				check("ignoreCase", 4, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Ignore case")).bit(8)), "type", {15}), Flag::Maniac),
			// the words of the expression: all the parameters after the "else" flag
			field(Kind::Expression, "expression", 6, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Expression"))
				.when("type", {16}).maniac().extension()));
	}
	append(list, fields(
		section(QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Option")),
		// the else branch is added or removed on OK
		check("else", 5, QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Execute Custom Handler if Condition Not Met"))));
	return list;
}
}

// Flow: branches, labels, calls and comments
void addFlow(Table& table) {
	// Conditional Branch: a block with its Else and End lines
	table.custom(Code::ConditionalBranch, "ConditionalBranchWidget", QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Conditional Branch"),
		conditionFields(false));

	// Label
	table.add(Code::Label, "LabelWidget", QT_TRANSLATE_NOOP("LabelWidget", "Label"), fields(
		number("label", 0, QT_TRANSLATE_NOOP("LabelWidget", "Label"), 1, 9999).withDefault(1)
	));

	// Go to Label
	table.add(Code::JumpToLabel, "LabelWidget", QT_TRANSLATE_NOOP("LabelWidget", "Jump to Label"), fields(
		number("label", 0, QT_TRANSLATE_NOOP("LabelWidget", "Label"), 1, 9999).withDefault(1)
	));

	// Call Event: a common event, an event of the map and its page, or both
	// from variables; Maniac Patch: a common event from a variable or a
	// pointer, or by its name (the string of the command, a string variable
	// or one from a variable), and an offset added to the ID (its mode in
	// p3, the value in p4)
	table.add(Code::CallEvent, "CallEventWidget", QT_TRANSLATE_NOOP("CallEventWidget", "Call Event"), fields(
		choice("kind", 0, {}, {
			{0, QT_TRANSLATE_NOOP("CallEventWidget", "Common Event")},
			{3, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Common Event in a Variable")), Flag::Maniac},
			{4, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Common Event in a Variable Pointer")), Flag::Maniac},
			{5, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Common Event by Name")), Flag::Maniac},
			{6, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Common Event Named in a String")), Flag::Maniac},
			{7, in("ManiacCommandWidget", QT_TRANSLATE_NOOP("ManiacCommandWidget", "Common Event Named in a String Pointer")), Flag::Maniac},
			{1, QT_TRANSLATE_NOOP("CallEventWidget", "Map Event")},
			{2, QT_TRANSLATE_NOOP("CallEventWidget", "Map Event chosen by variables")}}).radio().maniacColumns(2),
		ref(Kind::CommonEvent, "commonEvent", 1, QT_TRANSLATE_NOOP("CallEventWidget", "Common Event")).when("kind", {0}),
		variable("commonEventVariable", 1, QT_TRANSLATE_NOOP("CallEventWidget", "Common Event")).when("kind", {3, 4}).maniacOnly(),
		string("commonEventName", maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Name"))).when("kind", {5}).maniacOnly(),
		field(Kind::StringId, "commonEventString", 1, QT_TRANSLATE_NOOP("CallEventWidget", "Common Event"))
			.withRange(0, 99999).withDefault(1).when("kind", {6}).maniacOnly(),
		variable("commonEventStringVariable", 1, QT_TRANSLATE_NOOP("CallEventWidget", "Common Event")).when("kind", {7}).maniacOnly(),
		character("event", 1, QT_TRANSLATE_NOOP("CallEventWidget", "Event"), {
			{10005, QT_TRANSLATE_NOOP("CallEventWidget", "This Event")}}).when("kind", {1}),
		number("page", 2, QT_TRANSLATE_NOOP("CallEventWidget", "Page"), 1, 100).withDefault(1).when("kind", {1}),
		variable("eventVariable", 1, QT_TRANSLATE_NOOP("CallEventWidget", "Event ID in")).when("kind", {2}),
		variable("pageVariable", 2, QT_TRANSLATE_NOOP("CallEventWidget", "Page in")).when("kind", {2}),
		modalNumber(number("offset", 4, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Added to the ID")), int32Min, int32Max)
			.maniacOnly().extension(), 3, -1)
	));

	// Comment: its text over several lines
	table.custom(Code::Comment, "CommentWidget", QT_TRANSLATE_NOOP("CommentWidget", "Comment"), fields(
		field(Kind::Lines, "comment", StringIndex, {})
	));

	// The Maniac Patch's settings of commands without any in RPG Maker (their
	// editors only in its games)
	const char* context = "ManiacCommandWidget";
	const Items comparisons = {
		{0, in("ConditionalBranchWidget", QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Equal to"))},
		{1, in("ConditionalBranchWidget", QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Greater than or Equal to"))},
		{2, in("ConditionalBranchWidget", QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Less than or Equal to"))},
		{3, in("ConditionalBranchWidget", QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Greater than"))},
		{4, in("ConditionalBranchWidget", QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Less than"))},
		{5, in("ConditionalBranchWidget", QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Not Equal to"))}};
	// a switch reads 1 when on
	const Modes values = numberModes() + Modes{
		{3, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Switch")), Kind::Switch},
		{4, maniac(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Switch pointer")), Kind::Variable}};

	// Loop: forever (RPG Maker), a number of times, counting up or down, while
	// a comparison holds (checked before or after each loop), for each value
	// of a list, of an array of variables or for each event of the map in p0;
	// the modes of the two values (p2, p3) in nibbles 0 and 1 of p1, the
	// comparison in nibble 2; the variable of the index (or of the value) in
	// p4 (0: none). A list (6) has its values from p5, their modes in words
	// from p2: kept as they are. Its End Loop has the same parameters
	// (EasyRPG Player reads them there)
	table.add(Code::Loop, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Loop")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Repeat")),
		choice("type", 0, {}, {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Forever")},
			{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "A number of times")},
			{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Counting up")},
			{3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Counting down")},
			{4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "While (checked before each loop)")},
			{5, QT_TRANSLATE_NOOP("ManiacCommandWidget", "While (checked after each loop)")},
			{6, QT_TRANSLATE_NOOP("ManiacCommandWidget", "For each value of a list"), Flag::Kept},
			{7, QT_TRANSLATE_NOOP("ManiacCommandWidget", "For each variable of an array")},
			{8, QT_TRANSLATE_NOOP("ManiacCommandWidget", "For each event of the map")}}).inColumns(2),
		modal(number("times", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Times"), 0, 9999999).withDefault(1).when("type", {1}), 1, 0, values),
		modal(number("from", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "From"), -9999999, 9999999).when("type", {2, 3}), 1, 0, values),
		modal(number("to", 3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "To"), -9999999, 9999999).when("type", {2, 3}), 1, 1, values),
		modal(number("left", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Value"), -9999999, 9999999).when("type", {4, 5}), 1, 0, values),
		choice("comparison", 1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Comparison"), comparisons).bitsAt(8, 4).when("type", {4, 5}),
		modal(number("right", 3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Compared with"), -9999999, 9999999).when("type", {4, 5}), 1, 1, values),
		ref(Kind::Variable, "array", 2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "From")).when("type", {7}),
		modal(number("count", 3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Count"), 0, 9999999).withDefault(1).when("type", {7}), 1, 1, values),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Index")),
		// from 0, or the value counted
		ref(Kind::Variable, "index", 4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Stored in"))
			.withItems({{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "(None)")}}).withDefault(0).unless("type", {0})
	), Flag::Maniac);

	// Erase Event: another event (p2: 0 or 10005 this one; its mode in
	// nibble 1 of p0), erased or brought back (p1)
	table.add(Code::EraseEvent, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Erase Event")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Event")),
		modalNumber(character("event", 2, {}, {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "This Event")},
			{10005, QT_TRANSLATE_NOOP("ManiacCommandWidget", "This Event"), Flag::Kept}}), 0, 1),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Operation")),
		choice("operation", 1, {}, {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Erase")},
			{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Bring back")}}).radio()
	), Flag::Maniac);

	// Call System Functions (Open Save Menu): the function (p0) and its option (p1)
	table.add(Code::OpenSaveMenu, context, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Call System Functions"), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Function")),
		choice("function", 0, {}, {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Save menu")},
			{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Load menu")},
			{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Party menu")},
			{3, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Window or full screen")},
			{4, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Media options")},
			{5, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Debug menu")},
			{6, QT_TRANSLATE_NOOP("ManiacCommandWidget", "License")},
			{7, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Reset (F12)")}}).inColumns(2),
		choice("screenMode", 1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Screen"), {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Toggle")},
			{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Window")},
			{2, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Full screen")}}).radio().when("function", {3}),
		check("pause", 1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Pause the game")).when("function", {5})
	), Flag::Maniac);

	// Break Loop: out of the loop or to its next turn (p0), of the loop it is
	// in or of one around it (p1: the loops left before it)
	table.add(Code::BreakLoop, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "Break Loop")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Operation")),
		choice("operation", 0, {}, {
			{0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Break")},
			{1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Continue")}}).radio(),
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Level")),
		number("outer", 1, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Outer loops"), 0, 9999999),
		note(QT_TRANSLATE_NOOP("ManiacCommandWidget", "0: the loop it is in; 1: the loop around it..."))
	), Flag::Maniac);

	// End Event Processing: the self values of the event reset with it (p0)
	table.add(Code::EndEventProcessing, context, palette(QT_TRANSLATE_NOOP("EventCommandPalette", "End Event Processing")), fields(
		section(QT_TRANSLATE_NOOP("ManiacCommandWidget", "Reset")),
		check("selfVariables", 0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Self variables")).bit(0),
		check("selfStrings", 0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Self string variables")).bit(1),
		check("selfSwitches", 0, QT_TRANSLATE_NOOP("ManiacCommandWidget", "Self switches")).bit(2)
	), Flag::Maniac);
}

// Battle event commands
void addBattle(Table& table) {
	// Change Enemy HP: the monster of the troop, from 0 (Maniac Patch: its
	// mode in p5)
	table.add(Code::ChangeMonsterHP, "SceneCommandWidget", in("ChangeMonsterHPWidget", QT_TRANSLATE_NOOP("ChangeMonsterHPWidget", "Change Monster HP")), fields(
		section(QT_TRANSLATE_NOOP("SceneCommandWidget", "Monster")),
		modalNumber(monster("monster", 0), 5, -1),
		section(QT_TRANSLATE_NOOP("SceneCommandWidget", "Operation")),
		choice("operation", 1, {}, {
			{0, QT_TRANSLATE_NOOP("SceneCommandWidget", "Increase HP")},
			{1, QT_TRANSLATE_NOOP("SceneCommandWidget", "Decrease HP")}}).radio(),
		section(QT_TRANSLATE_NOOP("SceneCommandWidget", "Amount")),
		choice("amountKind", 2, {}, {
			{0, QT_TRANSLATE_NOOP("SceneCommandWidget", "Specific Amount")},
			{1, QT_TRANSLATE_NOOP("SceneCommandWidget", "Amount Stored in")},
			{2, QT_TRANSLATE_NOOP("SceneCommandWidget", "Amount Equal to")}}).radio(),
		number("amount", 3, {}, 0, 9999).when("amountKind", {0}).inlined(),
		variable("amountVariable", 3).when("amountKind", {1}).inlined(),
		number("percent", 3, {}, 0, 100).withSuffix(QT_TRANSLATE_NOOP("SceneCommandWidget", " % of Current HP"))
			.when("amountKind", {2}).inlined(),
		section(QT_TRANSLATE_NOOP("SceneCommandWidget", "Option")),
		// only a decrease can kill
		check("lethal", 4, QT_TRANSLATE_NOOP("SceneCommandWidget", "HP Reduction can Kill Target")).enabledUnless("operation", {0})
	));

	// Change Enemy MP (Maniac Patch: the monster's mode in p5)
	table.add(Code::ChangeMonsterMP, "SceneCommandWidget", in("ChangeMonsterMPWidget", QT_TRANSLATE_NOOP("ChangeMonsterMPWidget", "Change Monster MP")), fields(
		section(QT_TRANSLATE_NOOP("SceneCommandWidget", "Monster")),
		modalNumber(monster("monster", 0), 5, -1),
		section(QT_TRANSLATE_NOOP("SceneCommandWidget", "Operation")),
		choice("operation", 1, {}, {
			{0, QT_TRANSLATE_NOOP("SceneCommandWidget", "Increase MP")},
			{1, QT_TRANSLATE_NOOP("SceneCommandWidget", "Decrease MP")}}).radio(),
		section(QT_TRANSLATE_NOOP("SceneCommandWidget", "Amount")),
		choice("amountKind", 2, {}, {
			{0, QT_TRANSLATE_NOOP("SceneCommandWidget", "Specific Amount")},
			{1, QT_TRANSLATE_NOOP("SceneCommandWidget", "Amount Stored in")}}).radio(),
		number("amount", 3, {}, 0, 9999).when("amountKind", {0}).inlined(),
		variable("amountVariable", 3).when("amountKind", {1}).inlined()
	));

	// Change Enemy Condition (Maniac Patch: the modes of the monster and of
	// the condition in p3)
	table.add(Code::ChangeMonsterCondition, "ChangeMonsterConditionWidget",
		QT_TRANSLATE_NOOP("ChangeMonsterConditionWidget", "Change Monster Condition"), fields(
		section(QT_TRANSLATE_NOOP("ChangeMonsterConditionWidget", "Monster")),
		modalNumber(monster("monster", 0), 3, 0),
		section(QT_TRANSLATE_NOOP("ChangeMonsterConditionWidget", "Operation")),
		choice("operation", 1, {}, {
			{0, QT_TRANSLATE_NOOP("ChangeMonsterConditionWidget", "Add Condition")},
			{1, QT_TRANSLATE_NOOP("ChangeMonsterConditionWidget", "Remove Condition")}}).radio(),
		section(QT_TRANSLATE_NOOP("ChangeMonsterConditionWidget", "Condition")),
		modalNumber(ref(Kind::State, "condition", 2), 3, 1)
	));

	// Show Hidden Enemy (Maniac Patch: the monster's mode in p1)
	table.add(Code::ShowHiddenMonster, "ShowHiddenMonsterWidget", QT_TRANSLATE_NOOP("ShowHiddenMonsterWidget", "Show Hidden Monster"), fields(
		section(QT_TRANSLATE_NOOP("ShowHiddenMonsterWidget", "Monster to Show")),
		modalNumber(monster("monster", 0), 1, -1)
	));

	// Change Battle Background
	table.add(Code::ChangeBattleBG, "ChangeBattleBGWidget", QT_TRANSLATE_NOOP("ChangeBattleBGWidget", "Change Battle Background"), fields(
		section(QT_TRANSLATE_NOOP("ChangeBattleBGWidget", "Battle Background")),
		file("background", {}, BACKDROP)
	));

	// Show Battle Animation (battle), as RPG Maker 2003 writes it: one list
	// for the target and its side (parameter 3, the party): a monster from
	// 0, or a hero ID; -1 all of them. Parameter 4 is the line of the target
	// in RPG Maker 2003's list (All Enemies -1, the monsters of the troop,
	// Entire Party, then the heroes), which it reads back for the party;
	// RPG_RT reads the side only from 5 parameters on. Maniac Patch: the
	// modes of the animation and of the target in p5 (a target from a
	// variable: its side still in p3)
	table.custom(Code::ShowBattleAnimation_B, "ShowBattleAnimation_BWidget",
		QT_TRANSLATE_NOOP("ShowBattleAnimation_BWidget", "Show Battle Animation"), fields(
		section(QT_TRANSLATE_NOOP("ShowBattleAnimation_BWidget", "Animation")),
		modalNumber(ref(Kind::Animation, "animation", 0).preview(), 5, 0),
		section(QT_TRANSLATE_NOOP("ShowBattleAnimation_BWidget", "Target")),
		mode("targetMode", {}, 5, 1, numberModes()).hidden().maniac().extension(),
		variable("targetVariable", 1).when("targetMode", {1, 2}).hidden().maniac().extension(),
		check("party", 3, {}).hidden().extension().engine2003(),
		choice("target", 1, {}, Items{{-1, QT_TRANSLATE_NOOP("ShowBattleAnimation_BWidget", "All Enemies")}}
			+ numbered(QT_TRANSLATE_NOOP("ShowBattleAnimation_BWidget", "Monster %1"), 8, 0)).withDefault(-1).unless("party", {1}),
		ref(Kind::Actor, "hero", 1).withItems({{-1, QT_TRANSLATE_NOOP("ShowBattleAnimation_BWidget", "Entire Party")}})
			.withDefault(-1).when("party", {1}).engine2003(),
		number("line", 4, {}, -1, 9999).hidden().extension().engine2003(),
		section(QT_TRANSLATE_NOOP("ShowBattleAnimation_BWidget", "Option")),
		check("wait", 2, QT_TRANSLATE_NOOP("ShowBattleAnimation_BWidget", "Halt Processing Until Animation Ends"))
	));

	// Conditional Branch (battle)
	table.custom(Code::ConditionalBranch_B, "ConditionalBranchWidget",
		QT_TRANSLATE_NOOP("ConditionalBranchWidget", "Conditional Branch (battle)"), conditionFields(true));
}
}
