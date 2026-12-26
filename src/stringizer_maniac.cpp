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

#include "stringizer_p.h"
#include "common/dbstring.h"
#include "model/call_command.h"
#include "model/maniac_expression_list.h"
#include <algorithm>
#include <span>
#include <string>
#include <vector>

// The lines of the commands of the Maniac Patch, read as EasyRPG Player reads them
namespace StringizerParts
{
	namespace
	{
		/** A variable id given by a mode: 0 V[x], 1 V[V[x]] */
		QString maniacVariable(int mode, int value)
		{
			return mode == 0 ? variable(value) : mode == 1 ? QString("V[%1]").arg(variable(value)) : "?";
		}

		/** A string variable given by a mode: 0 T[x], 1 T[V[x]] */
		QString maniacStringVariable(int mode, int value)
		{
			return mode == 0 ? stringVariable(value) : mode == 1 ? QString("T[%1]").arg(variable(value)) : "?";
		}

		QString battleTarget(int target, int mode, int id)
		{
			switch (target)
			{
			case 0: return Stringizer::tr("Hero") + " " + modeValue(mode, id);
			case 1: return Stringizer::tr("Party member") + " " + modeValue(mode, id);
			case 2: return Stringizer::tr("Entire party");
			case 3: return Stringizer::tr("Enemy") + " " + modeValue(mode, id);
			case 4: return Stringizer::tr("All enemies");
			default: return Stringizer::tr("Unknown");
			}
		}

		QString area(int modes, int first, const lcf::rpg::EventCommand& com, int index)
		{
			const Parameters p{com};
			return "(" + modeValue(nibble(modes, first), p(index)) + "," + modeValue(nibble(modes, first + 1), p(index + 1))
				+ ") " + modeValue(nibble(modes, first + 2), p(index + 2)) + "x" + modeValue(nibble(modes, first + 3), p(index + 3));
		}

		/** Script: the targets of the values returned (parameter 4: their count, then a kind and a number each) */
		QString scriptTargets(const lcf::rpg::EventCommand& com)
		{
			const int size = static_cast<int>(com.parameters.size());
			const int count = param(com, 4);
			QStringList targets;
			for (int i = 0; i < count && 6 + 2 * i < size; ++i) {
				const int id = com.parameters[6 + 2 * i];
				switch (com.parameters[5 + 2 * i]) {
				case 0: targets << QString("S[%1]").arg(Stringizer::idNumber(id)); break;
				case 1: targets << QString("S[%1]").arg(variable(id)); break;
				case 2: targets << variable(id); break;
				case 3: targets << QString("V[%1]").arg(variable(id)); break;
				case 4: targets << stringVariable(id); break;
				case 5: targets << QString("T[%1]").arg(variable(id)); break;
				default: targets << "?"; break;
				}
			}
			return targets.join(", ");
		}
	}

	QString stringizeManiac(const lcf::rpg::EventCommand& com)
	{
		using C = lcf::rpg::EventCommand::Code;
		const Parameters p{com};
		const QString text = ToQString(com.string);
		switch (static_cast<C>(com.code))
		{
		case C::Maniac_GetSaveInfo: {
			QString result = Stringizer::tr("Get Save Info") + ": " + Stringizer::tr("Slot") + " " + modeValue(nibble(p(0), 0), p(1)) + ", "
				+ Stringizer::tr("Date") + " " + variable(p(2)) + ", " + Stringizer::tr("Time") + " " + variable(p(3)) + ", "
				+ Stringizer::tr("Level") + " " + variable(p(4)) + ", " + Stringizer::tr("HP") + " " + variable(p(5));
			if (p(0) & 16) {
				result += ", " + Stringizer::tr("Name") + " " + stringVariable(p(6));
			}
			QStringList faces;
			for (int i = 8; i < 12; ++i) {
				if (p(i) != 0 || p(7) != 0) {
					faces << modeValue(p(7), p(i));
				}
			}
			if (!faces.isEmpty()) {
				result += ", " + Stringizer::tr("Face Pictures") + " " + faces.join(",");
			}
			return result;
		}
		case C::Maniac_Save:
			return Stringizer::tr("Save Game") + ": " + Stringizer::tr("Slot") + " " + modeValue(p(0), p(1))
				+ (p(2) ? ", " + Stringizer::tr("Result") + " " + variable(p(3)) : QString());
		case C::Maniac_Load:
			return Stringizer::tr("Load Game") + ": " + Stringizer::tr("Slot") + " " + modeValue(p(0), p(1))
				+ (p(2) ? ", " + Stringizer::tr("No check") : QString()) + (p(3) ? ", " + Stringizer::tr("No blackout") : QString());
		case C::Maniac_EndLoadProcess:
			return Stringizer::tr("End Load Process");
		case C::Maniac_GetMousePosition:
			return Stringizer::tr("Get Mouse Position") + ": " + variable(p(0)) + ", " + variable(p(1))
				+ (p(3) ? ", " + Stringizer::tr("Ignoring the window ratio") : QString());
		case C::Maniac_SetMousePosition:
			return Stringizer::tr("Set Mouse Position") + ": (" + modeValue(nibble(p(0), 0), p(1)) + ","
				+ modeValue(nibble(p(0), 0), p(2)) + ")" + (p(3) ? ", " + Stringizer::tr("Ignoring the window ratio") : QString());
		case C::Maniac_ShowStringPicture: {
			// "\x01text\x01system\x01font": the separators are the modes of the parts plus one
			const int mode = text.isEmpty() ? 0 : text[0].unicode() - 1;
			const QString shown = mode == 0 ? text.mid(1).section(QChar(1), 0, 0).section(QChar(2), 0, 0).section(QChar(3), 0, 0) : QString();
			return Stringizer::tr("Show String Picture") + ": " + modeValue(nibble(p(0), 0), p(1)) + ", "
				+ maniacString(mode, p(22), shown) + ", (" + modeValue(nibble(p(0), 1), p(2)) + ","
				+ modeValue(nibble(p(0), 1), p(3)) + ")";
		}
		case C::Maniac_GetPictureInfo: {
			const QStringList infos = {Stringizer::tr("Position and original size"), Stringizer::tr("Current position and size"),
				Stringizer::tr("Target position and size"), Stringizer::tr("Pixels")};
			QString result = Stringizer::tr("Get Picture Info") + ": " + modeValue(nibble(p(0), 0), p(3)) + ", " + choiceName(infos, p(1));
			if (p(1) == 3) {
				return result + ", " + area(p(0), 1, com, 4) + ", " + maniacVariable(nibble(p(0), 5), p(8));
			}
			return result + ", " + variable(p(4)) + ", " + variable(p(5)) + ", " + variable(p(6)) + ", " + variable(p(7));
		}
		case C::Maniac_ControlBattle: {
			const QStringList hooks = {Stringizer::tr("ATB gauge increases"), Stringizer::tr("Damage pops up"), Stringizer::tr("Targets are chosen"),
				Stringizer::tr("A condition changes"), Stringizer::tr("A parameter changes")};
			return Stringizer::tr("Control Battle") + ": " + choiceName(hooks, p(0)) + ", " + Stringizer::tr("Common Event") + " "
				+ modeValue(p(1), p(2)) + ", " + variable(p(3));
		}
		case C::Maniac_ControlAtbGauge: {
			const QStringList operations = {"=", "+", "-"};
			return Stringizer::tr("Control ATB Gauge") + ": " + battleTarget(p(0), p(1), p(2)) + " "
				+ choiceName(operations, p(3)) + " " + modeValue(p(5), p(6)) + (p(4) == 1 ? "%" : QString());
		}
		case C::Maniac_ChangeBattleCommandEx: {
			QStringList changes;
			if (p(0)) changes << Stringizer::tr("No Row");
			if (p(1) & 1) changes << Stringizer::tr("No Fight");
			if (p(1) & 2) changes << Stringizer::tr("No Auto Battle");
			if (p(1) & 4) changes << Stringizer::tr("No Escape");
			if (p(1) & 8) changes << Stringizer::tr("Win");
			if (p(1) & 16) changes << Stringizer::tr("Lose");
			return Stringizer::tr("Change Battle Commands Ex") + ": " + (changes.isEmpty() ? Stringizer::tr("Default") : changes.join(", "));
		}
		case C::Maniac_GetBattleInfo: {
			const bool group = p(0) == 2 || p(0) == 4;
			const QStringList infos = group
				? QStringList{Stringizer::tr("Number of members"), Stringizer::tr("Number of members alive"), Stringizer::tr("Number of members able to act")}
				: QStringList{Stringizer::tr("Parameter changes"), Stringizer::tr("Conditions"), Stringizer::tr("Attribute resistances"), Stringizer::tr("Position and state")};
			return Stringizer::tr("Get Battle Info") + ": " + battleTarget(p(0), p(2), p(3)) + ", " + choiceName(infos, p(1))
				+ ", " + variable(p(4));
		}
		case C::Maniac_ControlVarArray: {
			const QStringList operations = {Stringizer::tr("Copy"), Stringizer::tr("Swap"), Stringizer::tr("Sort ascending"), Stringizer::tr("Sort descending"),
				Stringizer::tr("Shuffle"), Stringizer::tr("Enumerate"), "+", "-", "*", "/", "%", "|", "&", "^", "<<", ">>",
				Stringizer::tr("Dereference"), Stringizer::tr("Sort ascending"), Stringizer::tr("Sort descending"), Stringizer::tr("Shuffle"),
				Stringizer::tr("Fill"), Stringizer::tr("Reverse"), Stringizer::tr("Copy from")};
			QString result = Stringizer::tr("Control Variable Array") + ": " + choiceName(operations, p(0)) + ", "
				+ maniacVariable(nibble(p(1), 0), p(2)) + " x" + modeValue(nibble(p(1), 1), p(3));
			if (p(0) == 5) {
				result += ", " + Stringizer::tr("from") + " " + modeValue(nibble(p(1), 2), p(4));
			} else if (p(0) == 20) {
				result += ", " + modeValue(nibble(p(1), 2), p(4));
			} else if (p(0) >= 17 && p(0) <= 19) {
				// B in step with A
				result += ", " + Stringizer::tr("with") + " " + maniacVariable(nibble(p(1), 2), p(4));
			} else if (p(0) < 2 || (p(0) > 5 && p(0) != 21)) {
				result += ", " + maniacVariable(nibble(p(1), 2), p(4));
			}
			return result;
		}
		case C::Maniac_KeyInputProcEx: {
			const QStringList operations = {Stringizer::tr("Keyboard keys"), Stringizer::tr("Keyboard keys (without the joypad assignment)"),
				Stringizer::tr("Key"), Stringizer::tr("Joypad buttons"), Stringizer::tr("Get the joypad assignment"),
				Stringizer::tr("Set the joypad assignment")};
			QString result = Stringizer::tr("Key Input Processing Ex") + ": " + choiceName(operations, p(0));
			if (p(0) == 2) {
				result += " " + modeValue(p(2), p(3));
			}
			return result + ", " + variable(p(1));
		}
		case C::Maniac_RewriteMap:
			return Stringizer::tr("Rewrite Map") + ": " + (p(2) ? Stringizer::tr("Upper layer") : Stringizer::tr("Lower layer")) + ", "
				+ (p(1) ? Stringizer::tr("Tiles from") + " " + maniacVariable(nibble(p(0), 0), p(3))
					: Stringizer::tr("Tile") + " " + modeValue(nibble(p(0), 0), p(3)))
				+ ", " + area(p(0), 1, com, 4) + (p(8) ? ", " + Stringizer::tr("No autotile update") : QString());
		case C::Maniac_ControlGlobalSave: {
			const QStringList operations = {Stringizer::tr("Open"), Stringizer::tr("Close"), Stringizer::tr("Save"), Stringizer::tr("Save and close"),
				Stringizer::tr("Copy to the game"), Stringizer::tr("Copy from the game")};
			const QStringList types = {Stringizer::tr("Switches"), Stringizer::tr("Variables"), Stringizer::tr("Strings")};
			QString result = Stringizer::tr("Control Global Save") + ": " + choiceName(operations, p(0));
			if (p(0) == 4 || p(0) == 5) {
				result += ", " + choiceName(types, p(2)) + " " + modeValue(nibble(p(1), 0), p(3))
					+ ", " + Stringizer::tr("Global") + " " + modeValue(nibble(p(1), 1), p(4)) + ", x" + modeValue(nibble(p(1), 2), p(5));
			}
			return result;
		}
		case C::Maniac_ChangePictureId: {
			const QString pictures = modeValue(nibble(p(1), 0), p(2)) + " x" + modeValue(nibble(p(1), 1), p(3));
			const QString target = modeValue(nibble(p(1), 2), p(4));
			QString result = Stringizer::tr("Change Picture ID") + ": ";
			switch (p(0))
			{
			case 0: result += Stringizer::tr("Move") + " " + pictures + " " + Stringizer::tr("to") + " " + target; break;
			case 1: result += Stringizer::tr("Swap") + " " + pictures + " " + Stringizer::tr("with") + " " + target; break;
			case 2: result += Stringizer::tr("Slide") + " " + pictures + " " + Stringizer::tr("by") + " " + target; break;
			default: result += Stringizer::tr("Unknown"); break;
			}
			return result + (p(5) ? ", " + Stringizer::tr("Ignore out of range") : QString());
		}
		case C::Maniac_SetGameOption: {
			const QStringList options = {Stringizer::tr("Run when inactive"), Stringizer::tr("Game speed"), Stringizer::tr("Picture limit"),
				Stringizer::tr("Frame skip"), Stringizer::tr("Mouse in messages"), Stringizer::tr("Battle origin"), Stringizer::tr("Battle animation limit"), Stringizer::tr("Face size")};
			QString result = Stringizer::tr("Set Game Option") + ": " + choiceName(options, p(1)) + " ";
			switch (p(1))
			{
			case 0:
				return result + (p(0) ? modeValue(p(0), p(2)) : p(2) ? Stringizer::tr("Keep running") : Stringizer::tr("Pause"));
			case 1: {
				result += modeValue(nibble(p(0), 0), p(2)) + " " + Stringizer::tr("FPS");
				if ((p(3) & 3) == 1) {
					result += ", " + Stringizer::tr("Test play off");
				} else if ((p(3) & 3) == 2) {
					result += ", " + Stringizer::tr("Test play on");
				}
				return result + (p(3) & 16 ? ", " + Stringizer::tr("Right Shift skips the messages") : QString());
			}
			case 3: {
				const QStringList skips = {Stringizer::tr("None"), "1/5", "1/3", "1/2"};
				return result + choiceName(skips, p(2));
			}
			case 4:
				return result + (p(0) ? modeValue(p(0), p(2)) : p(2) ? Stringizer::tr("Not allowed") : Stringizer::tr("Allowed"));
			case 5: {
				const QStringList origins = {Stringizer::tr("Center"), Stringizer::tr("Top left"), Stringizer::tr("Bottom left"), Stringizer::tr("Top right"),
					Stringizer::tr("Bottom right"), Stringizer::tr("Top"), Stringizer::tr("Bottom"), Stringizer::tr("Left"), Stringizer::tr("Right")};
				return result + choiceName(origins, p(2));
			}
			case 7:
				return result + modeValue(nibble(p(0), 0), p(2)) + "x" + modeValue(nibble(p(0), 1), p(3));
			default:
				return result + modeValue(nibble(p(0), 0), p(2));
			}
		}
		case C::Maniac_CallCommand: {
			// a constant: the command it calls by its name
			QString result = Stringizer::tr("Call Command") + ": "
				+ (nibble(p(0), 0) == 0 ? CallCommand::codeText(p(1)) : modeValue(nibble(p(0), 0), p(1)))
				+ (nibble(p(0), 3) != 0 || !text.isEmpty() ? ", " + maniacString(nibble(p(0), 3), p(4), text) : QString());
			switch (nibble(p(0), 1))
			{
			case 0:
			case 1:
				return result + ", " + maniacVariable(nibble(p(0), 1), p(2)) + " x" + modeValue(nibble(p(0), 2), p(3));
			case 3: {
				// the values from parameter 5, the modes of four of them in each parameter from the one in parameter 2
				QStringList values;
				for (int i = 0; i < p(3) && 5 + i < static_cast<int>(com.parameters.size()); ++i) {
					values << modeValue(nibble(p(p(2) + i / 4), i % 4), p(5 + i));
				}
				return result + ", [" + values.join(", ") + "]";
			}
			case 4: {
				// expressions from parameter 5, one after the other
				const size_t first = std::min<size_t>(5, com.parameters.size());
				std::vector<std::string> texts;
				if (!ManiacExpressionList::decode(std::span<const int32_t>(com.parameters.data() + first, com.parameters.size() - first), texts)) {
					return result + ", " + Stringizer::tr("(Expression)");
				}
				QStringList values;
				for (const auto& one : texts) {
					values << QString::fromStdString(one);
				}
				return result + ", [" + values.join(", ") + "]";
			}
			default:
				return result;
			}
		}
		case C::Maniac_ControlStrings: {
			QString target;
			const int mode = p(0) & 15;
			switch (mode)
			{
			case 0: target = stringVariable(p(1)); break;
			case 1: target = QString("T[%1-%2]").arg(Stringizer::idNumber(p(1))).arg(Stringizer::idNumber(p(2))); break;
			case 2: target = QString("T[%1]").arg(variable(p(1))); break;
			case 3: target = QString("T[%1-%2]").arg(variable(p(1)), variable(p(2))); break;
			default: target = "T[?]";
			}
			const int operation = p(3) & 255;
			const int function = (p(3) >> 8) & 255;
			const QStringList operations = {Stringizer::tr("Set"), Stringizer::tr("Append"), Stringizer::tr("To number"), Stringizer::tr("Get length"), Stringizer::tr("Find"),
				Stringizer::tr("Split"), QString(), Stringizer::tr("Save to file"), Stringizer::tr("Remove first line"), Stringizer::tr("Find (regular expression)"),
				Stringizer::tr("Match (regular expression)")};
			QString result = Stringizer::tr("Control Strings") + ": " + target + " " + choiceName(operations, operation);
			if (operation == 0 || operation == 1) {
				const QStringList functions = {Stringizer::tr("Text"), Stringizer::tr("Number"), Stringizer::tr("Switch"), Stringizer::tr("Database name"),
					Stringizer::tr("Database description"), QString(), Stringizer::tr("Concatenation"), Stringizer::tr("Insertion"), Stringizer::tr("Replacement"),
					Stringizer::tr("Part of a text"), Stringizer::tr("Strings joined"), QString(), Stringizer::tr("File contents"), Stringizer::tr("Text without a part"),
					Stringizer::tr("Replacement (regular expression)")};
				result += ", " + choiceName(functions, function);
				if (function == 0) {
					result += " " + maniacString(nibble(p(0), 1), p(4), text);
				} else if (function == 1) {
					result += " " + modeValue(nibble(p(0), 1), p(4));
				}
			} else if (operation == 2 || operation == 3) {
				result += ", " + variable(p(4));
			}
			return result;
		}
		case C::Maniac_GetGameInfo: {
			const QStringList infos = {Stringizer::tr("Map size"), Stringizer::tr("Tiles"), Stringizer::tr("Window size"), Stringizer::tr("Screen pixels"),
				Stringizer::tr("Event processing state"), Stringizer::tr("Chipset ID"), Stringizer::tr("Face graphic"), Stringizer::tr("Character graphic"),
				Stringizer::tr("Screen position"), Stringizer::tr("Screen shake"), Stringizer::tr("Current BGM")};
			QString result = Stringizer::tr("Get Game Info") + ": " + choiceName(infos, p(1));
			switch (p(1))
			{
			case 1: return result + " " + (p(2) ? Stringizer::tr("Upper layer") : Stringizer::tr("Lower layer")) + ", "
				+ area(p(0), 0, com, 3) + ", " + variable(p(7));
			case 3: return result + ", " + area(p(0), 0, com, 3) + ", " + variable(p(7))
				+ (p(2) & 1 ? ", " + Stringizer::tr("Ignore alpha") : QString());
			case 4: return result + ", " + Stringizer::tr("Levels up") + " " + modeValue(nibble(p(0), 2), p(4)) + ", " + variable(p(2));
			case 6:
				if (p(4) == 1) {
					return result + " " + Stringizer::tr("Message") + ", " + stringVariable(p(2)) + ", " + variable(p(3));
				}
				[[fallthrough]];
			case 7: return result + " " + (p(4) == 1 ? Stringizer::tr("Event") : Stringizer::tr("Hero")) + " " + modeValue(nibble(p(0), 0), p(5))
				+ (p(6) ? " " + Stringizer::tr("(Current)") : QString()) + ", " + stringVariable(p(2)) + ", " + variable(p(3));
			case 10: return result + ", " + stringVariable(p(2)) + ", " + variable(p(3));
			default: return result + ", " + variable(p(2));
			}
		}
		case C::Maniac_EditPicture:
			return Stringizer::tr("Edit Picture") + ": " + modeValue(nibble(p(0), 0), p(1)) + ", " + area(p(0), 1, com, 2)
				+ ", " + maniacVariable(nibble(p(0), 5), p(6)) + (p(7) & 1 ? ", " + Stringizer::tr("Opaque") : QString())
				+ (p(7) & 2 ? ", " + Stringizer::tr("Skip transparent pixels") : QString());
		case C::Maniac_WritePicture:
			return Stringizer::tr("Write Picture") + ": " + (p(1) == 1 ? Stringizer::tr("Picture") + " " + modeValue(nibble(p(0), 0), p(2)) : Stringizer::tr("Screen"))
				+ ", " + maniacString(nibble(p(0), 1), p(3), fileName(com.string))
				+ (p(1) == 1 && (p(4) & 1) ? ", " + Stringizer::tr("With the effects") : QString())
				+ (p(1) == 1 && (p(4) & 2) ? ", " + Stringizer::tr("Opaque") : QString());
		case C::Maniac_AddMoveRoute: {
			const int modes = p(0);
			auto value = [&](int slot, int index) { return modeValue(nibble(modes, slot), p(index)); };
			const QString file = maniacString(nibble(modes, 4), p(5), fileName(com.string));
			QString result = Stringizer::tr("Add Move Route") + ": ";
			if (nibble(modes, 0) != 0) {
				// the action in a variable, its values as they are
				return result + Stringizer::tr("Action") + " " + value(0, 1) + ", " + value(1, 2) + ", " + value(2, 3) + ", " + value(3, 4)
					+ ", " + file;
			}
			switch (p(1))
			{
			case 0:
				result += nibble(modes, 1) != 0 ? Stringizer::tr("Move") + " " + value(1, 2)
					: p(2) >= 0 && p(2) <= 11 ? Stringizer::moveCommand(p(2)) : Stringizer::tr("Unknown");
				return result + " x" + value(2, 3);
			case 1:
				return result + (nibble(modes, 1) != 0 ? Stringizer::tr("Face") + " " + value(1, 2)
					: p(2) >= 0 && p(2) <= 10 ? Stringizer::moveCommand(12 + p(2)) : Stringizer::tr("Unknown"));
			case 2:
				return result + Stringizer::tr("Wait");
			case 3:
				return result + Stringizer::tr("Jump") + " (" + value(1, 2) + "," + value(2, 3) + ")";
			case 4: {
				const QStringList states = {Stringizer::tr("Jump"), Stringizer::tr("Fixed direction"), Stringizer::tr("Phasing"),
					Stringizer::tr("Stepping animation")};
				return result + choiceName(states, p(2)) + " " + (p(3) ? Stringizer::tr("On") : Stringizer::tr("Off"));
			}
			case 5: {
				const QStringList settings = {Stringizer::tr("Movement speed"), Stringizer::tr("Movement frequency"), Stringizer::tr("Transparency")};
				return result + choiceName(settings, p(2)) + " = " + value(2, 3);
			}
			case 6:
				// S[x] or S[V[x]]
				return result + Stringizer::tr("Switch") + " " + modeValue(nibble(modes, 1) + 3, p(2)) + " = " + value(2, 3);
			case 7:
				return result + Stringizer::tr("Change Graphic") + " " + file + ", " + value(1, 2);
			case 8:
				return result + Stringizer::tr("Play Sound Effect") + " " + file + ", " + value(1, 2) + ", " + value(2, 3) + ", " + value(3, 4);
			default:
				return result + Stringizer::tr("Unknown");
			}
		}
		case C::Maniac_EditTile: {
			QString result = Stringizer::tr("Edit Tile") + ": " + modeValue(nibble(p(0), 0), p(1)) + ", " + area(p(0), 1, com, 2) + ", "
				+ (p(8) ? Stringizer::tr("Tiles from") + " " + maniacVariable(nibble(p(0), 5), p(6))
					: Stringizer::tr("Tile") + " " + modeValue(nibble(p(0), 5), p(6)))
				+ ", " + (p(9) ? Stringizer::tr("Upper layer") : Stringizer::tr("Lower layer"));
			if (nibble(p(0), 6) != 0 || p(10) != 0) {
				result += ", " + Stringizer::tr("Chipset") + " " + modeValue(nibble(p(0), 6), p(10));
			}
			if (nibble(p(0), 7) != 0 || p(11) != -1) {
				result += ", " + Stringizer::tr("Frame") + " " + modeValue(nibble(p(0), 7), p(11));
			}
			return result + (p(7) & 1 ? ", " + Stringizer::tr("No autotile") : QString())
				+ (p(7) & 2 ? ", " + Stringizer::tr("Clear") : QString());
		}
		case C::Maniac_ControlTextProcessing: {
			QString event;
			switch (p(0))
			{
			case 0:
				event = p(2) == 0 ? Stringizer::tr("None") : QString("%1:%2").arg(Stringizer::idNumber(p(2))).arg(Stringizer::commonEventName(p(2)));
				break;
			case 1:
			case 2: event = modeValue(p(0), p(2)); break;
			case 3: event = "\"" + text + "\""; break;
			case 4: event = stringVariable(p(2)); break;
			case 5: event = QString("T[%1]").arg(variable(p(2))); break;
			default: event = "?"; break;
			}
			QStringList hooks;
			if (p(1) & 1) hooks << Stringizer::tr("User event");
			if (p(1) & 2) hooks << Stringizer::tr("Window created");
			if (p(1) & 4) hooks << Stringizer::tr("Window destroyed");
			if (p(1) & 8) hooks << Stringizer::tr("Each character");
			QString result = Stringizer::tr("Control Text Processing") + ": " + event + " (" + (hooks.isEmpty() ? Stringizer::tr("Never") : hooks.join(", "))
				+ ")";
			// the first variable and string of the arguments, 0: none
			auto arguments = [&](const QString& name, int numbers, int texts) {
				if (numbers != 0 || texts != 0) {
					result += ", " + name + " " + (numbers ? variable(numbers) : "-") + " " + (texts ? stringVariable(texts) : "-");
				}
			};
			arguments(Stringizer::tr("System"), p(3), p(4));
			arguments(Stringizer::tr("User"), p(5), p(6));
			return result;
		}
		case C::Maniac_Script: {
			// the targets of the values returned, as Maniac's TPC writes them: @js [s[1], v[2]] .run "code"
			const QString targets = scriptTargets(com);
			return Stringizer::tr("Script") + (targets.isEmpty() ? QString() : " [" + targets + "]") + ": "
				+ (p(0) == 0 ? text : maniacStringVariable(p(0) - 1, p(1)));
		}
		case C::Maniac_Script_2:
			return "	" + text;
		case C::Maniac_Zoom:
			return Stringizer::tr("Zoom") + ": (" + modeValue(nibble(p(0), 0), p(1)) + "," + modeValue(nibble(p(0), 1), p(2)) + "), "
				+ modeValue(nibble(p(0), 2), p(3)) + "%, " + modeValue(nibble(p(0), 3), p(4)) + " " + Stringizer::tr("frames") + ", "
				+ Stringizer::tr("Layer") + " " + modeValue(nibble(p(0), 4), p(5)) + (p(6) ? " " + Stringizer::tr("(Wait)") : QString());
		case C::Maniac_Console: {
			QString result = Stringizer::tr("Console") + ": ";
			QStringList options;
			if (p(1) == 2 || p(1) == 3) {
				if (p(2) & 1) options << Stringizer::tr("Control codes");
				if (p(2) & 2) options << Stringizer::tr("Hexadecimal");
			}
			switch (p(1))
			{
			case 0: return result + Stringizer::tr("Open");
			case 1: return result + Stringizer::tr("Close");
			case 2:
				if (p(2) & 4) options << Stringizer::tr("No line break");
				result += Stringizer::tr("Write") + " " + maniacString(nibble(p(0), 2), p(3), text);
				break;
			case 3:
				result += Stringizer::tr("Read") + " " + maniacStringVariable(nibble(p(0), 2), p(3)) + ", " + Stringizer::tr("Maximum length")
					+ " " + modeValue(nibble(p(0), 3), p(4));
				break;
			case 4:
				result += Stringizer::tr("Text color") + " ";
				result += p(2) & 8 ? modeValue(nibble(p(0), 2), p(3)) : Stringizer::tr("Kept");
				result += ", " + Stringizer::tr("Background color") + " ";
				result += p(2) & 16 ? modeValue(nibble(p(0), 3), p(4)) : Stringizer::tr("Kept");
				break;
			default: return result + Stringizer::tr("Unknown");
			}
			return result + (options.isEmpty() ? QString() : " (" + options.join(", ") + ")");
		}
		case C::Maniac_ControlSelfVariable: {
			const int modes = p(0);
			// the owner in the nibble slot, its event and map in the parameters event, event + 1
			auto owner = [&](int slot, int event) -> QString {
				switch (nibble(modes, slot))
				{
				case 0: return Stringizer::tr("Game");
				case 1:
					return Stringizer::tr("Common event") + " " + (nibble(modes, slot + 1) == 0
						? QString("%1:%2").arg(Stringizer::idNumber(p(event))).arg(Stringizer::commonEventName(p(event)))
						: modeValue(nibble(modes, slot + 1), p(event)));
				case 2:
					return Stringizer::tr("Map event") + " " + modeValue(nibble(modes, slot + 1), p(event)) + " ("
						+ Stringizer::tr("Map") + " " + modeValue(nibble(modes, slot + 2), p(event + 1)) + ")";
				case 3: return Stringizer::tr("Current event");
				case 4: return Stringizer::tr("Calling event");
				default: return Stringizer::tr("Unknown");
				}
			};
			const int data = (p(7) >> 4) & 3;
			const QStringList datas = {Stringizer::tr("Variables"), Stringizer::tr("Strings"), Stringizer::tr("Switches"), Stringizer::tr("All")};
			const QString letter = QStringList{"V", "T", "S", "?"}[data];
			QString result = Stringizer::tr("Control Self Variable") + ": " + owner(0, 1) + ", ";
			const QString count = modeValue(p(7) & 15, p(8));
			if (p(9) == 2) {
				return result + Stringizer::tr("Reset all") + " " + choiceName(datas, data) + ", " + Stringizer::tr("Events") + " " + count;
			}
			// the first one: 1 a number, 2 in a variable
			const QString first = nibble(modes, 3) == 2 ? variable(p(3)) : QString::number(p(3));
			result += letter + "[" + first + "] x" + count;
			if (p(9) == 1) {
				return result + ", " + Stringizer::tr("Reset");
			}
			if (p(9) != 0) {
				return result + ", " + Stringizer::tr("Unknown");
			}
			switch (nibble(modes, 7))
			{
			case 0:
				return result + " = " + (data == 1 ? "\"" + text.section('\n', 0, 0) + "\"" : QString::number(p(6)));
			case 1:
			case 2: {
				const QString from = nibble(modes, 7) == 1 ? QString::number(p(6)) : variable(p(6));
				return result + " = " + (nibble(modes, 4) == 0 ? QString() : owner(4, 4) + " ") + letter + "[" + from + "]"
					+ (p(7) & 0x100 ? " " + Stringizer::tr("(array)") : QString());
			}
			default:
				return result + " = ?";
			}
		}
		case C::Maniac_ControlMediaOption: {
			const QStringList settings = {Stringizer::tr("Screen mode"), Stringizer::tr("Window zoom"), Stringizer::tr("Window interpolation"),
				Stringizer::tr("Window within the display"), Stringizer::tr("Full screen interpolation"), Stringizer::tr("Full screen uneven pixels"),
				Stringizer::tr("Full screen stretch"), Stringizer::tr("Show the frame rate"), Stringizer::tr("Save as the default"),
				Stringizer::tr("Audio volume")};
			const QString setting = choiceName(settings, p(2));
			return Stringizer::tr("Control Media Option") + ": " + (p(1) == 1
				? Stringizer::tr("Set") + " " + setting + " = " + modeValue(nibble(p(0), 2), p(3))
				: Stringizer::tr("Get") + " " + setting + ", " + maniacVariable(nibble(p(0), 2), p(3)));
		}
		default:
			return Stringizer::tr("Unknown");
		}
	}
}
