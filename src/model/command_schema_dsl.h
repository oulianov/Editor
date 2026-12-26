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

#pragma once

#include "command_schema.h"
#include <cstdint>
#include <limits>
#include <vector>

/**
 * What the tables of the command editors (command_schema_*.cpp) are written
 * with: the makers of fields, of the groups of fields the commands share, and
 * the table itself. Private to these files: the others use command_schema.h.
 */
namespace CommandSchema::Dsl {
using Fields = std::vector<Field>;
using Items = std::vector<Item>;

/** Keeps the ids made by the helpers (a prefix and a name) */
const char* name(const char* prefix, const char* suffix);

/** A text in another translation context than the schema's */
Label in(const char* context, const char* text, int number = -1);

/** The name of the command in the palette: the title of the editors without one */
Label palette(const char* text);

/** A text not translated */
Label literal(const char* text);

/** A field, with the changes of the table chained */
struct F : Field {
	F& with(Flags more) { flags |= more; return *this; }
	F& copying(int parameter) { copies = parameter; return *this; }
	F& radio() { return with(Flag::Radio); }
	F& slider() { return with(Flag::Slider); }
	F& ticks() { return with(Flag::Slider).with(Flag::Ticks); }
	F& inlined() { return with(Flag::Inline); }
	F& rpg2003() { return with(Flag::Rpg2003); }
	/** RPG Maker 2003 1.10 and later's (1.12, the Steam version) */
	F& rpg2003e() { return with(Flag::Rpg2003E); }
	F& engine2003() { return with(Flag::Engine2003); }
	F& maniac() { return with(Flag::Maniac); }
	/** An option of the Maniac Patch in a command of RPG Maker: hidden in the other games */
	F& maniacOnly() { return with(Flag::Maniac).with(Flag::ManiacOnly); }
	F& notManiac() { return with(Flag::NotManiac); }
	F& extension() { return with(Flag::Extension); }
	F& hidden() { return with(Flag::Hidden); }
	F& preview() { return with(Flag::Preview); }
	F& cross() { return with(Flag::Radio).with(Flag::Cross); }
	/** Radio buttons in columns, filled top to bottom (1: one under the other) */
	F& inColumns(int count) { columns = count; return with(Flag::Radio); }
	F& bitsAt(int first, int count) { shift = first; bits = count; return *this; }
	F& bit(int number) { return bitsAt(number, 1); }
	F& withRange(int low, int high) { minimum = low; maximum = high; return *this; }
	F& withDefault(int value) { defaultValue = value; return *this; }
	F& withStep(int value) { step = value; return *this; }
	F& withSuffix(Label text) { suffix = text; return *this; }
	F& withLink(const char* id) { link = id; return *this; }
	/** The value of the field id under another label: kept from one to the other */
	F& relabeling(const char* id) { relabels = id; return *this; }
	F& withLimit(int characters) { limit = characters; return *this; }
	F& withItems(Items more) { items.insert(items.end(), more.begin(), more.end()); return *this; }
	/** The range in the games of the Maniac Patch (by default RPG Maker's,
	 *  the range of the variables widened to int32's) */
	F& maniacRange(int low, int high) { maniacMinimum = low; maniacMaximum = high; return *this; }
	/** Radio buttons in columns in the games of the Maniac Patch (its items shown) */
	F& maniacColumns(int count) { maniacColumnCount = count; return *this; }
	F& when(const char* id, std::vector<int> values) { visible.push_back({id, std::move(values), false}); return *this; }
	F& unless(const char* id, std::vector<int> values) { visible.push_back({id, std::move(values), true}); return *this; }
	F& enabledWhen(const char* id, std::vector<int> values) { enabled.push_back({id, std::move(values), false}); return *this; }
	F& enabledUnless(const char* id, std::vector<int> values) { enabled.push_back({id, std::move(values), true}); return *this; }
};

F field(Kind kind, const char* id, int index, Label label);

F section(Label title);

F note(Label text);

/** RPG Maker's sample of the fields of the section (Kind::Sample) */
F sample(const char* style);

F number(const char* id, int index, Label label, int minimum, int maximum);

F check(const char* id, int index, Label label);

F choice(const char* id, int index, Label label, Items items);

/** An ID of the database, the first entry by default */
F ref(Kind kind, const char* id, int index, Label label = {});

F variable(const char* id, int index, Label label = {});

/** The events of the map after the special characters */
F character(const char* id, int index, Label label, Items specials);

F time(const char* id, int index, Label label = {});

F string(const char* id, Label label = {});

F file(const char* id, Label label, const char* folder);

F graphic(Kind kind, const char* id, int index, const char* folder);

void append(Fields& list, const Field& one);

void append(Fields& list, const Fields& more);

/** The fields and groups of fields of a schema, in their order */
template <typename... Parts>
Fields fields(const Parts&... parts) {
	Fields list;
	(append(list, parts), ...);
	return list;
}

/** The section of the fields at the right of the section before it */
Fields beside(Fields list);

/** The section of the fields under the section before it, in its column */
Fields below(Fields list);

/** Fields shown only when the field id has one of values */
Fields onlyWhen(Fields list, const char* id, const std::vector<int>& values);

/** Fields of one engine */
Fields only(Fields list, Flags engine);

/** Items "Monster 1".. (text with %1) for the values first.. */
Items numbered(Label text, int count, int first, int firstNumber = 1);

Items operator+(Items first, const Items& second);

/*
 * The shared parts of the command editors
 */

// The party, a hero, or the hero in a variable (mode at index, hero at
// index + 1)
Fields partyOperand(Label group, int index, bool pointer = false);

/** The Maniac Patch's mode of a value in a variable pointer: V[V[x]] */
Item pointerItem();

// A constant or a variable (mode at index, value at index + 1); with the
// Maniac Patch, a variable pointer
Fields valueOperand(const char* id, Label group, int index, int minimum = -9999999, int maximum = 9999999);

// An entry of the database or the one in a variable; with the Maniac Patch,
// a variable pointer (pointer: EasyRPG Player reads it)
Fields entryOperand(Kind kind, const char* id, Label group, int index, bool pointer = true);

// A switch, a range of them, or the one in a variable
// (mode at index, switches from index + 1)
Fields switchOperand(Label group, int index);

// A time or the seconds in a variable
Fields timerOperand(Label group, int index);

// The file, then the volume, tempo and balance from volume
F audioFile(const char* folder);

F fadeIn(int index);

Fields audio(int volume);

// A location: a map (map < 0: the map of the event) and
// a cell, given or in variables (mode < 0: given; its bits: the low ones
// of the parameter, modeBits of them). The given one is shown as RPG Maker
// 2003's location box, its map and cell hidden. pointer: with the Maniac
// Patch, the variables can be pointers (2)
Fields location(int mode, int map, int x, int y, int modeBits = 32, bool pointer = false);

// The facing after a move: RPG Maker 2003, radio buttons (its Character
// Facing); without a label in a section of its own
F facing(int index, bool labelled = true);

// The special characters a location command can name
Items locationCharacters();

// ... and those the picture commands name (texts of context PictureWidget)
Items pictureCharacters();

// The screen transitions, the erasing ones or the showing ones
Items transitions(bool show);

// The monsters of the troop, from 0
F monster(const char* id, int index);

/*
 * Maniac Patch: most values have a mode (a number, a variable, a variable
 * pointer...) packed 4 bits per value in another parameter
 */

struct Mode {
	int mode;
	Label label;
	Kind kind;
};
using Modes = std::vector<Mode>;

Label maniac(const char* text, int number = -1);

Modes numberModes();

Modes targetModes();

Modes stringModes();

Modes operator+(Modes first, const Modes& second);

/** The mode of a value: in the nibble slot of the parameter, slot < 0: the whole parameter */
F mode(const char* id, Label label, int index, int slot, const Modes& modes);

/** The value after its mode: one field per
 *  kind of value, shown for its modes. Without a label: on the row of the mode */
Fields modeValue(const char* id, const char* modeId, int index, int minimum, int maximum, const Modes& modes,
	Label label = {});

/** A mode and its value on one row */
Fields value(const char* id, Label label, int modeIndex, int slot, int index,
	int minimum = -99999999, int maximum = 99999999, const Modes& modes = numberModes());

Items battleTargets();

Items layers();

/*
 * The Maniac Patch in the commands of RPG Maker: a value can be given by a
 * variable, a variable pointer, a string variable... its mode in a nibble
 * of another parameter (0 in the other games: RPG Maker's value). The
 * editors show the mode before the value in its games, the fields of the
 * other kinds of values in its place
 */

/** value with its modes, in the nibble slot of parameter modeIndex (slot < 0:
 *  the whole parameter). The variables and strings of the other modes are in
 *  parameter index, else the value's (a text: in a parameter of its own) */
Fields modal(F value, int modeIndex, int slot, const Modes& modes, int index = -1);

/** A number or an ID of RPG Maker, or the one in a variable or a variable pointer */
Fields modalNumber(F value, int modeIndex, int slot);

/** A text or a file of RPG Maker (the string of the command), or a string
 *  variable (T[x], T[V[x]]: in parameter index) */
Fields modalText(F value, int modeIndex, int slot, int index);

/** The fields of a music or a sound with their modes, one per field in the
 *  nibbles of parameter modes from the first one (the file's: its string
 *  variable in parameter string) */
Fields withModes(const Fields& list, int modes, int string);

// The values of the Maniac Patch are int32s
constexpr int int32Min = std::numeric_limits<int32_t>::min();
constexpr int int32Max = std::numeric_limits<int32_t>::max();

F stringId(const char* id, int index, Label label = {});

/*
 * The table
 */

class Table {
public:
	/** A schema: the labels without a context get context, the one of its editor */
	void add(Code code, const char* context, Label title, Fields list, Flags flags = {}, bool custom = false);
	void custom(Code code, const char* context, Label title, Fields list, Flags flags = {});
	std::vector<Schema> take();

private:
	std::vector<Schema> m_schemas;
};

/*
 * The commands, by the file that describes them
 */

// command_schema_rpgmaker.cpp
void addBattle2003(Table& table);
void addMessagesAndParty(Table& table);
void addSystemAndScenes(Table& table);
void addFlow(Table& table);
void addBattle(Table& table);

// command_schema_rpgmaker_map.cpp
void addMapAndScreen(Table& table);
void addMediaAndMap(Table& table);

// command_schema_maniac.cpp
void addManiac(Table& table);

// command_schema_easyrpg.cpp
void addEasyRpg(Table& table);
}
