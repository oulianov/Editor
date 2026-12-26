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
#include "core.h"
#include "model/game_setup.h"
#include "model/move_route_codec.h"
#include <algorithm>
#include <initializer_list>
#include <utility>

// The lines of the commands of RPG Maker: the screen, pictures, movements,
// sounds, the map, the flow of the event, battles. The others: stringizer_rpgmaker.cpp
namespace StringizerParts
{
	namespace
	{
		QString tenthSeconds(int t)
		{
			return QString::number(t / 10.0, 'f', 1) + "s";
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

		// a monster of the troop (from 0), with the Maniac Patch from a variable or a pointer
		QString monster(int mode, int index)
		{
			return Stringizer::tr("Monster %1").arg(valueOr(mode, index, QString::number(index + 1)));
		}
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

	QString stringizeShowPicture(const lcf::rpg::EventCommand& com)
	{
		const Parameters p{com};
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
		const Parameters p{com};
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
		const int kind = parameter(com, 1);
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
		const Parameters parameter{com};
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

	QString stringizeCallCommonEvent(const lcf::rpg::EventCommand& com)
	{
		return Stringizer::tr("Call Common Event") + ": " + Stringizer::commonEventName(com.parameters[0]);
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
