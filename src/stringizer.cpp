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

#include <QObject>
#include <algorithm>
#include <cstdlib>
#include "stringizer.h"
#include "model/call_command.h"
#include "model/event_command_defaults.h"
#include "model/game_setup.h"
#include "model/maniac_expression.h"
#include "model/maniac_expression_list.h"
#include "model/move_route_codec.h"
#include "common/dbstring.h"
#include <lcf/rpg/eventcommand.h>
#include <lcf/rpg/database.h>
#include "core.h"

/*
 * FIXME: This uses some very verbose way to satisfy lupdate not swallowing
 * strings from anonymous namespace by invoking the translation function directly.
 */

namespace
{
	/** The database of Stringizer::DatabaseScope, null for the project's */
	const lcf::rpg::Database* scoped_database = nullptr;

	/** The database the names are read from */
	const lcf::rpg::Database& database()
	{
		return scoped_database ? *scoped_database : core().project()->database();
	}

	// Helper functions
	QString variable(int id, bool show_name = false)
	{
		if (show_name)
			return QString("V[%1:%2]").arg(Stringizer::idNumber(id)).arg(Stringizer::varName(id));
		else
			return QString("V[%1]").arg(Stringizer::idNumber(id));
	}

	QString valueOrVariable(bool is_variable, int value)
	{
		return is_variable ? variable(value)
						   : QString::number(value);
	}

	// a value of RPG Maker, or with the Maniac Patch the one in a variable
	// or a variable pointer (mode 0: the value itself, shown by given)
	QString valueOr(int mode, int value, const QString& given)
	{
		switch (mode)
		{
		case 0:
			return given;
		case 1:
			return variable(value);
		case 2:
			return QString("V[%1]").arg(variable(value));
		default:
			return "?";
		}
	}

	// a text of the command, or with the Maniac Patch a string variable:
	// T[x] (mode 1) or T[V[x]] (mode 2)
	QString textOr(int mode, int id, const QString& text)
	{
		switch (mode)
		{
		case 0:
			return text;
		case 1:
			return QString("T[%1:%2]").arg(Stringizer::idNumber(id)).arg(Stringizer::stringVarName(id));
		case 2:
			return QString("T[%1]").arg(variable(id));
		default:
			return "?";
		}
	}

	QString heroes(int mode, int id)
	{
		switch (mode)
		{
		case 0:
			return Stringizer::tr("Entire Party");
		case 1:
			return Stringizer::heroName(id);
		case 2:
			return Stringizer::tr("Hero") + " " + variable(id);
		case 3: // Maniac Patch: a variable pointer
			return Stringizer::tr("Hero") + " " + QString("V[%1]").arg(variable(id));
		default:
			return Stringizer::tr("Unknown");
		}
	}

	QString map(int id)
	{
		return QString("%1").arg(Stringizer::idNumber(id)) + ":" + Stringizer::mapName(id);
	}

	QString tenthSeconds(int t)
	{
		return QString::number(t / 10.0, 'f', 1) + "s";
	}

	QString characterName(int id)
	{
		switch (id)
		{
		case 10001:
			return Stringizer::tr("Hero");
		case 10002:
			return Stringizer::tr("Boat");
		case 10003:
			return Stringizer::tr("Ship");
		case 10004:
			return Stringizer::tr("Airship");
		case 10005:
			return Stringizer::tr("This Event");
		default:
			return Stringizer::eventName(id);
		}
	}

	QString formatTime(int seconds)
	{
		return QString("%1M %2S").arg(seconds / 60).arg(seconds % 60, 2, 10, QChar('0'));
	}

	int parameter(const lcf::rpg::EventCommand& com, size_t index, int fallback = 0)
	{
		return index < com.parameters.size() ? com.parameters[index] : fallback;
	}

	// Maniac Patch: the mode of a value in the 4 bits of slot of a parameter
	int modeOf(int modes, int slot)
	{
		return (modes >> (slot * 4)) & 15;
	}

	// a number, V[x], V[V[x]], S[x] or S[V[x]] (ValueOrVariable of EasyRPG Player)
	QString modeValue(int mode, int value)
	{
		switch (mode)
		{
		case 0:
			return QString::number(value);
		case 1:
			return variable(value);
		case 2:
			return QString("V[%1]").arg(variable(value));
		case 3:
			return QString("S[%1]").arg(Stringizer::idNumber(value));
		case 4:
			return QString("S[%1]").arg(variable(value));
		default:
			return "?";
		}
	}

	// a Maniac Patch expression: count words of bytecode from first
	QString expression(const lcf::rpg::EventCommand& com, size_t first, size_t count)
	{
		const size_t size = com.parameters.size();
		first = std::min(first, size);
		count = std::min(count, size - first);
		std::string text;
		if (ManiacExpression::decode(std::span<const int32_t>(com.parameters.data() + first, count), text)) {
			return QString::fromStdString(text);
		}
		return Stringizer::tr("(Expression)");
	}

	QString comparison(int op)
	{
		static const char* operators[] = {"==", ">=", "<=", ">", "<", "!="};
		return op >= 0 && op < 6 ? operators[op] : "?";
	}

	// Stringizers
	QString stringizeCallCommonEvent(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Call Common Event") + ": " + Stringizer::commonEventName(com.parameters[0]);
	}

	QString monsterAmount(const lcf::rpg::EventCommand& com)
	{
		const QString sign = com.parameters[1] ? "-" : "+";
		switch (com.parameters[2]) {
			case 0: return sign + QString::number(com.parameters[3]);
			case 1: return sign + variable(com.parameters[3]);
			case 2: return sign + QString::number(com.parameters[3]) + "%";
			default: return Stringizer::tr("Unknown");
		}
	}

	QString stringizeForceFlee(const lcf::rpg::EventCommand& com)
	{
		QString target;
		switch (com.parameters[0]) {
			case 0: target = Stringizer::tr("Party"); break;
			case 1: target = Stringizer::tr("All Monsters"); break;
			case 2: {
				// Maniac Patch: the monster's mode in p3
				const int mode = modeOf(parameter(com, 3), 0);
				target = Stringizer::tr("Monster %1").arg(valueOr(mode, com.parameters[1], QString::number(com.parameters[1] + 1)));
				break;
			}
			default: target = Stringizer::tr("Unknown"); break;
		}
		// p2: 1 (Ignore if Target is Surrounded), the target does not flee when surrounded
		return Stringizer::tr("Force Flee") + ": " + target
			+ (com.parameters.size() > 2 && com.parameters[2] != 0 ? " " + Stringizer::tr("(Unless Surrounded)") : QString());
	}

	QString stringizeEnableCombo(const lcf::rpg::EventCommand& com)
	{
		// Maniac Patch: the modes of the hero, the command and the times in p3
		const int modes = parameter(com, 3);
		return Stringizer::tr("Enable Combo") + ": "
			+ valueOr(modeOf(modes, 0), com.parameters[0], Stringizer::heroName(com.parameters[0])) + ", "
			+ valueOr(modeOf(modes, 2), com.parameters[2], QString::number(com.parameters[2])) + "x"
			+ valueOr(modeOf(modes, 1), com.parameters[1], Stringizer::battleCommandName(com.parameters[1]));
	}

	QString stringizeChangeClass(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Change Class") + ": "
			+ heroes(com.parameters[0], com.parameters[1]) + ", "
			// Maniac Patch: the class's mode in nibble 1 of p7
			+ valueOr(modeOf(parameter(com, 7), 1), com.parameters[2], Stringizer::className(com.parameters[2]));
	}

	QString stringizeChangeBattleCommands(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Change Battle Commands") + ": "
			+ heroes(com.parameters[0], com.parameters[1]) + ", "
			+ (com.parameters[3] ? Stringizer::tr("Add") : Stringizer::tr("Remove")) + " "
			// Maniac Patch: the command's mode in nibble 1 of p4
			+ valueOr(modeOf(parameter(com, 4), 1), com.parameters[2], Stringizer::battleCommandName(com.parameters[2]));
	}

	QString stringizeShowMessage(const lcf::rpg::EventCommand& com)
	{
		// the next lines are aligned under the text by the command list
		return Stringizer::tr("Message") + ": " + ToQString(com.string);
	}

	// Maniac Patch: the size of the window, the font and the spacing set by
	// Message Options (0 keeps one; their modes in the nibbles of p4)
	QString messageExtras(const lcf::rpg::EventCommand& com)
	{
		const int modes = parameter(com, 4);
		QStringList extras;
		const auto value = [&](int slot, size_t index) { return modeValue(modeOf(modes, slot), parameter(com, index)); };
		if (parameter(com, 5) != 0 || parameter(com, 6) != 0 || modeOf(modes, 0) || modeOf(modes, 1)) {
			extras << Stringizer::tr("Window") + " " + value(0, 5) + "x" + value(1, 6);
		}
		if (!com.string.empty() || modeOf(modes, 2)) {
			extras << Stringizer::tr("Font") + " " + textOr(modeOf(modes, 2), parameter(com, 7), "\"" + ToQString(com.string) + "\"");
		}
		if (parameter(com, 8) != 0 || modeOf(modes, 3)) {
			extras << Stringizer::tr("Size") + " " + value(3, 8);
		}
		if (parameter(com, 9) != 0 || parameter(com, 10) != 0 || modeOf(modes, 4) || modeOf(modes, 5)) {
			extras << Stringizer::tr("Spacing") + " " + value(4, 9) + "/" + value(5, 10);
		}
		return extras.isEmpty() ? QString() : ", " + extras.join(", ");
	}

	QString stringizeMessageOptions(const lcf::rpg::EventCommand& com)
	{
		QString position;
		switch (com.parameters[1])
		{
		case 0:
			position = Stringizer::tr("Top"); break;
		case 1:
			position = Stringizer::tr("Center"); break;
		case 2:
			position = Stringizer::tr("Bottom"); break;
		default:
			position = Stringizer::tr("Unknown");
		}
		return Stringizer::tr("Message Options") + ": "
			+ (com.parameters[0] ? Stringizer::tr("Transp") : Stringizer::tr("Normal")) + ", "
			+ position + ", "
			+ (com.parameters[2] ? Stringizer::tr("Auto") : Stringizer::tr("Fixed")) + ", "
			+ (com.parameters[3] ? Stringizer::tr("Continue Processes") : Stringizer::tr("Halt Processes"))
			+ messageExtras(com);
	}

	QString stringizeChangeFaceGraphic(const lcf::rpg::EventCommand& com)
	{
		// Maniac Patch: the modes of the file (T[p4]) and of the index in p3
		const int modes = parameter(com, 3);
		return Stringizer::tr("Change Face Graphic") + ": "
			+ textOr(modeOf(modes, 0), parameter(com, 4), ToQString(com.string)) + ", "
			+ modeValue(modeOf(modes, 1), com.parameters[0]) + ", "
			+ (com.parameters[1] ? Stringizer::tr("Right") : Stringizer::tr("Left"))
			+ (com.parameters[2] ? ", " + Stringizer::tr("Flipped") : "")
			// and an animation to the end index in p6
			+ (parameter(com, 5) & 2 ? ", " + Stringizer::tr("Animated to %1").arg(modeValue(modeOf(modes, 2), parameter(com, 6))) : "");
	}

	QString stringizeShowChoice(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Show Choice") + ": " + ToQString(com.string);
	}

	QString stringizeInputNumber(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Input Number") + ": "
			+ Stringizer::tr("%1 Digits").arg(QString::number(com.parameters[0])) + ", "
			+ variable(com.parameters[1]);
	}

	QString stringizeControlSwitches(const lcf::rpg::EventCommand& com)
	{
		QString switches, operation;
		switch (com.parameters[0])
		{
		case 0:
			switches = QString("S[%1:%2]").arg(Stringizer::idNumber(com.parameters[1]))
										  .arg(Stringizer::switchName(com.parameters[1]));
			break;
		case 1:
			switches = QString("S[%1-%2]").arg(Stringizer::idNumber(com.parameters[1]))
										  .arg(Stringizer::idNumber(com.parameters[2]));
			break;
		case 2:
			switches = QString("S[V%1]").arg(Stringizer::idNumber(com.parameters[1]));
			break;
		default:
			switches = "S[????]";
		}

		switch (com.parameters[3])
		{
		case 0:
			operation = Stringizer::tr("ON"); break;
		case 1:
			operation = Stringizer::tr("OFF"); break;
		case 2:
			operation = Stringizer::tr("Toggle"); break;
		default:
			operation = Stringizer::tr("Unknown"); break;
		}
		return Stringizer::tr("Control Switches") + ": " + switches + " " + operation;
	}

	QString heroField(int field)
	{
		switch (field)
		{
		case 0:
			return Stringizer::tr("Level");
		case 1:
			return Stringizer::tr("Experience");
		case 2:
			return Stringizer::tr("HP");
		case 3:
			return Stringizer::tr("MP");
		case 4:
			return Stringizer::tr("Max HP");
		case 5:
			return Stringizer::tr("Max MP");
		case 6:
			return Stringizer::tr("Attack");
		case 7:
			return Stringizer::tr("Defense");
		case 8:
			return Stringizer::tr("Intelligence");
		case 9:
			return Stringizer::tr("Agility");
		case 10:
			return Stringizer::tr("Weapon ID");
		case 11:
			return Stringizer::tr("Shield ID");
		case 12:
			return Stringizer::tr("Armor ID");
		case 13:
			return Stringizer::tr("Helmet ID");
		case 14:
			return Stringizer::tr("Accesory ID");
		case 15:
			return Stringizer::tr("ID");
		case 16:
			return Stringizer::tr("ATB");
		case 17:
			return Stringizer::tr("Experience to Next Level");
		default:
			return Stringizer::tr("Unknown");
		}
	}

	QString stringizeControlVars(const lcf::rpg::EventCommand& com)
	{
		auto p = [&com](size_t index) { return parameter(com, index); };
		QString variables, operation, operand;
		switch (p(0))
		{
		case 0:
			variables = variable(p(1), true);
			break;
		case 1:
			variables = QString("V[%1-%2]").arg(Stringizer::idNumber(p(1)))
										   .arg(Stringizer::idNumber(p(2)));
			break;
		case 2:
			variables = QString("V[%1]").arg(variable(p(1)));
			break;
		case 3: // Maniac Patch: from V[a] to V[b]
			variables = QString("V[%1-%2]").arg(variable(p(1)), variable(p(2)));
			break;
		case 4: // Maniac Patch: the length and the expression at p1
			variables = QString("V[%1]").arg(expression(com, p(1) + 1, p(p(1))));
			break;
		default:
			variables = "[????]";
		}

		static const char* operations[] = {"=", "+", "-", "*", "/", "%", "|", "&", "^", "<<", ">>"};
		operation = p(3) >= 0 && p(3) <= 10 ? operations[p(3)] : "?";

		// Maniac Patch: the mode of the id of operands 4-9
		const int mode = com.parameters.size() > 7 ? p(7) : 0;
		switch (p(4))
		{
		case 0: // Constant
			operand = QString::number(p(5));
			break;
		case 1: // Value of Variable
			operand = variable(p(5));
			break;
		case 2: // Value of Variable referenced by another Variable
			operand = QString("V[%1]").arg(variable(p(5)));
			break;
		case 3: // Random Value
			operand = Stringizer::tr("Random %1-%2").arg(modeValue(modeOf(mode, 0), p(5)), modeValue(modeOf(mode, 1), p(6)));
			break;
		case 4: // Items
			operand = (p(6) ? Stringizer::tr("Number Equipped") : Stringizer::tr("Number Possessed")) + " "
				+ (mode ? Stringizer::tr("Item") + " " + modeValue(mode, p(5)) : Stringizer::itemName(p(5)));
			break;
		case 5: // Hero
			operand = (mode ? Stringizer::tr("Hero") + " " + modeValue(mode, p(5)) : Stringizer::heroName(p(5)))
				+ " " + heroField(p(6));
			break;
		case 6: // Characters
			operand = (mode ? Stringizer::tr("Event") + " " + modeValue(mode, p(5)) : characterName(p(5))) + " ";
			switch (p(6))
			{
			case 0:
				operand += Stringizer::tr("Map ID"); break;
			case 1:
				operand += Stringizer::tr("X Coordinate"); break;
			case 2:
				operand += Stringizer::tr("Y Coordinate"); break;
			case 3:
				operand += Stringizer::tr("Orientation"); break;
			case 4:
				operand += Stringizer::tr("Screen X"); break;
			case 5:
				operand += Stringizer::tr("Screen Y"); break;
			case 6:
				operand += Stringizer::tr("Event ID"); break;
			default:
				operand += Stringizer::tr("Unknown");
			}
			break;
		case 7: // More
			switch (p(5)) {
			case 0:
				operand = Stringizer::tr("Gold"); break;
			case 1:
				operand = Stringizer::tr("Timer 1"); break;
			case 2:
				operand = Stringizer::tr("Size of Party"); break;
			case 3:
				operand = Stringizer::tr("Number of Saves"); break;
			case 4:
				operand = Stringizer::tr("Number of Battles"); break;
			case 5:
				operand = Stringizer::tr("Number of Won Battles"); break;
			case 6:
				operand = Stringizer::tr("Number of Lost Battles"); break;
			case 7:
				operand = Stringizer::tr("Number of Escapes"); break;
			case 8:
				operand = Stringizer::tr("MIDI Play Position"); break;
			case 9:
				operand = Stringizer::tr("Timer 2"); break;
			case 10:
				operand = Stringizer::tr("Date (YYMMDD)"); break;
			case 11:
				operand = Stringizer::tr("Time (HHMMSS)"); break;
			case 12:
				operand = Stringizer::tr("Frames"); break;
			case 13:
				operand = Stringizer::tr("Maniac Patch Version"); break;
			default:
				operand = Stringizer::tr("Unknown");
			}
			break;
		case 8: { // Monster (troop slot from 0)
			static const char* fields[] = {QT_TRANSLATE_NOOP("Stringizer", "HP"), QT_TRANSLATE_NOOP("Stringizer", "MP"),
				QT_TRANSLATE_NOOP("Stringizer", "Max HP"), QT_TRANSLATE_NOOP("Stringizer", "Max MP"),
				QT_TRANSLATE_NOOP("Stringizer", "Attack"), QT_TRANSLATE_NOOP("Stringizer", "Defense"),
				QT_TRANSLATE_NOOP("Stringizer", "Intelligence"), QT_TRANSLATE_NOOP("Stringizer", "Agility"),
				QT_TRANSLATE_NOOP("Stringizer", "ID"), QT_TRANSLATE_NOOP("Stringizer", "ATB")};
			operand = (mode ? Stringizer::tr("Monster") + " " + modeValue(mode, p(5)) : Stringizer::tr("Monster %1").arg(p(5) + 1))
				+ " " + (p(6) >= 0 && p(6) < 10 ? Stringizer::tr(fields[p(6)]) : Stringizer::tr("Unknown"));
			break;
		}
		case 9: // Maniac Patch: party member (from 0)
			operand = (mode ? Stringizer::tr("Party Member") + " " + modeValue(mode, p(5)) : Stringizer::tr("Party Member %1").arg(p(5) + 1))
				+ " " + heroField(p(6));
			break;
		case 10: // Maniac Patch: switch (0 or 1)
			operand = p(6) ? QString("S[%1]").arg(variable(p(5))) : QString("S[%1]").arg(Stringizer::idNumber(p(5)));
			break;
		case 11:
			operand = QString("pow(%1, %2)").arg(modeValue(modeOf(p(7), 0), p(5)), modeValue(modeOf(p(7), 1), p(6)));
			break;
		case 12:
			operand = QString("sqrt(%1, %2)").arg(modeValue(modeOf(p(7), 0), p(5))).arg(p(6));
			break;
		case 13:
		case 14:
			operand = QString(p(4) == 13 ? "sin(%1, %2, %3)" : "cos(%1, %2, %3)")
				.arg(modeValue(modeOf(p(7), 0), p(5)), modeValue(modeOf(p(7), 1), p(8))).arg(p(6));
			break;
		case 15:
			operand = QString("atan2(%1, %2, %3)").arg(modeValue(modeOf(p(8), 0), p(5)), modeValue(modeOf(p(8), 1), p(6))).arg(p(7));
			break;
		case 16:
		case 17:
			operand = QString(p(4) == 16 ? "min(%1, %2)" : "max(%1, %2)")
				.arg(modeValue(modeOf(p(7), 0), p(5)), modeValue(modeOf(p(7), 1), p(6)));
			break;
		case 18:
			operand = QString("abs(%1)").arg(modeValue(modeOf(p(6), 0), p(5)));
			break;
		case 19: {
			static const char* binaries[] = {"?", "+", "-", "*", "/", "%", "|", "&", "^", "<<", ">>"};
			operand = QString("(%1 %2 %3)").arg(modeValue(modeOf(p(8), 0), p(6)),
				p(5) >= 1 && p(5) <= 10 ? binaries[p(5)] : "?", modeValue(modeOf(p(8), 1), p(7)));
			break;
		}
		case 20:
			operand = QString("(%1 %2 %3 ? %4 : %5)").arg(modeValue(modeOf(p(10), 0), p(6)), comparison(p(5)),
				modeValue(modeOf(p(10), 1), p(7)), modeValue(modeOf(p(10), 2), p(8)), modeValue(modeOf(p(10), 3), p(9)));
			break;
		case 21: // Maniac Patch: the length and the expression from p6
			operand = expression(com, 6, p(5));
			break;
		case 22:
			operand = QString("lerp(%1, %2, %3, %4)").arg(modeValue(modeOf(p(5), 0), p(6)), modeValue(modeOf(p(5), 1), p(7)),
				modeValue(modeOf(p(5), 2), p(8)), modeValue(modeOf(p(5), 3), p(9)));
			break;
		case 23:
		case 24:
		case 25: {
			static const char* names[] = {"arraysum", "arraymin", "arraymax"};
			operand = QString("%1(%2, %3)").arg(names[p(4) - 23], modeValue(modeOf(p(5), 0), p(6)), modeValue(modeOf(p(5), 1), p(7)));
			break;
		}
		default:
			operand = Stringizer::tr("Unknown");
		}

		return Stringizer::tr("Control Vars") + ": "
			+ variables + " " + operation + " " + operand;

	}

	QString stringizeTimerOperation(const lcf::rpg::EventCommand& com)
	{
		QString command = Stringizer::tr("Timer %1 Operation").arg(com.parameters.size() <= 5 ? 1 : com.parameters[5]+1);

		switch (com.parameters[0])
		{
		case 0:
			return command + ": " + Stringizer::tr("Set") + " "
				+ valueOr(com.parameters[1], com.parameters[2], formatTime(com.parameters[2]));
		case 1:
			return command + ": " + Stringizer::tr("Start");
		case 2:
			return command + ": " + Stringizer::tr("Stop");
		default:
			return command + ": " + Stringizer::tr("Unknown");
		}
	}

	QString stringizeChangeGold(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Change Gold") + ": "
			+ (com.parameters[0] ? "-" : "+")
			+ modeValue(com.parameters[1], com.parameters[2]);
	}

	QString stringizeChangeItems(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Change Items") + ": "
			+ (com.parameters[0] ? "-" : "+") + " "
			+ modeValue(com.parameters[3], com.parameters[4])
			+ (com.parameters[1] ? Stringizer::tr("Item") + " " + modeValue(com.parameters[1], com.parameters[2])
								 : Stringizer::itemName(com.parameters[2]));
	}

	QString stringizeChangePartyMembers(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Change Party Members") + ": "
			+ (com.parameters[0] ? Stringizer::tr("Remove") : Stringizer::tr("Add")) + " "
			+ (com.parameters[1] ? Stringizer::tr("Hero") + " " + modeValue(com.parameters[1], com.parameters[2])
								 : Stringizer::heroName(com.parameters[2]));
	}

	QString stringizeChangeExp(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Change Exp") + ": "
			+ heroes(com.parameters[0], com.parameters[1]) + ", "
			+ (com.parameters[2] ? "-" : "+")
			+ modeValue(com.parameters[3], com.parameters[4]);
	}

	QString stringizeChangeLevel(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Change Level") + ": "
			+ heroes(com.parameters[0], com.parameters[1])+ ", "
			+ (com.parameters[2] ? "-" : "+")
			+ modeValue(com.parameters[3], com.parameters[4]);
	}

	QString stringizeChangeParameters(const lcf::rpg::EventCommand& com)
	{
		QString parameter;
		switch (com.parameters[3])
		{
		case 0:
			parameter = Stringizer::tr("Max HP"); break;
		case 1:
			parameter = Stringizer::tr("Max MP"); break;
		case 2:
			parameter = Stringizer::tr("Attack"); break;
		case 3:
			parameter = Stringizer::tr("Defense"); break;
		case 4:
			parameter = Stringizer::tr("Spirit"); break;
		case 5:
			parameter = Stringizer::tr("Agility"); break;
		default:
			parameter = Stringizer::tr("Unknown");
		}

		return Stringizer::tr("Change Parameters") + ": "
			+ heroes(com.parameters[0], com.parameters[1])+ ", "
			+ parameter + " "
			+ (com.parameters[2] ? "-" : "+")
			+ modeValue(com.parameters[4], com.parameters[5]);
	}

	QString stringizeChangeSkills(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Change Skills") + ": "
			+ heroes(com.parameters[0], com.parameters[1])+ ", "
			+ (com.parameters[2] ? Stringizer::tr("Remove") : Stringizer::tr("Add")) + " "
			+ (com.parameters[3] ? modeValue(com.parameters[3], com.parameters[4])
								 : Stringizer::skillName(com.parameters[4]));
	}

	QString stringizeChangeEquipment(const lcf::rpg::EventCommand& com)
	{
		// p2: 0 equip (p3: item or variable, p4: id), 1 unequip (p3: slot)
		QString what;
		if (com.parameters[2] == 0) {
			what = Stringizer::tr("Equip") + " " + (com.parameters[3] ? variable(com.parameters[4]) : Stringizer::itemName(com.parameters[4]));
		} else {
			switch (com.parameters[3]) {
			case 0: what = Stringizer::tr("Weapon"); break;
			case 1: what = Stringizer::tr("Shield"); break;
			case 2: what = Stringizer::tr("Armor"); break;
			case 3: what = Stringizer::tr("Helmet"); break;
			case 4: what = Stringizer::tr("Accessory"); break;
			case 5: what = Stringizer::tr("All"); break;
			default: what = Stringizer::tr("Unknown");
			}
			what = Stringizer::tr("Unequip") + " " + what;
		}
		return Stringizer::tr("Change Equipment") + ": " + heroes(com.parameters[0], com.parameters[1]) + ", " + what;
	}

	QString stringizeChangeHP(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Change HP") + ": "
			+ heroes(com.parameters[0], com.parameters[1])+ ", "
			+ (com.parameters[2] ? "-" : "+")
			+ modeValue(com.parameters[3], com.parameters[4]);
	}

	QString stringizeChangeSP(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Change SP") + ": "
			+ heroes(com.parameters[0], com.parameters[1])+ ", "
			+ (com.parameters[2] ? "-" : "+")
			+ modeValue(com.parameters[3], com.parameters[4]);
	}

	QString stringizeChangeCondition(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Change Condition") + ": "
			+ heroes(com.parameters[0], com.parameters[1])+ ", "
			+ (com.parameters[2] ? Stringizer::tr("Remove") : Stringizer::tr("Add")) + " "
			// Maniac Patch: the condition's mode in p4
			+ valueOr(parameter(com, 4), com.parameters[3], Stringizer::stateName(com.parameters[3]));
	}

	QString stringizeFullHeal(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Full Heal") + ": "
			+ heroes(com.parameters[0], com.parameters[1]);
	}

	QString stringizeSimulatedAttack(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Simulated Attack") + ": "
			+ heroes(com.parameters[0], com.parameters[1]);
	}

	// a hero, or with the Maniac Patch the one in a variable or a pointer
	QString heroOr(int mode, int id)
	{
		return mode ? Stringizer::tr("Hero") + " " + modeValue(mode, id) : Stringizer::heroName(id);
	}

	QString stringizeChangeHeroName(const lcf::rpg::EventCommand& com)
	{
		// Maniac Patch: the modes of the hero and of the name (T[p2]) in p1
		const int modes = parameter(com, 1);
		return Stringizer::tr("Change Hero Name") + ": "
			+ heroOr(modeOf(modes, 0), com.parameters[0]) + " -> "
			+ textOr(modeOf(modes, 1), parameter(com, 2), ToQString(com.string));
	}

	QString stringizeChangeHeroTitle(const lcf::rpg::EventCommand& com)
	{
		const int modes = parameter(com, 1);
		return Stringizer::tr("Change Hero Title") + ": "
			+ heroOr(modeOf(modes, 0), com.parameters[0]) + ", "
			+ textOr(modeOf(modes, 1), parameter(com, 2), ToQString(com.string));
	}

	QString stringizeChangeSpriteAssociation(const lcf::rpg::EventCommand& com)
	{
		// Maniac Patch: the modes of the hero, the file (T[p4]) and the index in p3
		const int modes = parameter(com, 3);
		return Stringizer::tr("Change Sprite Association") + ": "
			+ heroOr(modeOf(modes, 0), com.parameters[0]) + ", "
			+ textOr(modeOf(modes, 1), parameter(com, 4), ToQString(com.string)) + "-"
			+ modeValue(modeOf(modes, 2), com.parameters[1]);
	}

	QString stringizeChangeActorFace(const lcf::rpg::EventCommand& com)
	{
		// Maniac Patch: the modes of the hero, the file (T[p3]) and the index in p2
		const int modes = parameter(com, 2);
		return Stringizer::tr("Change Actor Face") + ": "
			+ heroOr(modeOf(modes, 0), com.parameters[0]) + ", "
			+ textOr(modeOf(modes, 1), parameter(com, 3), ToQString(com.string)) + "-"
			+ modeValue(modeOf(modes, 2), com.parameters[1]);
	}

	QString stringizeChangeVehicleGraphic(const lcf::rpg::EventCommand& com)
	{
		QString vehicle =
			com.parameters[0] == 0 ? Stringizer::tr("Boat") :
			com.parameters[0] == 1 ? Stringizer::tr("Ship") :
			com.parameters[0] == 2 ? Stringizer::tr("Airship") : Stringizer::tr("Unknown");
		return Stringizer::tr("Change Vehicle Graphic") + ": "
			+ vehicle + ", "
			+ ToQString(com.string) + "-"
			+ QString::number(com.parameters[1]);
	}

	QString stringizeChangeSystemBGM(const lcf::rpg::EventCommand& com)
	{
		static const std::vector<const char*> bgm_contexts =
			{
				QT_TRANSLATE_NOOP("Stringizer", "Battle"),
				QT_TRANSLATE_NOOP("Stringizer", "Victory"),
				QT_TRANSLATE_NOOP("Stringizer", "Inn"),
				QT_TRANSLATE_NOOP("Stringizer", "Boat"),
				QT_TRANSLATE_NOOP("Stringizer", "Ship"),
				QT_TRANSLATE_NOOP("Stringizer", "Airship"),
				QT_TRANSLATE_NOOP("Stringizer", "Game Over")
			};

		QString context;
		if (com.parameters[0] < 0 || com.parameters[0] >= static_cast<int>(bgm_contexts.size()))
			context = Stringizer::tr("Unknown");
		else
			context = Stringizer::tr(bgm_contexts[static_cast<size_t>(com.parameters[0])]);
		// Maniac Patch: the file's mode in p5, its string in p6
		return Stringizer::tr("Change System BGM") + ": " + context + ", "
			+ textOr(modeOf(parameter(com, 5), 0), parameter(com, 6), ToQString(com.string));
	}

	QString stringizeChangeSystemSFX(const lcf::rpg::EventCommand& com)
	{
		static const std::vector<const char*> system_sfx =
			{
				QT_TRANSLATE_NOOP("Stringizer", "Cursor"),
				QT_TRANSLATE_NOOP("Stringizer", "Decision"),
				QT_TRANSLATE_NOOP("Stringizer", "Cancel"),
				QT_TRANSLATE_NOOP("Stringizer", "Buzzer"),
				QT_TRANSLATE_NOOP("Stringizer", "Begin Battle"),
				QT_TRANSLATE_NOOP("Stringizer", "Escape"),
				QT_TRANSLATE_NOOP("Stringizer", "Enemy Attacks"),
				QT_TRANSLATE_NOOP("Stringizer", "Enemy Damage"),
				QT_TRANSLATE_NOOP("Stringizer", "Ally Damage"),
				QT_TRANSLATE_NOOP("Stringizer", "Evasion"),
				QT_TRANSLATE_NOOP("Stringizer", "Enemy Defeated"),
				QT_TRANSLATE_NOOP("Stringizer", "Use Item")
			};
		QString sfx;
		if (com.parameters[0] < 0 || com.parameters[0] >= static_cast<int>(system_sfx.size()))
			sfx = Stringizer::tr("Unknown");
		else
			sfx = Stringizer::tr(system_sfx[static_cast<size_t>(com.parameters[0])]);
		// Maniac Patch: the file's mode in p4, its string in p5
		return Stringizer::tr("Change System SFX") + ": " + sfx + ", "
			+ textOr(modeOf(parameter(com, 4), 0), parameter(com, 5), ToQString(com.string));
	}

	QString stringizeChangeSystemGraphics(const lcf::rpg::EventCommand& com)
	{
		// Maniac Patch: the file's mode in p2, its string in p3
		return Stringizer::tr("Change System Graphics") + ": "
			+ textOr(modeOf(parameter(com, 2), 0), parameter(com, 3), ToQString(com.string));
	}

	QString stringizeChangeScreenTransitions(const lcf::rpg::EventCommand& com)
	{
		const QStringList events = {Stringizer::tr("Teleport/Erase"), Stringizer::tr("Teleport/Show"),
			Stringizer::tr("Begin Battle/Erase"), Stringizer::tr("Begin Battle/Show"),
			Stringizer::tr("End Battle/Erase"), Stringizer::tr("End Battle/Show")};
		const int context = com.parameters[0];
		return Stringizer::tr("Change Screen Transitions") + ": "
			+ (context >= 0 && context < events.size() ? events[context] : Stringizer::tr("Unknown")) + ", "
			+ ((context & 1) ? Stringizer::showTransitionName(com.parameters[1])
				: Stringizer::eraseTransitionName(com.parameters[1]));
	}

	QString stringizeEnemyEncounter(const lcf::rpg::EventCommand& com)
	{
		// Maniac Patch: bit 0 of p9, no flash before the battle
		return Stringizer::tr("Enemy Encounter") + ": "
			+ (com.parameters[0] ? Stringizer::tr("Troop") + " " + modeValue(com.parameters[0], com.parameters[1])
								 : Stringizer::troopName(com.parameters[1]))
			+ (parameter(com, 9) & 1 ? " " + Stringizer::tr("(No Flash)") : QString());
	}

	QString stringizeOpenShop(const lcf::rpg::EventCommand& com)
	{
		QString buysell;
		switch (com.parameters[0])
		{
			case 0:
				buysell = Stringizer::tr("Buy") + "/" + Stringizer::tr("Sell");
				break;
			case 1:
				buysell = Stringizer::tr("Buy");
				break;
			case 2:
				buysell = Stringizer::tr("Sell");
		}
		// Maniac Patch: the item IDs of the goods in variables from p3 (mode
		// in nibble 2 of p1), as many as p4 (mode in nibble 3)
		const int modes = parameter(com, 1);
		if (modeOf(modes, 2) != 0) {
			const QString first = modeOf(modes, 2) == 1 ? variable(parameter(com, 3)) : QString("V[%1]").arg(variable(parameter(com, 3)));
			buysell += ", " + Stringizer::tr("Goods") + " " + Stringizer::tr("%1 Variables from %2")
				.arg(valueOr(modeOf(modes, 3), parameter(com, 4), QString::number(parameter(com, 4))), first);
		}
		return Stringizer::tr("Open Shop") + ": " + buysell;
	}

	QString stringizeShowInn(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Show Inn") + ": " + Stringizer::tr("Price") + " " + QString::number(com.parameters[1]);
	}

	QString stringizeEnterHeroName(const lcf::rpg::EventCommand& com)
	{
		// Maniac Patch: the modes of the hero and of the character limit (p4) in p3
		const int modes = parameter(com, 3);
		QString result = Stringizer::tr("Enter Hero Name") + ": " + heroOr(modeOf(modes, 0), com.parameters[0]);
		if (parameter(com, 4) != 0 || modeOf(modes, 4) != 0) {
			result += ", " + Stringizer::tr("Limit") + " " + modeValue(modeOf(modes, 4), parameter(com, 4));
		}
		return result;
	}

	QString stringizeTeleport(const lcf::rpg::EventCommand& com)
	{
		QString result = Stringizer::tr("Teleport") + ": " + map(com.parameters[0])
			+ " (" + QString::number(com.parameters[1]) + "," + QString::number(com.parameters[2]) + ")";
		if (com.parameters.size() > 3) {
			const int facing = com.parameters[3];
			result += ", " + (facing == 0 ? Stringizer::tr("Retain Facing") : Stringizer::direction(facing - 1));
		}
		return result;
	}

	QString stringizeMemorizeLocation(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Memorize Location") + ": "
			+ variable(com.parameters[0]) + ", "
			+ variable(com.parameters[1]) + ", "
			+ variable(com.parameters[2]);
	}

	QString stringizeRecallToLocation(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Recall To Location") + ": "
			+ variable(com.parameters[0]) + ", ("
			+ variable(com.parameters[1]) + ","
			+ variable(com.parameters[2]) + ")";
	}

	// a facing after a move (RPG Maker 2003, the Maniac Patch's for a vehicle)
	QString facingName(int facing)
	{
		return facing <= 0 || facing > 4 ? Stringizer::tr("Retain Facing") : Stringizer::direction(facing - 1);
	}

	QString stringizeSetVehicleLocation(const lcf::rpg::EventCommand& com)
	{
		const QString vehicle = com.parameters[0] == -1 ? Stringizer::tr("Entire Party") :
			com.parameters[0] == 0 ? Stringizer::tr("Boat") :
			com.parameters[0] == 1 ? Stringizer::tr("Ship") :
			com.parameters[0] == 2 ? Stringizer::tr("Airship") : Stringizer::tr("Unknown");
		const bool variables = com.parameters[1] != 0;
		QString result = Stringizer::tr("Set Vehicle Location") + ": " + vehicle + ", "
			+ (variables ? variable(com.parameters[2]) : map(com.parameters[2])) + " ("
			+ valueOrVariable(variables, com.parameters[3]) + ","
			+ valueOrVariable(variables, com.parameters[4]) + ")";
		// Maniac Patch: the facing (p5, 0 retained)
		if (parameter(com, 5) != 0) {
			result += ", " + facingName(parameter(com, 5));
		}
		return result;
	}

	QString stringizeChangeEventLocation(const lcf::rpg::EventCommand& com)
	{
		// the cell's mode in the low byte of p1; Maniac Patch: the event's in its nibble 2
		const int mode = com.parameters[1] & 0xFF;
		const int event_mode = modeOf(com.parameters[1], 2);
		QString result = Stringizer::tr("Change Event Location") + ": "
			+ (event_mode ? Stringizer::tr("Event") + " " + modeValue(event_mode, com.parameters[0]) : characterName(com.parameters[0])) + ", ("
			+ valueOrVariable(mode, com.parameters[2]) + ","
			+ valueOrVariable(mode, com.parameters[3]) + ")";
		if (mode == 0 && com.parameters.size() > 4) {
			result += ", " + facingName(com.parameters[4]);
		}
		return result;
	}

	QString stringizeTradeEventLocations(const lcf::rpg::EventCommand& com)
	{
		// Maniac Patch: the modes of the events in the nibbles of p2
		const int modes = parameter(com, 2);
		auto event = [&](int slot) {
			const int id = com.parameters[slot];
			return modeOf(modes, slot) ? Stringizer::tr("Event") + " " + modeValue(modeOf(modes, slot), id) : characterName(id);
		};
		return Stringizer::tr("Trade Event Locations") + ": " + event(0) + ", " + event(1);
	}

	QString stringizeStoreTerrainID(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Store Terrain ID") + ": "
			+ "(" + modeValue(com.parameters[0], com.parameters[1]) + ","
			+ modeValue(com.parameters[0], com.parameters[2]) + "), "
			+ variable(com.parameters[3]);
	}

	QString stringizeStoreEventID(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Store Event ID") + ": "
			+ "(" + modeValue(com.parameters[0], com.parameters[1]) + ","
			+ modeValue(com.parameters[0], com.parameters[2]) + "), "
			+ variable(com.parameters[3]);
	}

	QString stringizeEraseScreen(const lcf::rpg::EventCommand& com)
	{
		// Maniac Patch: the transition in a variable (its mode in p1)
		return Stringizer::tr("Erase Screen") + ": "
			+ valueOr(parameter(com, 1), com.parameters[0], Stringizer::eraseTransitionName(com.parameters[0]));
	}

	QString stringizeShowScreen(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Show Screen") + ": "
			+ valueOr(parameter(com, 1), com.parameters[0], Stringizer::showTransitionName(com.parameters[0]));
	}

	QString stringizeTintScreen(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Tint Screen") + ": ("
			+ "R" + QString::number(com.parameters[0]) + ","
			+ "G" + QString::number(com.parameters[1]) + ","
			+ "B" + QString::number(com.parameters[2]) + ","
			+ "S" + QString::number(com.parameters[3]) + "), "
			+ tenthSeconds(com.parameters[4]) + " "
			+ (com.parameters[5] ? Stringizer::tr("(Wait)") : "");
	}

	QString stringizeFlashScreen(const lcf::rpg::EventCommand& com)
	{
		if (com.parameters.size() > 6)
		{
			if (com.parameters[6] == 1)
				return Stringizer::tr("Flash Screen") + ": " + Stringizer::tr("Start");
			else if (com.parameters[6] == 2)
				return Stringizer::tr("Flash Screen") + ": " + Stringizer::tr("Stop");
		}

		return Stringizer::tr("Flash Screen") + ": ("
			+ "R" + QString::number(com.parameters[0]) + ","
			+ "G" + QString::number(com.parameters[1]) + ","
			+ "B" + QString::number(com.parameters[2]) + ","
			+ "S" + QString::number(com.parameters[3]) + "), "
			+ tenthSeconds(com.parameters[4]) + " "
			+ (com.parameters[5] ? Stringizer::tr("(Wait)") : "");
	}

	QString stringizeShakeScreen(const lcf::rpg::EventCommand& com)
	{
		if (com.parameters.size() > 4)
		{
			if (com.parameters[4] == 1)
				return Stringizer::tr("Shake Screen") + ": " + Stringizer::tr("Start");
			else if (com.parameters[4] == 2)
				return Stringizer::tr("Shake Screen") + ": " + Stringizer::tr("Stop");
		}

		return Stringizer::tr("Shake Screen") + ": "
			+ Stringizer::tr("Strength") + QString::number(com.parameters[0]) + ", "
			+ Stringizer::tr("Speed") + QString::number(com.parameters[1]) + ", "
			+ tenthSeconds(com.parameters[2]) + " "
			+ (com.parameters[3] ? Stringizer::tr("(Wait)") : "");
	}

	QString stringizePanScreen(const lcf::rpg::EventCommand& com)
	{
		const QString wait = (com.parameters[4] & 1) ? Stringizer::tr("(Wait)") : "";
		// speed 0: instantly (Maniac Patch)
		const QString speed = com.parameters[3] == 0 ? Stringizer::tr("Instantly") : Stringizer::tr("Speed") + " " + QString::number(com.parameters[3]);
		switch (com.parameters[0])
		{
		case 0:
			return Stringizer::tr("Pan Screen") + ": " + Stringizer::tr("Lock Position");
		case 1:
			return Stringizer::tr("Pan Screen") + ": " + Stringizer::tr("Unlock Position");
		case 2:
			return Stringizer::tr("Pan Screen") + ": "
				+ Stringizer::direction(com.parameters[1]) + " "
				+ QString::number(com.parameters[2]) + " " + Stringizer::tr("Tiles")
				+ ", " + speed + " " + wait;
		case 3:
			return Stringizer::tr("Pan Screen") + ": " + Stringizer::tr("Reset Position")
				+ ", " + speed + " " + wait;
		case 4:
		case 5:
		case 6:
		case 7: {
			// Maniac Patch: by pixels, shifted (4, 5) or to a position (6, 7), at a
			// speed (0.001 pixel a frame) or in frames (5, 7); modes in the nibbles of p1
			const int modes = com.parameters[1];
			const int op = com.parameters[0];
			QString result = Stringizer::tr("Pan Screen") + ": "
				+ (op < 6 ? Stringizer::tr("Shift") : Stringizer::tr("Scroll to")) + " ("
				+ modeValue(modeOf(modes, 0), com.parameters[2]) + "," + modeValue(modeOf(modes, 1), com.parameters[3]) + ") px, "
				+ (op == 4 || op == 6 ? Stringizer::tr("Speed") + " " + modeValue(modeOf(modes, 2), parameter(com, 5))
					: modeValue(modeOf(modes, 2), parameter(com, 5)) + " " + Stringizer::tr("frames"));
			if (op >= 6 && (com.parameters[4] & 2)) {
				result += ", " + Stringizer::tr("Centered");
			}
			if (op >= 6 && (com.parameters[4] & 4)) {
				result += ", " + Stringizer::tr("Relative");
			}
			return result + " " + wait;
		}
		case 9:
			return Stringizer::tr("Pan Screen") + ": " + Stringizer::tr("Lock Position") + ", " + Stringizer::tr("Even When Teleporting");
		default:
			return Stringizer::tr("Pan Screen") + ": " + Stringizer::tr("Unknown");
		}
	}

	QString stringizeWeatherEffects(const lcf::rpg::EventCommand& com)
	{
		QString type, strength;
		switch (com.parameters[0])
		{
		case 0:
			type = Stringizer::tr("None"); break;
		case 1:
			type = Stringizer::tr("Rain"); break;
		case 2:
			type = Stringizer::tr("Snow"); break;
		case 3:
			type = Stringizer::tr("Fog"); break;
		case 4:
			type = Stringizer::tr("Sandstorm"); break;
		default:
			type = Stringizer::tr("Unknown"); break;
		}
		switch (com.parameters[1])
		{
		case 0:
			strength = Stringizer::tr("Weak"); break;
		case 1:
			strength = Stringizer::tr("Medium"); break;
		case 2:
			strength = Stringizer::tr("Strong"); break;
		default:
			strength = Stringizer::tr("Unknown"); break;
		}

		return Stringizer::tr("Weather Effects") + ": " + type + ", " + strength;
	}

	// Maniac Patch: the origin (p1 >> 8), the blend mode and the flips (above the bottom transparency)
	QString pictureOptions(int origin, int flags)
	{
		static const char* origins[] = {QT_TRANSLATE_NOOP("Stringizer", "Center"), QT_TRANSLATE_NOOP("Stringizer", "Top Left"),
			QT_TRANSLATE_NOOP("Stringizer", "Bottom Left"), QT_TRANSLATE_NOOP("Stringizer", "Top Right"),
			QT_TRANSLATE_NOOP("Stringizer", "Bottom Right"), QT_TRANSLATE_NOOP("Stringizer", "Top"),
			QT_TRANSLATE_NOOP("Stringizer", "Bottom"), QT_TRANSLATE_NOOP("Stringizer", "Left"), QT_TRANSLATE_NOOP("Stringizer", "Right")};
		static const char* blends[] = {nullptr, QT_TRANSLATE_NOOP("Stringizer", "Multiply"),
			QT_TRANSLATE_NOOP("Stringizer", "Additive"), QT_TRANSLATE_NOOP("Stringizer", "Overlay")};
		QString result;
		if (origin > 0) {
			result += ", " + Stringizer::tr("Origin") + " " + (origin <= 8 ? Stringizer::tr(origins[origin]) : QString::number(origin));
		}
		if (flags & 3) {
			result += ", " + Stringizer::tr(blends[flags & 3]);
		}
		if (flags & 16) {
			result += ", " + Stringizer::tr("Flipped Horizontally");
		}
		if (flags & 32) {
			result += ", " + Stringizer::tr("Flipped Vertically");
		}
		return result;
	}

	QString pictureEffect(int effect, int power)
	{
		const QString name = effect == 0 ? Stringizer::tr("None") : effect == 1 ? Stringizer::tr("Rotation")
			: effect == 2 ? Stringizer::tr("Waver") : effect == 3 ? Stringizer::tr("Fixed Angle") : Stringizer::tr("Unknown");
		return effect ? name + " " + QString::number(power) : name;
	}

	QString stringizeShowPicture(const lcf::rpg::EventCommand& com)
	{
		auto p = [&com](size_t index, int fallback = 0) {
			return index < com.parameters.size() ? com.parameters[index] : fallback;
		};
		// Maniac Patch: the modes of the id (p17) and of the magnification (p20)
		QString result = Stringizer::tr("Show Picture") + ": " + modeValue(modeOf(p(17), 0), p(0));
		result += ", " + ToQString(com.string);
		// RPG Maker 2003 1.12: its last p18 characters, the value of the variable p19
		if (p(19) != 0) {
			result += " " + Stringizer::tr("(last %n characters: %1)", nullptr, p(18)).arg(variable(p(19)));
		}
		result += ", (" + modeValue(p(1) & 0xff, p(2)) + ","
			+ modeValue(p(1) & 0xff, p(3)) + "), "
			+ Stringizer::tr("Magnification") + " " + modeValue(modeOf(p(20), 0), p(5, 100)) + "%, "
			+ Stringizer::tr("Transparency") + " " + QString::number(p(6)) + "/"
			+ QString::number(p(14, p(6)) & 0xff) + "%, "
			+ Stringizer::tr("Color") + QStringLiteral(" (R%1,G%2,B%3,S%4)").arg(p(8, 100)).arg(p(9, 100)).arg(p(10, 100)).arg(p(11, 100));
		result += ", " + pictureEffect(p(12), p(13));
		if (p(4) > 0) {
			result += ", " + Stringizer::tr("Picture Scrolls with Map");
		}
		result += ", " + (p(7) > 0 ? Stringizer::tr("Transparent Color") : Stringizer::tr("No Transparent Color"));
		return result + pictureOptions(p(1) >> 8, p(14) >> 8);
	}

	QString stringizeMovePicture(const lcf::rpg::EventCommand& com)
	{
		auto p = [&com](size_t index, int fallback = 0) {
			return index < com.parameters.size() ? com.parameters[index] : fallback;
		};
		// Maniac Patch: the modes of the id (p17 low byte), the duration (p17) and the magnification (p20)
		QString result = Stringizer::tr("Move Picture") + ": " + modeValue(p(17) & 0xff, p(0));
		result += ", (" + modeValue(p(1) & 0xff, p(2)) + ","
			+ modeValue(p(1) & 0xff, p(3)) + "), "
			+ Stringizer::tr("Magnification") + " " + modeValue(modeOf(p(20), 0), p(5, 100)) + "%, "
			+ Stringizer::tr("Transparency") + " " + QString::number(p(6)) + "/"
			+ QString::number(p(16, p(6)) & 0xff) + "%, "
			+ Stringizer::tr("Color") + QStringLiteral(" (R%1,G%2,B%3,S%4)").arg(p(8, 100)).arg(p(9, 100)).arg(p(10, 100)).arg(p(11, 100));
		result += ", " + pictureEffect(p(12), p(13));
		// Maniac Patch: a negative time is in frames
		result += ", " + (modeOf(p(17), 2) ? modeValue(modeOf(p(17), 2), p(14)) + "/10s"
			: p(14) < 0 ? Stringizer::tr("%1 frames").arg(-p(14)) : tenthSeconds(p(14)));
		if (p(15) & 1) {
			result += " " + Stringizer::tr("(Wait)");
		}
		return result + pictureOptions(p(1) >> 8, p(16) >> 8);
	}

	QString stringizeErasePicture(const lcf::rpg::EventCommand& com)
	{
		const int kind = com.parameters.size() > 1 ? com.parameters[1] : 0;
		QString result = Stringizer::tr("Erase Picture") + ": ";
		if (kind == 5) {
			return result + Stringizer::tr("All Pictures");
		}
		const bool variables = kind == 1 || kind == 3 || kind == 4;
		result += valueOrVariable(variables, com.parameters[0]);
		if ((kind == 2 || kind == 3) && com.parameters.size() > 2) {
			result += " ~ " + valueOrVariable(variables, com.parameters[2]);
		}
		if (kind == 4) {
			result += " " + Stringizer::tr("(Indirect)");
		}
		return result;
	}

	QString stringizeShowBattleAnimation(const lcf::rpg::EventCommand& com)
	{
		// Maniac Patch: where it is shown in p3 (2 a picture, 3 a position,
		// 4 the one in two variables), the modes of the values in p4
		const int modes = parameter(com, 4);
		const int target = parameter(com, 1);
		QString where;
		switch (parameter(com, 3)) {
			case 0:
			case 1:
				where = modeOf(modes, 1) ? Stringizer::tr("Event") + " " + valueOr(modeOf(modes, 1), target, {}) : characterName(target);
				break;
			case 2:
				where = Stringizer::tr("Picture") + " " + valueOr(modeOf(modes, 1), target, QString::number(target));
				break;
			case 3:
				where = QString("(%1, %2)").arg(modeValue(modeOf(modes, 3), parameter(com, 6)), modeValue(modeOf(modes, 4), parameter(com, 7)));
				break;
			case 4:
				where = QString("(%1, %2)").arg(modeValue(modeOf(modes, 3) + 1, parameter(com, 6)), modeValue(modeOf(modes, 4) + 1, parameter(com, 7)));
				break;
			default:
				where = Stringizer::tr("Unknown");
		}
		QString result = Stringizer::tr("Show Battle Animation") + ": "
			+ valueOr(modeOf(modes, 0), com.parameters[0], Stringizer::animationName(com.parameters[0])) + ", " + where;
		if (parameter(com, 2) & 1) {
			result += " " + Stringizer::tr("(Wait)");
		}
		if (parameter(com, 3) == 1) {
			result += ", " + Stringizer::tr("Global Scope");
		}
		return result;
	}

	QString stringizePlayerVisibility(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Player Visibility") + ": "
			+ (com.parameters[0] ? Stringizer::tr("Opaque") : Stringizer::tr("Transparent"));
	}

	QString stringizeFlashSprite(const lcf::rpg::EventCommand& com)
	{
		// Maniac Patch: the modes of the event and of the colors in p7
		const int modes = parameter(com, 7);
		QString result = Stringizer::tr("Flash Sprite") + ": "
			+ (modeOf(modes, 0) ? Stringizer::tr("Event") + " " + modeValue(modeOf(modes, 0), com.parameters[0]) : characterName(com.parameters[0]))
			+ QStringLiteral(", (R%1,G%2,B%3)").arg(modeValue(modeOf(modes, 1), com.parameters[1]), modeValue(modeOf(modes, 2), com.parameters[2]),
				modeValue(modeOf(modes, 3), com.parameters[3]))
			+ ", " + Stringizer::tr("Strength") + " " + modeValue(modeOf(modes, 4), com.parameters[4])
			+ ", " + tenthSeconds(com.parameters[5]);
		if (com.parameters.size() > 6 && com.parameters[6] > 0) {
			result += " " + Stringizer::tr("(Wait)");
		}
		return result;
	}

	QString stringizeMoveEvent(const lcf::rpg::EventCommand& com)
	{
		// decoded like the Move Event window: a move can take several
		// parameters (a graphic name, a switch...)
		const auto move = MoveRouteCodec::decode(com, core().project()->encoding().toStdString());
		const auto& moves = move.route.move_commands;
		QString movements;
		for (size_t i = 0; i < 4 && i < moves.size(); ++i)
			movements.append(", ").append(Stringizer::moveCommand(moves[i]));
		if (moves.size() > 4)
			movements.append("...");
		// Maniac Patch: the event in a variable or a pointer (nibble 2 of p2)
		const int mode = modeOf(parameter(com, 2), 2);
		return Stringizer::tr("Move Event") + ": "
			+ (mode ? Stringizer::tr("Event") + " " + modeValue(mode, move.target) : characterName(move.target)) + movements;
	}

	QString stringizeWait(const lcf::rpg::EventCommand& com)
	{
		// p1: 1 until a key is pressed; Maniac Patch: 256 frames, the time's mode in p2
		const int kind = parameter(com, 1);
		if (kind == 1) {
			return Stringizer::tr("Wait") + ": " + Stringizer::tr("Until Key Pressed");
		}
		const int mode = parameter(com, 2);
		if (kind == 256) {
			return Stringizer::tr("Wait") + ": " + (mode ? modeValue(mode, com.parameters[0]) + " " + Stringizer::tr("frames")
				: Stringizer::tr("%1 frames").arg(com.parameters[0]));
		}
		return Stringizer::tr("Wait") + ": " + (mode ? modeValue(mode, com.parameters[0]) + "/10s" : tenthSeconds(com.parameters[0])) + " ";
	}

	// Maniac Patch: the settings of a music or a sound given by variables
	// (their modes in the nibbles of modes after the file's)
	QString audioSettings(const lcf::rpg::EventCommand& com, int modes, std::initializer_list<std::pair<int, const char*>> settings)
	{
		QStringList shown;
		int slot = 1;
		for (const auto& [index, name] : settings) {
			if (modeOf(modes, slot)) {
				shown << Stringizer::tr(name) + " " + modeValue(modeOf(modes, slot), parameter(com, index));
			}
			++slot;
		}
		return shown.isEmpty() ? QString() : " (" + shown.join(", ") + ")";
	}

	QString stringizePlayBGM(const lcf::rpg::EventCommand& com)
	{
		// Maniac Patch: modes in p4, the file's string in p5
		const int modes = parameter(com, 4);
		return Stringizer::tr("Play BGM") + ": " + textOr(modeOf(modes, 0), parameter(com, 5), ToQString(com.string))
			+ audioSettings(com, modes, {{0, QT_TRANSLATE_NOOP("Stringizer", "Fade-in")}, {1, QT_TRANSLATE_NOOP("Stringizer", "Volume")},
				{2, QT_TRANSLATE_NOOP("Stringizer", "Tempo")}, {3, QT_TRANSLATE_NOOP("Stringizer", "Balance")}});
	}

	QString stringizeFadeOutBGM(const lcf::rpg::EventCommand& com)
	{
		// Maniac Patch: the time in a variable (its mode in p1)
		return Stringizer::tr("Fade Out BGM") + ": "
			+ valueOr(parameter(com, 1), com.parameters[0], QString::number(com.parameters[0] / 1000) + "s");
	}

	QString stringizePlaySound(const lcf::rpg::EventCommand& com)
	{
		// Maniac Patch: modes in p3, the file's string in p4
		const int modes = parameter(com, 3);
		return Stringizer::tr("Play Sound") + ": " + textOr(modeOf(modes, 0), parameter(com, 4), ToQString(com.string))
			+ audioSettings(com, modes, {{0, QT_TRANSLATE_NOOP("Stringizer", "Volume")}, {1, QT_TRANSLATE_NOOP("Stringizer", "Tempo")},
				{2, QT_TRANSLATE_NOOP("Stringizer", "Balance")}});
	}

	QString stringizePlayMovie(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Play Movie") + ": " + ToQString(com.string);
	}

	QString stringizeKeyInputProc(const lcf::rpg::EventCommand& com)
	{
		const auto parameter = [&](size_t index) { return index < com.parameters.size() ? com.parameters[index] : 0; };
		// the layout of the parameters is the engine's (Player::IsRPG2k)
		const bool rpg2003 = GameSetup::instance().rpg2k3();
		const bool modern2000 = com.parameters.size() == 10 || (!rpg2003 && com.parameters.size() >= 6);
		const bool modern2003 = rpg2003 && com.parameters.size() > 10;
		QStringList keys;
		const QStringList arrows{Stringizer::tr("Down"), Stringizer::tr("Left"), Stringizer::tr("Right"), Stringizer::tr("Up")};
		for (int i = 0; i < 4; ++i) {
			const int index = modern2003 ? i + 10 : modern2000 ? i + 6 : 2;
			// down and up: in bit 0 in the newer layout of RPG Maker 2003
			if (modern2003 && (i == 0 || i == 3) ? (parameter(index) & 1) : parameter(index) != 0) {
				keys << arrows[i];
			}
		}
		// RPG Maker 2003 packs keys in bit 0, bit 1 is the Maniac Patch's mouse
		const int key_bit = rpg2003 ? 1 : ~0;
		if (parameter(3) & key_bit) { keys << Stringizer::tr("Decision"); }
		if (parameter(4) & key_bit) { keys << Stringizer::tr("Cancel"); }
		if ((modern2003 && (parameter(9) & key_bit)) || (modern2000 && parameter(5) != 0)) { keys << Stringizer::tr("Shift"); }
		if (rpg2003 && !modern2000 && parameter(5) != 0) { keys << Stringizer::tr("Number keys"); }
		if (rpg2003 && !modern2000 && parameter(6) != 0) { keys << Stringizer::tr("Operator keys"); }
		// Maniac Patch: the mouse in bit 1 (the wheel and the middle button in the newer layout)
		if (rpg2003 && (parameter(3) & 2)) { keys << Stringizer::tr("Left Click"); }
		if (rpg2003 && (parameter(4) & 2)) { keys << Stringizer::tr("Right Click"); }
		if (modern2003 && (parameter(9) & 2)) { keys << Stringizer::tr("Middle Click"); }
		if (modern2003 && (parameter(10) & 2)) { keys << Stringizer::tr("Wheel Down"); }
		if (modern2003 && (parameter(13) & 2)) { keys << Stringizer::tr("Wheel Up"); }
		QString result = Stringizer::tr("Key Input Proc") + ": " + variable(parameter(0))
			+ ", " + (parameter(1) ? Stringizer::tr("Wait for key") : Stringizer::tr("Read current key"))
			+ ", " + Stringizer::tr("Keys: %1").arg(keys.join(", "));
		if (rpg2003 && !modern2000 && parameter(8) != 0) {
			result += ", " + Stringizer::tr("Elapsed time in %1").arg(variable(parameter(7)));
		}
		return result;
	}

	QString stringizeChangeMapTileset(const lcf::rpg::EventCommand& com)
	{
		// a variable (also in other engines: bit 0), a pointer (Maniac Patch)
		if (const int mode = modeOf(parameter(com, 1), 0)) {
			return Stringizer::tr("Change Map Tileset") + ": " + modeValue(mode, com.parameters[0]);
		}
		const int id = com.parameters[0];
		const auto& chipsets = database().chipsets;
		const auto found = std::find_if(chipsets.begin(), chipsets.end(), [id](const auto& chipset) { return chipset.ID == id; });
		return Stringizer::tr("Change Map Tileset") + ": " + QString::number(id)
			+ (found == chipsets.end() ? QString() : ": " + ToQString(found->name));
	}

	QString stringizeChangePBG(const lcf::rpg::EventCommand& com)
	{
		// Maniac Patch: the modes of the name (nibble 0, its string in p7) and of the speeds (nibbles 4 and 6) in p6
		const int modes = parameter(com, 6);
		QString result = Stringizer::tr("Change PBG") + ": " + textOr(modeOf(modes, 0), parameter(com, 7), ToQString(com.string));
		if (com.parameters[0]) {
			result += ", " + Stringizer::tr("Horz Scroll");
			if (com.parameters[2]) {
				result += ", " + Stringizer::tr("Horizontal Autoscroll") + " " + modeValue(modeOf(modes, 4), com.parameters[3]);
			}
		}
		if (com.parameters[1]) {
			result += ", " + Stringizer::tr("Vert Scroll");
			if (com.parameters[4]) {
				result += ", " + Stringizer::tr("Vertical Autoscroll") + " " + modeValue(modeOf(modes, 6), com.parameters[5]);
			}
		}
		return result;
	}

	QString stringizeChangeEncounterSteps(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Change Encounter Steps") + ": " + QString::number(com.parameters[0]);
	}

	QString stringizeTileSubstitution(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Tile Substitution") + ": "
			+ (com.parameters[0] ? Stringizer::tr("Upper Layer") : Stringizer::tr("Lower Layer")) + ", "
			+ QString::number(com.parameters[1]) + " -> "
			+ QString::number(com.parameters[2]);
	}

	QString stringizeTeleportTargets(const lcf::rpg::EventCommand& com)
	{
		if (com.parameters[0]) {
			return Stringizer::tr("Teleport Targets") + ": " + Stringizer::tr("Remove") + " " + map(com.parameters[1]);
		}
		QString result = Stringizer::tr("Teleport Targets") + ": " + Stringizer::tr("Add") + " " + map(com.parameters[1])
			+ " (" + QString::number(com.parameters[2]) + "," + QString::number(com.parameters[3]) + ")";
		if (com.parameters[4]) {
			result += ", " + Stringizer::tr("Switch %1 ON").arg(com.parameters[5]);
		}
		return result;
	}

	QString stringizeChangeTeleportAccess(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Change Teleport Access") + ": "
			+ (com.parameters[0] ? Stringizer::tr("Allow") : Stringizer::tr("Forbid"));
	}

	QString stringizeEscapeTarget(const lcf::rpg::EventCommand& com)
	{
		QString result = Stringizer::tr("Escape Target") + ": " + map(com.parameters[0])
			+ " (" + QString::number(com.parameters[1]) + "," + QString::number(com.parameters[2]) + ")";
		if (com.parameters[3]) {
			result += ", " + Stringizer::tr("Switch %1 ON").arg(com.parameters[4]);
		}
		return result;
	}

	QString stringizeChangeEscapeAccess(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Change Escape Access") + ": "
			+ (com.parameters[0] ? Stringizer::tr("Allow") : Stringizer::tr("Forbid"));
	}

	QString stringizeChangeSaveAccess(const lcf::rpg::EventCommand& com)
	{
		if (com.parameters[0] == -1) {
			// Maniac Patch: Control System Functions, those forbidden in the bits of p1
			static const std::pair<int, const char*> functions[] = {
				{0, QT_TRANSLATE_NOOP("Stringizer", "Save Menu")}, {2, QT_TRANSLATE_NOOP("Stringizer", "Party Menu")},
				{3, QT_TRANSLATE_NOOP("Stringizer", "Screen Mode")}, {4, QT_TRANSLATE_NOOP("Stringizer", "Media Options")},
				{5, QT_TRANSLATE_NOOP("Stringizer", "Debug Menu")}, {7, QT_TRANSLATE_NOOP("Stringizer", "Reset")}};
			QStringList forbidden;
			for (const auto& [bit, name] : functions) {
				if (parameter(com, 1) & (1 << bit)) {
					forbidden << Stringizer::tr(name);
				}
			}
			return Stringizer::tr("Control System Functions") + ": "
				+ (forbidden.isEmpty() ? Stringizer::tr("Allow All") : Stringizer::tr("Forbid") + " " + forbidden.join(", "));
		}
		return Stringizer::tr("Change Save Access") + ": "
			+ (com.parameters[0] ? Stringizer::tr("Allow") : Stringizer::tr("Forbid"));
	}

	QString stringizeChangeMainMenuAccess(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Change Main Menu Access") + ": "
			+ (com.parameters[0] ? Stringizer::tr("Allow") : Stringizer::tr("Forbid"));
	}

	QString stringizeConditionalBranch(const lcf::rpg::EventCommand& com)
	{
		QString condition;
		switch(com.parameters[0]) {
		case 0: // Switch
			condition = QString("S[%1:%2]").arg(Stringizer::idNumber(com.parameters[1]))
										   .arg(Stringizer::switchName(com.parameters[1])) + " "
				+ (com.parameters[2] == 0 ? Stringizer::tr("ON") : Stringizer::tr("OFF"));
			break;
		case 1: // Variable
			condition = variable(com.parameters[1], true) + " ";
			switch (com.parameters[4]) {
			case 0:
				condition += "=="; break;
			case 1:
				condition += ">="; break;
			case 2:
				condition += "<="; break;
			case 3:
				condition += ">"; break;
			case 4:
				condition += "<"; break;
			case 5:
				condition += "!="; break;
			default:
				condition += "?";
			}
			condition += " ";
			condition += modeValue(com.parameters[2], com.parameters[3]);
			break;
		case 2: // Timer 1
			condition = Stringizer::tr("Timer") + "1 "
				+ (com.parameters[2] ? "<=" : ">=") + " "
				+ formatTime(com.parameters[1]);
			break;
		case 3: // Gold
			condition = Stringizer::tr("Money") + " "
				+ (com.parameters[2] ? "<=" : ">=") + " "
				+ QString::number(com.parameters[1]);
			break;
		case 4: // Item, its id from a variable with Maniac Patch (p3)
			condition = (parameter(com, 3) ? Stringizer::tr("Item") + " " + modeValue(parameter(com, 3), com.parameters[1])
					: Stringizer::itemName(com.parameters[1])) + " "
				+ (com.parameters[2] ? Stringizer::tr("Not Possessed") : Stringizer::tr("Possessed"));
			break;
		case 5: // Hero, its id from a variable with Maniac Patch (p4)
			condition = (parameter(com, 4) ? Stringizer::tr("Hero") + " " + modeValue(parameter(com, 4), com.parameters[1])
				: Stringizer::heroName(com.parameters[1])) + ", ";
			switch (com.parameters[2])
			{
				case 0: // Is actor in party
					condition += Stringizer::tr("In the Party");
					break;
				case 1: // Name
					condition += Stringizer::tr("Name is %1").arg(ToQString(com.string));
					break;
				case 2: // Higher or equal level
					condition += Stringizer::tr("Level at least %1").arg(QString::number(com.parameters[3]));
					break;
				case 3: // Higher or equal HP
					condition += Stringizer::tr("HP over %1").arg(QString::number(com.parameters[3]));
					break;
				case 4: // Is skill learned
					condition += Stringizer::tr("Can use %1").arg(Stringizer::skillName(com.parameters[3]));
					break;
				case 5: // Equipped object
					condition += Stringizer::tr("%1 is Equipped").arg(Stringizer::itemName(com.parameters[3]));
					break;
				case 6: // Has state
					condition += Stringizer::tr("with Condition %1").arg(Stringizer::conditionName(com.parameters[3]));
					break;
				default:
					condition += Stringizer::tr("Unknown");
			}
			break;
		case 6: { // Orientation of char; Maniac Patch: id from a variable (p3), existence (p4)
			const QString name = parameter(com, 3) ? Stringizer::tr("Event") + " " + modeValue(parameter(com, 3), com.parameters[1])
				: characterName(com.parameters[1]);
			condition = parameter(com, 4) == 1 ? Stringizer::tr("%1 Exists").arg(name)
				: name + " " + Stringizer::tr("Facing %1").arg(Stringizer::direction(com.parameters[2]));
			break;
		}
		case 7: // Vehicle in use
			condition = Stringizer::tr("Vehicle") + " "
				+ (com.parameters[1] == 0 ? Stringizer::tr("Boat") :
					 com.parameters[1] == 1 ? Stringizer::tr("Ship") :
					 com.parameters[1] == 2 ? Stringizer::tr("Airship") : Stringizer::tr("Unknown"));
			break;
		case 8: // Key decision initiated this event
			condition = Stringizer::tr("Event Started with Decision Key");
			break;
		case 9: // BGM looped at least once
			condition = Stringizer::tr("BGM has Played Through Once");
			break;
		case 10: // Timer 2
			condition = Stringizer::tr("Timer") + "2 "
				+ (com.parameters[2] ? "<=" : ">=") + " "
				+ formatTime(com.parameters[1]);
			break;
		case 11: // RPG Maker 2003 v1.11
			switch (com.parameters[1]) {
			case 0:
				condition = Stringizer::tr("A Save File Exists"); break;
			case 1:
				condition = Stringizer::tr("Test Play"); break;
			case 2:
				condition = Stringizer::tr("ATB Wait Mode"); break;
			case 3:
				condition = Stringizer::tr("Fullscreen"); break;
			default:
				condition = Stringizer::tr("Unknown");
			}
			break;
		case 12: // Maniac Patch: other
			switch (com.parameters[1]) {
			case 0:
				condition = Stringizer::tr("A Save Was Loaded"); break;
			case 1:
				condition = Stringizer::tr("Joypad Used"); break;
			case 2:
				condition = Stringizer::tr("Window Has Focus"); break;
			case 3:
				condition = Stringizer::tr("Files Can Be Written"); break;
			default:
				condition = Stringizer::tr("Unknown");
			}
			break;
		case 13: // Maniac Patch: switch of a variable
			condition = QString("S[%1]").arg(variable(com.parameters[1])) + " "
				+ (com.parameters[2] == 0 ? Stringizer::tr("ON") : Stringizer::tr("OFF"));
			break;
		case 14: // Maniac Patch: variable of a variable
			condition = QString("V[%1]").arg(variable(com.parameters[1])) + " " + comparison(com.parameters[4])
				+ " " + modeValue(com.parameters[2], com.parameters[3]);
			break;
		case 15: { // Maniac Patch: strings, T[x] or T[V[x]] against a text, T[x] or T[V[x]]
			auto string = [](int mode, int id) {
				return mode == 0 ? QString("T[%1]").arg(Stringizer::idNumber(id)) : mode == 1 ? QString("T[%1]").arg(variable(id)) : "?";
			};
			const int modes = com.parameters[1];
			const int right = (modes >> 4) & 15;
			static const char* operators[] = {"==", "!=", QT_TRANSLATE_NOOP("Stringizer", "contains"),
				QT_TRANSLATE_NOOP("Stringizer", "does not contain")};
			condition = string(modes & 15, com.parameters[2]) + " " + Stringizer::tr(operators[com.parameters[4] & 3]) + " "
				+ (right == 0 ? "\"" + ToQString(com.string) + "\"" : string(right - 1, com.parameters[3]))
				+ ((com.parameters[4] >> 8) & 1 ? " " + Stringizer::tr("(Ignore Case)") : QString());
			break;
		}
		case 16: // Maniac Patch: expression, after the "else" flag
			condition = expression(com, 6, com.parameters.size());
			break;
		default:
			return Stringizer::tr("Unknown");
		}
		return Stringizer::tr("Branch if") + " " + condition;
	}

	QString stringizeLabel(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Label") + ": " + QString::number(com.parameters[0]);
	}

	QString stringizeJumpToLabel(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Jump To Label") + ": " + QString::number(com.parameters[0]);
	}

	QString stringizeCallEvent(const lcf::rpg::EventCommand& com)
	{
		QString event;
		switch (com.parameters[0])
		{
		case 0:
			event = Stringizer::commonEventName(com.parameters[1]);
			break;
		case 1:
			event = characterName(com.parameters[1]) + "["
				+ QString::number(com.parameters[2]) + "]";
			break;
		case 2:
			event = "V[" + QString::number(com.parameters[1]) + "]"
				+ "[V[" + QString::number(com.parameters[2]) + "]]";
			break;
		case 3:
		case 4:
			// Maniac Patch: a common event in a variable, or a pointer
			event = Stringizer::tr("Common Event") + " " + modeValue(com.parameters[0] - 2, com.parameters[1]);
			break;
		case 5:
		case 6:
		case 7:
			// Maniac Patch: a common event by its name: the string of the
			// command, a string variable, or one from a variable
			event = Stringizer::tr("Common Event") + " "
				+ textOr(com.parameters[0] - 5, parameter(com, 1), "\"" + ToQString(com.string) + "\"");
			break;
		default:
			event = Stringizer::tr("Unknown");
			break;
		}
		// Maniac Patch: an offset added to the ID, its mode in p3
		const int offset = parameter(com, 4);
		const int offsetMode = parameter(com, 3);
		if (offset != 0 || offsetMode != 0) {
			const QString added = valueOr(offsetMode, offset, QString::number(offset));
			event += (offsetMode == 0 && offset < 0 ? " - " + QString::number(-offset) : " + " + added);
		}

		return Stringizer::tr("Call Event") + ": " + event;
	}

	// Maniac Patch: the loops (p0) and their values: the modes in the
	// nibbles of p1, the comparison above them, the index in p4
	QString stringizeLoop(const lcf::rpg::EventCommand& com)
	{
		const int modes = parameter(com, 1);
		// a number, V[x], V[V[x]], S[x] or S[V[x]] (a switch reads 1 when on)
		const QString first = modeValue(modeOf(modes, 0), parameter(com, 2));
		const QString second = modeValue(modeOf(modes, 1), parameter(com, 3));
		QString loop;
		switch (parameter(com, 0))
		{
		case 0:
			return Stringizer::tr("Loop");
		case 1:
			loop = Stringizer::tr("%1 Times").arg(first);
			break;
		case 2:
			loop = Stringizer::tr("Count Up") + " " + first + ".." + second;
			break;
		case 3:
			loop = Stringizer::tr("Count Down") + " " + first + ".." + second;
			break;
		case 4:
			loop = Stringizer::tr("While") + " " + first + " " + comparison(modeOf(modes, 2)) + " " + second;
			break;
		case 5:
			loop = Stringizer::tr("Do While") + " " + first + " " + comparison(modeOf(modes, 2)) + " " + second;
			break;
		case 6: {
			// the values from p5, their modes 4 by word in the words from p2
			QStringList values;
			const int count = parameter(com, 3);
			int words = 0;
			for (int i = 0; i < count && i < 64; ++i) {
				if (i % 4 == 0) {
					words = parameter(com, static_cast<size_t>(parameter(com, 2) + i));
				}
				values << modeValue(modeOf(words, i % 4), parameter(com, static_cast<size_t>(5 + i)));
			}
			loop = Stringizer::tr("For Each") + " [" + values.join(", ") + "]";
			break;
		}
		case 7:
			loop = Stringizer::tr("For Each") + " " + Stringizer::tr("%1 Variables from %2").arg(second, variable(parameter(com, 2)));
			break;
		case 8:
			loop = Stringizer::tr("For Each") + " " + Stringizer::tr("Map Event");
			break;
		default:
			loop = Stringizer::tr("Unknown");
			break;
		}
		if (parameter(com, 4) > 0) {
			loop += ", " + Stringizer::tr("Index in %1").arg(variable(parameter(com, 4)));
		}
		return Stringizer::tr("Loop") + ": " + loop;
	}

	// Maniac Patch: Continue, and the loops around it left (p1)
	QString stringizeBreakLoop(const lcf::rpg::EventCommand& com)
	{
		QString text = parameter(com, 0) == 1 ? Stringizer::tr("Continue Loop") : Stringizer::tr("Break Loop");
		if (parameter(com, 1) > 0) {
			text += ": " + Stringizer::tr("Level %1").arg(parameter(com, 1) + 1);
		}
		return text;
	}

	// Maniac Patch: the self values of the event reset (bits of p0)
	QString stringizeEndEventProcessing(const lcf::rpg::EventCommand& com)
	{
		const int reset = parameter(com, 0);
		QStringList values;
		if (reset & 1) values << Stringizer::tr("Self Variables");
		if (reset & 2) values << Stringizer::tr("Self Strings");
		if (reset & 4) values << Stringizer::tr("Self Switches");
		return Stringizer::tr("End Event Processing")
			+ (values.isEmpty() ? QString() : ": " + Stringizer::tr("Reset") + " " + values.join(", "));
	}

	QString stringizeEraseEvent(const lcf::rpg::EventCommand& com)
	{
		// Maniac Patch: the event in p2 (0: this one), its mode in nibble 1 of
		// p0; brought back (p1)
		if (com.parameters.size() < 3) {
			return Stringizer::tr("Erase Event");
		}
		const int mode = modeOf(com.parameters[0], 1);
		const int id = com.parameters[2];
		const QString event = mode ? Stringizer::tr("Event") + " " + modeValue(mode, id)
			: id == 0 ? Stringizer::tr("This Event") : characterName(id);
		return (com.parameters[1] ? Stringizer::tr("Bring Back Event") : Stringizer::tr("Erase Event")) + ": " + event;
	}

	QString stringizeOpenSaveMenu(const lcf::rpg::EventCommand& com)
	{
		// Maniac Patch: Call System Functions (p0, its option in p1)
		static const char* functions[] = {QT_TRANSLATE_NOOP("Stringizer", "Save Menu"), QT_TRANSLATE_NOOP("Stringizer", "Load Menu"),
			QT_TRANSLATE_NOOP("Stringizer", "Party Menu"), QT_TRANSLATE_NOOP("Stringizer", "Screen Mode"),
			QT_TRANSLATE_NOOP("Stringizer", "Media Options"), QT_TRANSLATE_NOOP("Stringizer", "Debug Menu"),
			QT_TRANSLATE_NOOP("Stringizer", "License"), QT_TRANSLATE_NOOP("Stringizer", "Reset")};
		const int function = parameter(com, 0);
		if (function <= 0) {
			return Stringizer::tr("Open Save Menu");
		}
		QString result = Stringizer::tr("Call System Functions") + ": "
			+ (function < 8 ? Stringizer::tr(functions[function]) : QString::number(function));
		if (function == 3) {
			const int mode = parameter(com, 1);
			result += ", " + (mode == 1 ? Stringizer::tr("Window") : mode == 2 ? Stringizer::tr("Full Screen") : Stringizer::tr("Toggle"));
		} else if (function == 5 && parameter(com, 1)) {
			result += ", " + Stringizer::tr("Paused");
		}
		return result;
	}

	QString stringizeComment(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Comment") + ": " + ToQString(com.string);
	}

	// a monster of the troop (from 0), with the Maniac Patch from a variable or a pointer
	QString monster(int mode, int index)
	{
		return Stringizer::tr("Monster %1").arg(valueOr(mode, index, QString::number(index + 1)));
	}

	QString stringizeChangeMonsterHP(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Change Monster HP") + ": " + monster(parameter(com, 5), com.parameters[0])
			+ ", " + monsterAmount(com)
			+ (com.parameters.size() > 4 && com.parameters[4] ? " " + Stringizer::tr("(Can Kill)") : QString());
	}

	QString stringizeChangeMonsterMP(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Change Monster MP") + ": " + monster(parameter(com, 5), com.parameters[0])
			+ ", " + monsterAmount(com);
	}

	QString stringizeChangeMonsterCondition(const lcf::rpg::EventCommand& com)
	{
		const int modes = parameter(com, 3);
		return Stringizer::tr("Change Monster Condition") + ": " + monster(modeOf(modes, 0), com.parameters[0])
			+ ", " + (com.parameters[1] ? Stringizer::tr("Remove") : Stringizer::tr("Add")) + " "
			+ valueOr(modeOf(modes, 1), com.parameters[2], Stringizer::stateName(com.parameters[2]));
	}

	QString stringizeShowHiddenMonster(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Show Hidden Monster") + ": " + monster(parameter(com, 1), com.parameters[0]);
	}

	QString stringizeChangeBattleBG(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Change Battle BG") + ": " + ToQString(com.string);
	}

	QString stringizeShowBattleAnimation_B(const lcf::rpg::EventCommand& com)
	{
		// p1: -1 all, else a monster (from 0), or a hero ID when p3 (the
		// side, RPG Maker 2003: read from 4 parameters on, as it does) is set.
		// Maniac Patch: the modes of the animation and the target in p5
		const bool party = com.parameters.size() > 3 && com.parameters[3] != 0;
		const int target = com.parameters[1];
		const int modes = parameter(com, 5);
		const QString name = modeOf(modes, 1) ? (party ? Stringizer::tr("Hero") : Stringizer::tr("Monster")) + " " + valueOr(modeOf(modes, 1), target, {})
			: target < 0 ? (party ? Stringizer::tr("Entire Party") : Stringizer::tr("All Enemies"))
			: party ? Stringizer::heroName(target) : Stringizer::tr("Monster %1").arg(target + 1);
		return Stringizer::tr("Show Battle Animation") + ": "
			+ valueOr(modeOf(modes, 0), com.parameters[0], Stringizer::animationName(com.parameters[0])) + ", " + name
			+ (com.parameters[2] ? " " + Stringizer::tr("(Wait)") : QString());
	}

	QString stringizeConditionalBranch_B(const lcf::rpg::EventCommand& com)
	{
		QString condition;
		switch (com.parameters[0]) {
		case 0:
		case 1:
			return stringizeConditionalBranch(com);
		case 2:
			condition = Stringizer::tr("%1 can act").arg(Stringizer::heroName(com.parameters[1]));
			break;
		case 3:
			condition = Stringizer::tr("Monster %1 can act").arg(com.parameters[1] + 1);
			break;
		case 4:
			condition = Stringizer::tr("Monster %1 is the current target").arg(com.parameters[1] + 1);
			break;
		case 5:
			condition = Stringizer::tr("%1 uses %2").arg(Stringizer::heroName(com.parameters[1]), Stringizer::battleCommandName(com.parameters[2]));
			break;
		default:
			condition = Stringizer::tr("Unknown");
			break;
		}
		return Stringizer::tr("Branch if") + " " + condition;
	}

	QString stringizeShowMessage_2(const lcf::rpg::EventCommand& com)
	{
		return "	" + ToQString(com.string);
	}

	QString stringizeShowChoiceOption(const lcf::rpg::EventCommand& com)
	{
		// branch 4 is the cancel branch
		return com.parameters.size() > 0 && com.parameters[0] == 4 ? Stringizer::tr("Cancel") : "[" + ToQString(com.string) + "]";
	}

	QString stringizeComment_2(const lcf::rpg::EventCommand& com)
	{
		return "	" + ToQString(com.string);
	}
}

// Maniac Patch commands, read as EasyRPG Player reads them
namespace
{
	int nibble(int bits, int slot)
	{
		return static_cast<int>((static_cast<uint32_t>(bits) >> (slot * 4)) & 15);
	}

	/** A value given by a mode: 0 constant, 1 V[x], 2 V[V[x]], 3 S[x], 4 S[V[x]] */
	QString maniacValue(int mode, int value)
	{
		switch (mode)
		{
		case 0: return QString::number(value);
		case 1: return variable(value);
		case 2: return QString("V[%1]").arg(variable(value));
		case 3: return QString("S[%1]").arg(Stringizer::idNumber(value));
		case 4: return QString("S[%1]").arg(variable(value));
		default: return "?";
		}
	}

	/** A variable id given by a mode: 0 V[x], 1 V[V[x]] */
	QString maniacVariable(int mode, int value)
	{
		return mode == 0 ? variable(value) : mode == 1 ? QString("V[%1]").arg(variable(value)) : "?";
	}

	QString stringVariable(int id)
	{
		return QString("T[%1:%2]").arg(Stringizer::idNumber(id)).arg(Stringizer::stringVarName(id));
	}

	/** A string variable given by a mode: 0 T[x], 1 T[V[x]] */
	QString maniacStringVariable(int mode, int value)
	{
		return mode == 0 ? stringVariable(value) : mode == 1 ? QString("T[%1]").arg(variable(value)) : "?";
	}

	/** A string given by a mode: 0 the text, 1 T[x], 2 T[V[x]] */
	QString maniacString(int mode, int value, const QString& text)
	{
		switch (mode)
		{
		case 0: return "\"" + text.section('\n', 0, 0).section('\r', 0, 0) + "\"";
		case 1: return stringVariable(value);
		case 2: return QString("T[%1]").arg(variable(value));
		default: return "?";
		}
	}

	QString choiceName(const QStringList& names, int value)
	{
		return value >= 0 && value < names.size() && !names[value].isEmpty() ? names[value] : Stringizer::tr("Unknown");
	}

	QString battleTarget(int target, int mode, int id)
	{
		switch (target)
		{
		case 0: return Stringizer::tr("Hero") + " " + maniacValue(mode, id);
		case 1: return Stringizer::tr("Party member") + " " + maniacValue(mode, id);
		case 2: return Stringizer::tr("Entire party");
		case 3: return Stringizer::tr("Enemy") + " " + maniacValue(mode, id);
		case 4: return Stringizer::tr("All enemies");
		default: return Stringizer::tr("Unknown");
		}
	}

	QString area(int modes, int first, const lcf::rpg::EventCommand& com, int index)
	{
		auto p = [&com](int i) { return i < static_cast<int>(com.parameters.size()) ? com.parameters[i] : 0; };
		return "(" + maniacValue(nibble(modes, first), p(index)) + "," + maniacValue(nibble(modes, first + 1), p(index + 1))
			+ ") " + maniacValue(nibble(modes, first + 2), p(index + 2)) + "x" + maniacValue(nibble(modes, first + 3), p(index + 3));
	}

	/** Script: the targets of the values returned (parameter 4: their count, then a kind and a number each) */
	QString scriptTargets(const lcf::rpg::EventCommand& com)
	{
		const int size = static_cast<int>(com.parameters.size());
		const int count = size > 4 ? com.parameters[4] : 0;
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

	QString stringizeManiac(const lcf::rpg::EventCommand& com)
	{
		using C = lcf::rpg::EventCommand::Code;
		auto p = [&com](int i) { return i < static_cast<int>(com.parameters.size()) ? com.parameters[i] : 0; };
		const QString text = ToQString(com.string);
		switch (static_cast<C>(com.code))
		{
		case C::Maniac_GetSaveInfo: {
			QString result = Stringizer::tr("Get Save Info") + ": " + Stringizer::tr("Slot") + " " + maniacValue(nibble(p(0), 0), p(1)) + ", "
				+ Stringizer::tr("Date") + " " + variable(p(2)) + ", " + Stringizer::tr("Time") + " " + variable(p(3)) + ", "
				+ Stringizer::tr("Level") + " " + variable(p(4)) + ", " + Stringizer::tr("HP") + " " + variable(p(5));
			if (p(0) & 16) {
				result += ", " + Stringizer::tr("Name") + " " + stringVariable(p(6));
			}
			QStringList faces;
			for (int i = 8; i < 12; ++i) {
				if (p(i) != 0 || p(7) != 0) {
					faces << maniacValue(p(7), p(i));
				}
			}
			if (!faces.isEmpty()) {
				result += ", " + Stringizer::tr("Face Pictures") + " " + faces.join(",");
			}
			return result;
		}
		case C::Maniac_Save:
			return Stringizer::tr("Save Game") + ": " + Stringizer::tr("Slot") + " " + maniacValue(p(0), p(1))
				+ (p(2) ? ", " + Stringizer::tr("Result") + " " + variable(p(3)) : QString());
		case C::Maniac_Load:
			return Stringizer::tr("Load Game") + ": " + Stringizer::tr("Slot") + " " + maniacValue(p(0), p(1))
				+ (p(2) ? ", " + Stringizer::tr("No check") : QString()) + (p(3) ? ", " + Stringizer::tr("No blackout") : QString());
		case C::Maniac_EndLoadProcess:
			return Stringizer::tr("End Load Process");
		case C::Maniac_GetMousePosition:
			return Stringizer::tr("Get Mouse Position") + ": " + variable(p(0)) + ", " + variable(p(1))
				+ (p(3) ? ", " + Stringizer::tr("Ignoring the window ratio") : QString());
		case C::Maniac_SetMousePosition:
			return Stringizer::tr("Set Mouse Position") + ": (" + maniacValue(nibble(p(0), 0), p(1)) + ","
				+ maniacValue(nibble(p(0), 0), p(2)) + ")" + (p(3) ? ", " + Stringizer::tr("Ignoring the window ratio") : QString());
		case C::Maniac_ShowStringPicture: {
			// "\x01text\x01system\x01font": the separators are the modes of the parts plus one
			const int mode = text.isEmpty() ? 0 : text[0].unicode() - 1;
			const QString shown = mode == 0 ? text.mid(1).section(QChar(1), 0, 0).section(QChar(2), 0, 0).section(QChar(3), 0, 0) : QString();
			return Stringizer::tr("Show String Picture") + ": " + maniacValue(nibble(p(0), 0), p(1)) + ", "
				+ maniacString(mode, p(22), shown) + ", (" + maniacValue(nibble(p(0), 1), p(2)) + ","
				+ maniacValue(nibble(p(0), 1), p(3)) + ")";
		}
		case C::Maniac_GetPictureInfo: {
			const QStringList infos = {Stringizer::tr("Position and original size"), Stringizer::tr("Current position and size"),
				Stringizer::tr("Target position and size"), Stringizer::tr("Pixels")};
			QString result = Stringizer::tr("Get Picture Info") + ": " + maniacValue(nibble(p(0), 0), p(3)) + ", " + choiceName(infos, p(1));
			if (p(1) == 3) {
				return result + ", " + area(p(0), 1, com, 4) + ", " + maniacVariable(nibble(p(0), 5), p(8));
			}
			return result + ", " + variable(p(4)) + ", " + variable(p(5)) + ", " + variable(p(6)) + ", " + variable(p(7));
		}
		case C::Maniac_ControlBattle: {
			const QStringList hooks = {Stringizer::tr("ATB gauge increases"), Stringizer::tr("Damage pops up"), Stringizer::tr("Targets are chosen"),
				Stringizer::tr("A condition changes"), Stringizer::tr("A parameter changes")};
			return Stringizer::tr("Control Battle") + ": " + choiceName(hooks, p(0)) + ", " + Stringizer::tr("Common Event") + " "
				+ maniacValue(p(1), p(2)) + ", " + variable(p(3));
		}
		case C::Maniac_ControlAtbGauge: {
			const QStringList operations = {"=", "+", "-"};
			return Stringizer::tr("Control ATB Gauge") + ": " + battleTarget(p(0), p(1), p(2)) + " "
				+ choiceName(operations, p(3)) + " " + maniacValue(p(5), p(6)) + (p(4) == 1 ? "%" : QString());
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
				+ maniacVariable(nibble(p(1), 0), p(2)) + " x" + maniacValue(nibble(p(1), 1), p(3));
			if (p(0) == 5) {
				result += ", " + Stringizer::tr("from") + " " + maniacValue(nibble(p(1), 2), p(4));
			} else if (p(0) == 20) {
				result += ", " + maniacValue(nibble(p(1), 2), p(4));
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
				result += " " + maniacValue(p(2), p(3));
			}
			return result + ", " + variable(p(1));
		}
		case C::Maniac_RewriteMap:
			return Stringizer::tr("Rewrite Map") + ": " + (p(2) ? Stringizer::tr("Upper layer") : Stringizer::tr("Lower layer")) + ", "
				+ (p(1) ? Stringizer::tr("Tiles from") + " " + maniacVariable(nibble(p(0), 0), p(3))
					: Stringizer::tr("Tile") + " " + maniacValue(nibble(p(0), 0), p(3)))
				+ ", " + area(p(0), 1, com, 4) + (p(8) ? ", " + Stringizer::tr("No autotile update") : QString());
		case C::Maniac_ControlGlobalSave: {
			const QStringList operations = {Stringizer::tr("Open"), Stringizer::tr("Close"), Stringizer::tr("Save"), Stringizer::tr("Save and close"),
				Stringizer::tr("Copy to the game"), Stringizer::tr("Copy from the game")};
			const QStringList types = {Stringizer::tr("Switches"), Stringizer::tr("Variables"), Stringizer::tr("Strings")};
			QString result = Stringizer::tr("Control Global Save") + ": " + choiceName(operations, p(0));
			if (p(0) == 4 || p(0) == 5) {
				result += ", " + choiceName(types, p(2)) + " " + maniacValue(nibble(p(1), 0), p(3))
					+ ", " + Stringizer::tr("Global") + " " + maniacValue(nibble(p(1), 1), p(4)) + ", x" + maniacValue(nibble(p(1), 2), p(5));
			}
			return result;
		}
		case C::Maniac_ChangePictureId: {
			const QString pictures = maniacValue(nibble(p(1), 0), p(2)) + " x" + maniacValue(nibble(p(1), 1), p(3));
			const QString target = maniacValue(nibble(p(1), 2), p(4));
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
				return result + (p(0) ? maniacValue(p(0), p(2)) : p(2) ? Stringizer::tr("Keep running") : Stringizer::tr("Pause"));
			case 1: {
				result += maniacValue(nibble(p(0), 0), p(2)) + " " + Stringizer::tr("FPS");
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
				return result + (p(0) ? maniacValue(p(0), p(2)) : p(2) ? Stringizer::tr("Not allowed") : Stringizer::tr("Allowed"));
			case 5: {
				const QStringList origins = {Stringizer::tr("Center"), Stringizer::tr("Top left"), Stringizer::tr("Bottom left"), Stringizer::tr("Top right"),
					Stringizer::tr("Bottom right"), Stringizer::tr("Top"), Stringizer::tr("Bottom"), Stringizer::tr("Left"), Stringizer::tr("Right")};
				return result + choiceName(origins, p(2));
			}
			case 7:
				return result + maniacValue(nibble(p(0), 0), p(2)) + "x" + maniacValue(nibble(p(0), 1), p(3));
			default:
				return result + maniacValue(nibble(p(0), 0), p(2));
			}
		}
		case C::Maniac_CallCommand: {
			// a constant: the command it calls by its name
			QString result = Stringizer::tr("Call Command") + ": "
				+ (nibble(p(0), 0) == 0 ? CallCommand::codeText(p(1)) : maniacValue(nibble(p(0), 0), p(1)))
				+ (nibble(p(0), 3) != 0 || !text.isEmpty() ? ", " + maniacString(nibble(p(0), 3), p(4), text) : QString());
			switch (nibble(p(0), 1))
			{
			case 0:
			case 1:
				return result + ", " + maniacVariable(nibble(p(0), 1), p(2)) + " x" + maniacValue(nibble(p(0), 2), p(3));
			case 3: {
				// the values from parameter 5, the modes of four of them in each parameter from the one in parameter 2
				QStringList values;
				for (int i = 0; i < p(3) && 5 + i < static_cast<int>(com.parameters.size()); ++i) {
					values << maniacValue(nibble(p(p(2) + i / 4), i % 4), p(5 + i));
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
					result += " " + maniacValue(nibble(p(0), 1), p(4));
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
			case 4: return result + ", " + Stringizer::tr("Levels up") + " " + maniacValue(nibble(p(0), 2), p(4)) + ", " + variable(p(2));
			case 6:
				if (p(4) == 1) {
					return result + " " + Stringizer::tr("Message") + ", " + stringVariable(p(2)) + ", " + variable(p(3));
				}
				[[fallthrough]];
			case 7: return result + " " + (p(4) == 1 ? Stringizer::tr("Event") : Stringizer::tr("Hero")) + " " + maniacValue(nibble(p(0), 0), p(5))
				+ (p(6) ? " " + Stringizer::tr("(Current)") : QString()) + ", " + stringVariable(p(2)) + ", " + variable(p(3));
			case 10: return result + ", " + stringVariable(p(2)) + ", " + variable(p(3));
			default: return result + ", " + variable(p(2));
			}
		}
		case C::Maniac_EditPicture:
			return Stringizer::tr("Edit Picture") + ": " + maniacValue(nibble(p(0), 0), p(1)) + ", " + area(p(0), 1, com, 2)
				+ ", " + maniacVariable(nibble(p(0), 5), p(6)) + (p(7) & 1 ? ", " + Stringizer::tr("Opaque") : QString())
				+ (p(7) & 2 ? ", " + Stringizer::tr("Skip transparent pixels") : QString());
		case C::Maniac_WritePicture:
			return Stringizer::tr("Write Picture") + ": " + (p(1) == 1 ? Stringizer::tr("Picture") + " " + maniacValue(nibble(p(0), 0), p(2)) : Stringizer::tr("Screen"))
				+ ", " + maniacString(nibble(p(0), 1), p(3), text)
				+ (p(1) == 1 && (p(4) & 1) ? ", " + Stringizer::tr("With the effects") : QString())
				+ (p(1) == 1 && (p(4) & 2) ? ", " + Stringizer::tr("Opaque") : QString());
		case C::Maniac_AddMoveRoute: {
			const int modes = p(0);
			auto value = [&](int slot, int index) { return maniacValue(nibble(modes, slot), p(index)); };
			const QString file = maniacString(nibble(modes, 4), p(5), text);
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
				return result + Stringizer::tr("Switch") + " " + maniacValue(nibble(modes, 1) + 3, p(2)) + " = " + value(2, 3);
			case 7:
				return result + Stringizer::tr("Change Graphic") + " " + file + ", " + value(1, 2);
			case 8:
				return result + Stringizer::tr("Play Sound Effect") + " " + file + ", " + value(1, 2) + ", " + value(2, 3) + ", " + value(3, 4);
			default:
				return result + Stringizer::tr("Unknown");
			}
		}
		case C::Maniac_EditTile: {
			QString result = Stringizer::tr("Edit Tile") + ": " + maniacValue(nibble(p(0), 0), p(1)) + ", " + area(p(0), 1, com, 2) + ", "
				+ (p(8) ? Stringizer::tr("Tiles from") + " " + maniacVariable(nibble(p(0), 5), p(6))
					: Stringizer::tr("Tile") + " " + maniacValue(nibble(p(0), 5), p(6)))
				+ ", " + (p(9) ? Stringizer::tr("Upper layer") : Stringizer::tr("Lower layer"));
			if (nibble(p(0), 6) != 0 || p(10) != 0) {
				result += ", " + Stringizer::tr("Chipset") + " " + maniacValue(nibble(p(0), 6), p(10));
			}
			if (nibble(p(0), 7) != 0 || p(11) != -1) {
				result += ", " + Stringizer::tr("Frame") + " " + maniacValue(nibble(p(0), 7), p(11));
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
			case 2: event = maniacValue(p(0), p(2)); break;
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
			return Stringizer::tr("Zoom") + ": (" + maniacValue(nibble(p(0), 0), p(1)) + "," + maniacValue(nibble(p(0), 1), p(2)) + "), "
				+ maniacValue(nibble(p(0), 2), p(3)) + "%, " + maniacValue(nibble(p(0), 3), p(4)) + " " + Stringizer::tr("frames") + ", "
				+ Stringizer::tr("Layer") + " " + maniacValue(nibble(p(0), 4), p(5)) + (p(6) ? " " + Stringizer::tr("(Wait)") : QString());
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
					+ " " + maniacValue(nibble(p(0), 3), p(4));
				break;
			case 4:
				result += Stringizer::tr("Text color") + " ";
				result += p(2) & 8 ? maniacValue(nibble(p(0), 2), p(3)) : Stringizer::tr("Kept");
				result += ", " + Stringizer::tr("Background color") + " ";
				result += p(2) & 16 ? maniacValue(nibble(p(0), 3), p(4)) : Stringizer::tr("Kept");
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
						: maniacValue(nibble(modes, slot + 1), p(event)));
				case 2:
					return Stringizer::tr("Map event") + " " + maniacValue(nibble(modes, slot + 1), p(event)) + " ("
						+ Stringizer::tr("Map") + " " + maniacValue(nibble(modes, slot + 2), p(event + 1)) + ")";
				case 3: return Stringizer::tr("Current event");
				case 4: return Stringizer::tr("Calling event");
				default: return Stringizer::tr("Unknown");
				}
			};
			const int data = (p(7) >> 4) & 3;
			const QStringList datas = {Stringizer::tr("Variables"), Stringizer::tr("Strings"), Stringizer::tr("Switches"), Stringizer::tr("All")};
			const QString letter = QStringList{"V", "T", "S", "?"}[data];
			QString result = Stringizer::tr("Control Self Variable") + ": " + owner(0, 1) + ", ";
			const QString count = maniacValue(p(7) & 15, p(8));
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
				? Stringizer::tr("Set") + " " + setting + " = " + maniacValue(nibble(p(0), 2), p(3))
				: Stringizer::tr("Get") + " " + setting + ", " + maniacVariable(nibble(p(0), 2), p(3)));
		}
		default:
			return Stringizer::tr("Unknown");
		}
	}

	/** A character given by a mode (EasyRPG Player's commands: 0 the ID) */
	QString easyRpgCharacter(int mode, int id)
	{
		return mode == 0 ? characterName(id) : maniacValue(mode, id);
	}

	/** A variable given by a mode: 0 its ID, 1 the ID in a variable, 2 in a variable pointer */
	QString easyRpgVariable(int mode, int id)
	{
		switch (mode)
		{
		case 0: return variable(id, true);
		case 1: return QString("V[%1]").arg(variable(id));
		case 2: return QString("V[V[%1]]").arg(variable(id));
		default: return "?";
		}
	}

	/** The beginning of a text written in a command (its first line, 30 characters) */
	QString excerpt(const QString& text)
	{
		const QString line = text.section('\n', 0, 0).section('\r', 0, 0).simplified();
		return line.size() > 30 ? line.left(29) + QChar(0x2026) : line;
	}

	// EasyRPG Player's own commands, read as it reads them: each value after
	// its mode (0 a constant, 1 a variable, 2 a variable pointer)
	QString stringizeEasyRpg(const lcf::rpg::EventCommand& com)
	{
		using C = lcf::rpg::EventCommand::Code;
		const int size = static_cast<int>(com.parameters.size());
		auto p = [&com, size](int i) { return i < size ? com.parameters[i] : 0; };
		const QString text = ToQString(com.string);
		switch (static_cast<C>(com.code))
		{
		case C::EasyRpg_TriggerEventAt:
			// the first version of the command (4 parameters) always turned the event to the hero
			return Stringizer::tr("Trigger Event At") + ": (" + maniacValue(p(0), p(1)) + "," + maniacValue(p(2), p(3)) + ")"
				+ (size > 4 && !(p(4) & 1) ? ", " + Stringizer::tr("Keeping its direction") : QString());
		case C::EasyRpg_Pathfinder: {
			QStringList options;
			if (p(10) & 2)
				options << Stringizer::tr("Diagonal");
			if (p(10) & 16)
				options << Stringizer::tr("Skipping blocked steps");
			if (p(10) & 1)
				options << Stringizer::tr("Waiting while it moves");
			else if (p(10) & 8)
				options << Stringizer::tr("Skipped while it moves");
			if (p(11) == 0 && p(12) > 0)
				options << Stringizer::tr("Ignoring %n event(s)", nullptr, p(12));
			else if (p(11) != 0)
				options << Stringizer::tr("Ignoring the events listed from variable %1").arg(maniacValue(p(11), p(12)));
			return Stringizer::tr("Pathfinder") + ": " + easyRpgCharacter(p(0), p(1)) + QString::fromUtf8(" \u2192 (")
				+ maniacValue(p(2), p(3)) + "," + maniacValue(p(4), p(5)) + ")" + (options.isEmpty() ? QString() : ", " + options.join(", "));
		}
		case C::EasyRpg_WaitForSingleMovement: {
			QString result = Stringizer::tr("Wait for Single Movement") + ": " + easyRpgCharacter(p(0), p(1));
			if (p(2) != 0 || p(3) != 0)
				result += ", " + Stringizer::tr("Failures allowed") + " " + maniacValue(p(2), p(3));
			if (p(4) != 0 || p(5) > 0)
				result += ", " + Stringizer::tr("Success in") + " " + easyRpgVariable(p(4), p(5));
			return result;
		}
		case C::EasyRpg_SetInterpreterFlag: {
			// without a name: the number of the patch in parameter 2
			const QString patch = !text.isEmpty() ? text : size > 2 ? QString("#%1").arg(p(2)) : QString("?");
			const QString state = p(0) == 0 ? (p(1) ? Stringizer::tr("ON") : Stringizer::tr("OFF")) : "= " + maniacValue(p(0), p(1));
			return Stringizer::tr("Set Interpreter Flag") + ": " + patch + " " + state;
		}
		case C::EasyRpg_ProcessJson: {
			const QStringList operations = {Stringizer::tr("Get Value"), Stringizer::tr("Set Value"), Stringizer::tr("Get Length"),
				Stringizer::tr("Get Keys"), Stringizer::tr("Get Type"), Stringizer::tr("Remove Key"), Stringizer::tr("Array Push"),
				Stringizer::tr("Array Pop"), Stringizer::tr("Contains")};
			const QString operation = p(0) == 0 ? choiceName(operations, p(1)) : maniacValue(p(0), p(1));
			// the string: the path, then the JSON, each when written in the command
			const QList<uint> characters = text.toUcs4();
			int at = 0;
			auto take = [&](int count) {
				const int from = std::min<int>(at, characters.size());
				const int to = std::min<int>(from + std::max(0, count), characters.size());
				at = to;
				return QString::fromUcs4(reinterpret_cast<const char32_t*>(characters.constData()) + from, to - from);
			};
			const QString path = p(8) == 0 ? "\"" + excerpt(take(p(9))) + "\"" : maniacString(p(8), p(9), QString());
			const QString json = p(2) == 0 ? excerpt(take(p(3))) : maniacString(p(2), p(3), QString());
			QString target;
			const QString id = p(6) == 0 ? QString::number(p(7)) : maniacValue(p(6), p(7));
			if (p(4) != 0) {
				target = Stringizer::tr("Kind %1").arg(maniacValue(p(4), p(5))) + " #" + id;
			} else if (p(5) == 0) {
				target = p(6) == 0 ? QString("S[%1:%2]").arg(Stringizer::idNumber(p(7))).arg(Stringizer::switchName(p(7))) : "S[" + id + "]";
			} else if (p(5) == 1) {
				target = p(6) == 0 ? variable(p(7), true) : "V[" + id + "]";
			} else {
				target = p(6) == 0 ? stringVariable(p(7)) : "T[" + id + "]";
			}
			return Stringizer::tr("Process JSON") + ": " + operation + " " + path + ", " + json + QString::fromUtf8(" \u2192 ") + target;
		}
		case C::EasyRpg_CloneMapEvent: {
			const QString map = p(0) == 0 ? (p(1) == 0 ? Stringizer::tr("Current map") : Stringizer::mapName(p(1))) : maniacValue(p(0), p(1));
			QString result = Stringizer::tr("Clone Map Event") + ": " + map + ", " + Stringizer::tr("Event") + " " + maniacValue(p(2), p(3))
				+ QString::fromUtf8(" \u2192 (") + maniacValue(p(4), p(5)) + "," + maniacValue(p(6), p(7)) + ")";
			if (p(8) != 0 || p(9) > 0)
				result += ", " + Stringizer::tr("ID") + " " + maniacValue(p(8), p(9));
			if (p(10) != 0 || !text.isEmpty())
				result += ", " + maniacString(p(10), p(11), text);
			return result;
		}
		case C::EasyRpg_DestroyMapEvent:
			return Stringizer::tr("Destroy Map Event") + ": " + (p(0) == 0 && p(1) == 0 ? Stringizer::tr("This Event") : easyRpgCharacter(p(0), p(1)));
		// in liblcf, not run by EasyRPG Player
		case C::EasyRpg_CallMovementAction:
			return Stringizer::tr("Call Movement Action");
		case C::EasyRpg_AnimateVariable:
			return Stringizer::tr("Animate Variable");
		case C::EasyRpg_StringPictureMenu:
			return Stringizer::tr("String Picture Menu");
		default:
			return Stringizer::tr("Unknown");
		}
	}
}

namespace Stringizer
{
	DatabaseScope::DatabaseScope(const lcf::rpg::Database* database) :
		m_previous(scoped_database)
	{
		scoped_database = database;
	}

	DatabaseScope::~DatabaseScope()
	{
		scoped_database = m_previous;
	}

	QString idNumber(int id)
	{
		return (id < 0 ? "-" : "") + QString("%1").arg(std::abs(static_cast<qint64>(id)), 4, 10, QChar('0'));
	}

	bool isSelf(int id)
	{
		return id < 0 && GameSetup::instance().maniac();
	}

	QString varName(int id)
	{
		if (isSelf(id))
			return tr("Self variable %1").arg(-static_cast<qint64>(id));
		if (id < 1 || id > static_cast<int>(database().variables.size()))
			return QString("<%1?>").arg(id);
		return ToQString(database().variables[static_cast<size_t>(id)-1].name);
	}

	QString stringVarName(int id)
	{
		const auto& strings = database().maniac_string_variables;
		if (isSelf(id))
			return tr("Self string variable %1").arg(-static_cast<qint64>(id));
		if (id < 1 || id > static_cast<int>(strings.size()))
			return QString("<%1?>").arg(id);
		return ToQString(strings[static_cast<size_t>(id) - 1].name);
	}

	QString switchName(int id)
	{
		if (isSelf(id))
			return tr("Self switch %1").arg(-static_cast<qint64>(id));
		if (id < 1 || id > static_cast<int>(database().switches.size()))
			return QString("<%1?>").arg(id);
		return ToQString(database().switches[static_cast<size_t>(id) - 1].name);
	}

	QString itemName(int id)
	{
		if (id < 1 || id > static_cast<int>(database().items.size()))
			return QString("<%1?>").arg(id);
		return ToQString(database().items[static_cast<size_t>(id)-1].name);
	}

	QString heroName(int id)
	{
		if (id < 1 || id > static_cast<int>(database().actors.size()))
			return QString("<%1?>").arg(id);
		return ToQString(database().actors[static_cast<size_t>(id)-1].name);
	}

	QString className(int id)
	{
		if (id < 1 || id > static_cast<int>(database().classes.size()))
			return QString("<%1?>").arg(id);
		return ToQString(database().classes[static_cast<size_t>(id)-1].name);
	}

	QString stateName(int id)
	{
		if (id < 1 || id > static_cast<int>(database().states.size()))
			return QString("<%1?>").arg(id);
		return ToQString(database().states[static_cast<size_t>(id)-1].name);
	}

	QString skillName(int id)
	{
		if (id < 1 || id > static_cast<int>(database().skills.size()))
			return QString("<%1?>").arg(id);
		return ToQString(database().skills[static_cast<size_t>(id)-1].name);
	}

	QString battleCommandName(int id)
	{
		if (id < 1 || id > static_cast<int>(database().battlecommands.commands.size()))
			return QString("<%1?>").arg(id);
		return ToQString(database().battlecommands.commands[static_cast<size_t>(id)-1].name);
	}


	QString animationName(int id)
	{
		if (id < 1 || id > static_cast<int>(database().animations.size()))
			return QString("<%1?>").arg(id);
		return ToQString(database().animations[static_cast<size_t>(id)-1].name);
	}
	QString conditionName(int id)
	{
		if (id < 1 || id > static_cast<int>(database().states.size()))
			return QString("<%1?>").arg(id);
		return ToQString(database().states[static_cast<size_t>(id)-1].name);
	}

	QString eventName(int id)
	{
		if (!core().currentMapEvent(id))
			return QString("<%1?>").arg(id);
		return ToQString(core().currentMapEvent(id)->name);
	}

	QString commonEventName(int id)
	{
		if (id < 1 || id > static_cast<int>(database().commonevents.size()))
			return QString("<%1?>").arg(id);
		return ToQString(database().commonevents[static_cast<size_t>(id)-1].name);
	}

	QString troopName(int id)
	{
		if (id < 1 || id > static_cast<int>(database().troops.size()))
			return QString("<%1?>").arg(id);
		return ToQString(database().troops[static_cast<size_t>(id)-1].name);
	}

	QString terrainName(int id)
	{
		if (id < 1 || id > static_cast<int>(database().terrains.size()))
			return QString("<%1?>").arg(id);
		return ToQString(database().terrains[static_cast<size_t>(id)-1].name);
	}

	QString mapName(int id)
	{
		// the ids of the maps can go past their count (maps deleted)
		if (id < 1)
			return QString("<%1?>").arg(id);
		for (unsigned i = 0; i < core().project()->treeMap().maps.size(); i++)
			if (core().project()->treeMap().maps[i].ID == id)
				return ToQString(core().project()->treeMap().maps[i].name);
		return QString("<NotFound:%1?>").arg(id);
	}

	QString direction(int id)
	{
		switch (id)
		{
		case 0: return tr("Up");
		case 1: return tr("Right");
		case 2: return tr("Down");
		case 3: return tr("Left");
		case 4: return tr("Up/Right");
		case 5: return tr("Down/Right");
		case 6: return tr("Down/Left");
		case 7: return tr("Up/Left");
		default: return tr("Unknown");
		}
	}

	QString moveCommand(int id)
	{
		using C = lcf::rpg::MoveCommand::Code;
		switch (static_cast<C>(id))
		{
		case C::move_up:					 return tr("Move Up");
		case C::move_right:					 return tr("Move Right");
		case C::move_down:					 return tr("Move Down");
		case C::move_left:					 return tr("Move Left");
		case C::move_upright:				 return tr("Move Up/Right");
		case C::move_downright:				 return tr("Move Down/Right");
		case C::move_downleft:				 return tr("Move Down/Left");
		case C::move_upleft:				 return tr("Move Up/Left");
		case C::move_random:				 return tr("Move Randomly");
		case C::move_towards_hero:			 return tr("Move Towards Hero");
		case C::move_away_from_hero:		 return tr("Move Away from Hero");
		case C::move_forward:				 return tr("Move Forward");
		case C::face_up:					 return tr("Face Up");
		case C::face_right:					 return tr("Face Right");
		case C::face_down:					 return tr("Face Down");
		case C::face_left:					 return tr("Face Left");
		case C::turn_90_degree_right:		 return tr("Turn 90° Right");
		case C::turn_90_degree_left:		 return tr("Turn 90° Left");
		case C::turn_180_degree:			 return tr("Turn 180°");
		case C::turn_90_degree_random:		 return tr("Turn 90° Randomly");
		case C::face_random_direction:		 return tr("Face Random Direction");
		case C::face_hero:					 return tr("Face Hero");
		case C::face_away_from_hero:		 return tr("Turn Away from Hero");
		case C::wait:						 return tr("Wait");
		case C::begin_jump:					 return tr("Begin Jump");
		case C::end_jump:					 return tr("End Jump");
		case C::lock_facing:				 return tr("Lock Facing");
		case C::unlock_facing:				 return tr("Unlock Facing");
		case C::increase_movement_speed:	 return tr("Increase Movement Speed");
		case C::decrease_movement_speed:	 return tr("Decrease Movement Speed");
		case C::increase_movement_frequence: return tr("Increase Movement Frequency");
		case C::decrease_movement_frequence: return tr("Decrease Movement Frequency");
		case C::switch_on:					 return tr("Switch ON");
		case C::switch_off:					 return tr("Switch OFF");
		case C::change_graphic:				 return tr("Change Graphic");
		case C::play_sound_effect:			 return tr("Play Sound Effect");
		case C::walk_everywhere_on:			 return tr("Walk Everywhere ON");
		case C::walk_everywhere_off:		 return tr("Walk Everywhere OFF");
		case C::stop_animation:				 return tr("Stop Animation");
		case C::start_animation:			 return tr("Start Animation");
		case C::increase_transp:			 return tr("Increase Transparency");
		case C::decrease_transp:			 return tr("Decrease Transparency");
		default:							 return tr("Unknown");
		}
	}

	QString eraseTransitionName(int id)
	{
		static const std::vector<const char*> names = {
			QT_TR_NOOP("Fade Out"),
			QT_TR_NOOP("Random Blocks"),
			QT_TR_NOOP("Random Blocks Down"),
			QT_TR_NOOP("Random Blocks Up"),
			QT_TR_NOOP("Blind Close"),
			QT_TR_NOOP("Vertical Stripes Out"),
			QT_TR_NOOP("Horizontal Stripes Out"),
			QT_TR_NOOP("Border to Center Out"),
			QT_TR_NOOP("Center to Border Out"),
			QT_TR_NOOP("Scroll Up Out"),
			QT_TR_NOOP("Scroll Down Out"),
			QT_TR_NOOP("Scroll Left Out"),
			QT_TR_NOOP("Scroll Right Out"),
			QT_TR_NOOP("Vertical Division"),
			QT_TR_NOOP("Horizontal Division"),
			QT_TR_NOOP("Cross Division"),
			QT_TR_NOOP("Zoom In"),
			QT_TR_NOOP("Mosaic Out"),
			QT_TR_NOOP("Wave Out"),
			QT_TR_NOOP("Instant"),
			QT_TR_NOOP("No Transition"),
		};
		if (id < 0) {
			return tr("Use Default");
		}
		return id < static_cast<int>(names.size()) ? tr(names[id]) : tr("Unknown");
	}

	QString showTransitionName(int id)
	{
		static const std::vector<const char*> names = {
			QT_TR_NOOP("Fade In"),
			QT_TR_NOOP("Random Blocks"),
			QT_TR_NOOP("Random Blocks Down"),
			QT_TR_NOOP("Random Blocks Up"),
			QT_TR_NOOP("Blind Open"),
			QT_TR_NOOP("Vertical Stripes In"),
			QT_TR_NOOP("Horizontal Stripes In"),
			QT_TR_NOOP("Border to Center In"),
			QT_TR_NOOP("Center to Border In"),
			QT_TR_NOOP("Scroll Up In"),
			QT_TR_NOOP("Scroll Down In"),
			QT_TR_NOOP("Scroll Left In"),
			QT_TR_NOOP("Scroll Right In"),
			QT_TR_NOOP("Vertical Combine"),
			QT_TR_NOOP("Horizontal Combine"),
			QT_TR_NOOP("Cross Combine"),
			QT_TR_NOOP("Zoom Out"),
			QT_TR_NOOP("Mosaic In"),
			QT_TR_NOOP("Wave In"),
			QT_TR_NOOP("Instant"),
			QT_TR_NOOP("No Transition"),
		};
		if (id < 0) {
			return tr("Use Default");
		}
		return id < static_cast<int>(names.size()) ? tr(names[id]) : tr("Unknown");
	}

	QString stringize(const lcf::rpg::EventCommand& com)
	{
		using C = lcf::rpg::EventCommand::Code;
		// Commands can be shorter than usual (older editors, other tools):
		// the missing parameters read as 0, as in EasyRPG Player
		const size_t usual = EventCommandDefaults::parameters(static_cast<C>(com.code)).size();
		if (com.parameters.size() < usual) {
			lcf::rpg::EventCommand padded = com;
			std::vector<int32_t> parameters(com.parameters.begin(), com.parameters.end());
			parameters.resize(usual);
			padded.parameters = lcf::DBArray<int32_t>(parameters.begin(), parameters.end());
			return stringize(padded);
		}
		switch (static_cast<C>(com.code))
		{
		case C::END:					 return "";
		case C::CallCommonEvent:		 return stringizeCallCommonEvent(com);
		case C::ForceFlee:				 return stringizeForceFlee(com);
		case C::EnableCombo:			 return stringizeEnableCombo(com);
		case C::ChangeClass:			 return stringizeChangeClass(com);
		case C::ChangeBattleCommands:	 return stringizeChangeBattleCommands(com);
		case C::ShowMessage:			 return stringizeShowMessage(com);
		case C::MessageOptions:			 return stringizeMessageOptions(com);
		case C::ChangeFaceGraphic:		 return stringizeChangeFaceGraphic(com);
		case C::ShowChoice:				 return stringizeShowChoice(com);
		case C::InputNumber:			 return stringizeInputNumber(com);
		case C::ControlSwitches:		 return stringizeControlSwitches(com);
		case C::ControlVars:			 return stringizeControlVars(com);
		case C::TimerOperation:			 return stringizeTimerOperation(com);
		case C::ChangeGold:				 return stringizeChangeGold(com);
		case C::ChangeItems:		return stringizeChangeItems(com);
		case C::ChangePartyMembers:		 return stringizeChangePartyMembers(com);
		case C::ChangeExp:				 return stringizeChangeExp(com);
		case C::ChangeLevel:			 return stringizeChangeLevel(com);
		case C::ChangeParameters:		 return stringizeChangeParameters(com);
		case C::ChangeSkills:			 return stringizeChangeSkills(com);
		case C::ChangeEquipment:		 return stringizeChangeEquipment(com);
		case C::ChangeHP:				 return stringizeChangeHP(com);
		case C::ChangeSP:				 return stringizeChangeSP(com);
		case C::ChangeCondition:		 return stringizeChangeCondition(com);
		case C::FullHeal:				 return stringizeFullHeal(com);
		case C::SimulatedAttack:		 return stringizeSimulatedAttack(com);
		case C::ChangeHeroName:			 return stringizeChangeHeroName(com);
		case C::ChangeHeroTitle:		 return stringizeChangeHeroTitle(com);
		case C::ChangeSpriteAssociation: return stringizeChangeSpriteAssociation(com);
		case C::ChangeActorFace:		 return stringizeChangeActorFace(com);
		case C::ChangeVehicleGraphic:	 return stringizeChangeVehicleGraphic(com);
		case C::ChangeSystemBGM:		 return stringizeChangeSystemBGM(com);
		case C::ChangeSystemSFX:		 return stringizeChangeSystemSFX(com);
		case C::ChangeSystemGraphics:	 return stringizeChangeSystemGraphics(com);
		case C::ChangeScreenTransitions: return stringizeChangeScreenTransitions(com);
		case C::EnemyEncounter:			 return stringizeEnemyEncounter(com);
		case C::OpenShop:				 return stringizeOpenShop(com);
		case C::ShowInn:				 return stringizeShowInn(com);
		case C::EnterHeroName:			 return stringizeEnterHeroName(com);
		case C::Teleport:				 return stringizeTeleport(com);
		case C::MemorizeLocation:		 return stringizeMemorizeLocation(com);
		case C::RecallToLocation:		 return stringizeRecallToLocation(com);
		case C::EnterExitVehicle:		 return tr("Enter/Exit Vehicle");
		case C::SetVehicleLocation:		 return stringizeSetVehicleLocation(com);
		case C::ChangeEventLocation:	 return stringizeChangeEventLocation(com);
		case C::TradeEventLocations:	 return stringizeTradeEventLocations(com);
		case C::StoreTerrainID:			 return stringizeStoreTerrainID(com);
		case C::StoreEventID:			 return stringizeStoreEventID(com);
		case C::EraseScreen:			 return stringizeEraseScreen(com);
		case C::ShowScreen:				 return stringizeShowScreen(com);
		case C::TintScreen:				 return stringizeTintScreen(com);
		case C::FlashScreen:			 return stringizeFlashScreen(com);
		case C::ShakeScreen:			 return stringizeShakeScreen(com);
		case C::PanScreen:				 return stringizePanScreen(com);
		case C::WeatherEffects:			 return stringizeWeatherEffects(com);
		case C::ShowPicture:			 return stringizeShowPicture(com);
		case C::MovePicture:			 return stringizeMovePicture(com);
		case C::ErasePicture:			 return stringizeErasePicture(com);
		case C::ShowBattleAnimation:	 return stringizeShowBattleAnimation(com);
		case C::PlayerVisibility:		 return stringizePlayerVisibility(com);
		case C::FlashSprite:			 return stringizeFlashSprite(com);
		case C::MoveEvent:				 return stringizeMoveEvent(com);
		case C::ProceedWithMovement:	 return tr("Proceed With Movement");
		case C::HaltAllMovement:		 return tr("Halt All Movement");
		case C::Wait:					 return stringizeWait(com);
		case C::PlayBGM:				 return stringizePlayBGM(com);
		case C::FadeOutBGM:				 return stringizeFadeOutBGM(com);
		case C::MemorizeBGM:			 return tr("Memorize BGM");
		case C::PlayMemorizedBGM:		 return tr("Play Memorized BGM");
		case C::PlaySound:				 return stringizePlaySound(com);
		case C::PlayMovie:				 return stringizePlayMovie(com);
		case C::KeyInputProc:			 return stringizeKeyInputProc(com);
		case C::ChangeMapTileset:		 return stringizeChangeMapTileset(com);
		case C::ChangePBG:				 return stringizeChangePBG(com);
		case C::ChangeEncounterSteps:	 return stringizeChangeEncounterSteps(com);
		case C::TileSubstitution:		 return stringizeTileSubstitution(com);
		case C::TeleportTargets:		 return stringizeTeleportTargets(com);
		case C::ChangeTeleportAccess:	 return stringizeChangeTeleportAccess(com);
		case C::EscapeTarget:			 return stringizeEscapeTarget(com);
		case C::ChangeEscapeAccess:		 return stringizeChangeEscapeAccess(com);
		case C::OpenSaveMenu:			 return stringizeOpenSaveMenu(com);
		case C::ChangeSaveAccess:		 return stringizeChangeSaveAccess(com);
		case C::OpenMainMenu:			 return tr("Open Main Menu");
		case C::ChangeMainMenuAccess:	 return stringizeChangeMainMenuAccess(com);
		case C::ConditionalBranch:		 return stringizeConditionalBranch(com);
		case C::Label:					 return stringizeLabel(com);
		case C::JumpToLabel:			 return stringizeJumpToLabel(com);
		case C::Loop:					 return stringizeLoop(com);
		case C::BreakLoop:				 return stringizeBreakLoop(com);
		case C::EndEventProcessing:		 return stringizeEndEventProcessing(com);
		case C::EraseEvent:				 return stringizeEraseEvent(com);
		case C::CallEvent:				 return stringizeCallEvent(com);
		case C::Comment:				 return stringizeComment(com);
		case C::GameOver:				 return tr("Game Over");
		case C::ReturntoTitleScreen:	 return tr("Return to Title Screen");
		// RPG Maker 2003 v1.10 (official English release)
		case C::OpenLoadMenu:			 return tr("Call Load Menu");
		case C::ExitGame:				 return tr("Exit Game");
		case C::ToggleAtbMode:			 return tr("Toggle ATB Mode");
		case C::ToggleFullscreen:		 return tr("Toggle Fullscreen");
		case C::OpenVideoOptions:		 return tr("Open Video Options");
		case C::ChangeMonsterHP:		 return stringizeChangeMonsterHP(com);
		case C::ChangeMonsterMP:		 return stringizeChangeMonsterMP(com);
		case C::ChangeMonsterCondition:	 return stringizeChangeMonsterCondition(com);
		case C::ShowHiddenMonster:		 return stringizeShowHiddenMonster(com);
		case C::ChangeBattleBG:			 return stringizeChangeBattleBG(com);
		case C::ShowBattleAnimation_B:	 return stringizeShowBattleAnimation_B(com);
		case C::ConditionalBranch_B:	 return stringizeConditionalBranch_B(com);
		case C::TerminateBattle:		 return tr("Terminate Battle");
		case C::ShowMessage_2:			 return stringizeShowMessage_2(com);
		case C::ShowChoiceOption:		 return stringizeShowChoiceOption(com);
		case C::ShowChoiceEnd:			 return tr("End");
		case C::VictoryHandler:			 return tr("Victory");
		case C::EscapeHandler:			 return tr("Escape");
		case C::DefeatHandler:			 return tr("Defeat");
		case C::EndBattle:				 return tr("End");
		case C::Transaction:			 return tr("Transaction");
		case C::NoTransaction:			 return tr("No Transaction");
		case C::EndShop:				 return tr("End");
		case C::Stay:					 return tr("Stay");
		case C::NoStay:					 return tr("No Stay");
		case C::EndInn:					 return tr("End");
		case C::ElseBranch:				 return tr("Else");
		case C::EndBranch:				 return tr("End");
		case C::EndLoop:				 return tr("End Loop");
		case C::Comment_2:				 return stringizeComment_2(com);
		case C::ElseBranch_B:			 return tr("Else");
		case C::EndBranch_B:			 return tr("End");
		case C::Maniac_GetSaveInfo:
		case C::Maniac_Save:
		case C::Maniac_Load:
		case C::Maniac_EndLoadProcess:
		case C::Maniac_GetMousePosition:
		case C::Maniac_SetMousePosition:
		case C::Maniac_ShowStringPicture:
		case C::Maniac_GetPictureInfo:
		case C::Maniac_ControlBattle:
		case C::Maniac_ControlAtbGauge:
		case C::Maniac_ChangeBattleCommandEx:
		case C::Maniac_GetBattleInfo:
		case C::Maniac_ControlVarArray:
		case C::Maniac_KeyInputProcEx:
		case C::Maniac_RewriteMap:
		case C::Maniac_ControlGlobalSave:
		case C::Maniac_ChangePictureId:
		case C::Maniac_SetGameOption:
		case C::Maniac_CallCommand:
		case C::Maniac_ControlStrings:
		case C::Maniac_GetGameInfo:
		case C::Maniac_EditPicture:
		case C::Maniac_WritePicture:
		case C::Maniac_AddMoveRoute:
		case C::Maniac_EditTile:
		case C::Maniac_ControlTextProcessing:
		case C::Maniac_Script:
		case C::Maniac_Script_2:
		case C::Maniac_Zoom:
		case C::Maniac_Console:
		case C::Maniac_ControlSelfVariable:
		case C::Maniac_ControlMediaOption:	 return stringizeManiac(com);
		case C::EasyRpg_TriggerEventAt:
		case C::EasyRpg_Pathfinder:
		case C::EasyRpg_CallMovementAction:
		case C::EasyRpg_WaitForSingleMovement:
		case C::EasyRpg_AnimateVariable:
		case C::EasyRpg_SetInterpreterFlag:
		case C::EasyRpg_ProcessJson:
		case C::EasyRpg_CloneMapEvent:
		case C::EasyRpg_DestroyMapEvent:
		case C::EasyRpg_StringPictureMenu:	 return stringizeEasyRpg(com);
		default:						 return tr("Unknown Command %1").arg(com.code);
		}
	}
}

QString Stringizer::moveCommand(const lcf::rpg::MoveCommand& move)
{
	using Code = lcf::rpg::MoveCommand::Code;
	const QString text = moveCommand(move.command_id);
	switch (static_cast<Code>(move.command_id)) {
		case Code::switch_on:
		case Code::switch_off:
			return text + QString(": [%1: %2]").arg(Stringizer::idNumber(move.parameter_a)).arg(switchName(move.parameter_a));
		case Code::change_graphic:
			return text + QString(": %1, %2").arg(ToQString(move.parameter_string)).arg(move.parameter_a + 1);
		case Code::play_sound_effect:
			return text + ": " + ToQString(move.parameter_string);
		default:
			return text;
	}
}
