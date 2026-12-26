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
#include <vector>

// The lines of the commands of RPG Maker: messages, switches and variables, the
// party, the system, shops and inns, places. The others: stringizer_rpgmaker_scene.cpp
namespace StringizerParts
{
	namespace
	{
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

		// a hero, or with the Maniac Patch the one in a variable or a pointer
		QString heroOr(int mode, int id)
		{
			return mode ? Stringizer::tr("Hero") + " " + modeValue(mode, id) : Stringizer::heroName(id);
		}

		// a facing after a move (RPG Maker 2003, the Maniac Patch's for a vehicle)
		QString facingName(int facing)
		{
			return facing <= 0 || facing > 4 ? Stringizer::tr("Retain Facing") : Stringizer::direction(facing - 1);
		}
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

	QString stringizeControlVars(const lcf::rpg::EventCommand& com)
	{
		const Parameters p{com};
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
}
