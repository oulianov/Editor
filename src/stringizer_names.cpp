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
#include "common/filefinder.h"
#include "core.h"
#include "model/game_setup.h"
#include "model/maniac_expression.h"
#include <lcf/rpg/database.h>
#include <lcf/rpg/event.h>
#include <algorithm>
#include <cstdlib>
#include <span>
#include <string>
#include <vector>

// The names of the entries of the game, and the values the lines of the
// commands write alike

namespace
{
	/** What Stringizer::Scope set: null, the project's database, the events of the map shown */
	const lcf::rpg::Database* scoped_database = nullptr;
	const std::vector<lcf::rpg::Event>* scoped_events = nullptr;

	/** The name of the entry id (from 1) of a list of the database */
	template <typename Entry>
	QString nameIn(const std::vector<Entry>& entries, int id)
	{
		if (id < 1 || id > static_cast<int>(entries.size()))
			return QString("<%1?>").arg(id);
		return ToQString(entries[static_cast<size_t>(id) - 1].name);
	}
}

namespace StringizerParts
{
	const lcf::rpg::Database& database()
	{
		return scoped_database ? *scoped_database : core().project()->database();
	}

	QString variable(int id, bool show_name)
	{
		if (show_name)
			return QString("V[%1:%2]").arg(Stringizer::idNumber(id)).arg(Stringizer::varName(id));
		else
			return QString("V[%1]").arg(Stringizer::idNumber(id));
	}

	QString stringVariable(int id)
	{
		return QString("T[%1:%2]").arg(Stringizer::idNumber(id)).arg(Stringizer::stringVarName(id));
	}

	QString valueOrVariable(bool is_variable, int value)
	{
		return is_variable ? variable(value)
						   : QString::number(value);
	}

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

	QString textOr(int mode, int id, const QString& text)
	{
		switch (mode)
		{
		case 0:
			return text;
		case 1:
			return stringVariable(id);
		case 2:
			return QString("T[%1]").arg(variable(id));
		default:
			return "?";
		}
	}

	QString fileName(const lcf::DBString& name)
	{
		return FileFinder::ShownName(ToQString(name));
	}

	QString maniacString(int mode, int value, const QString& text)
	{
		return textOr(mode, value, "\"" + text.section('\n', 0, 0).section('\r', 0, 0) + "\"");
	}

	QString map(int id)
	{
		return QString("%1").arg(Stringizer::idNumber(id)) + ":" + Stringizer::mapName(id);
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

	QString choiceName(const QStringList& names, int value)
	{
		return value >= 0 && value < names.size() && !names[value].isEmpty() ? names[value] : Stringizer::tr("Unknown");
	}
}

namespace Stringizer
{
	using StringizerParts::database;

	Scope::Scope(const lcf::rpg::Database* database, const std::vector<lcf::rpg::Event>* events) :
		m_previousDatabase(scoped_database),
		m_previousEvents(scoped_events)
	{
		scoped_database = database;
		scoped_events = events;
	}

	Scope::~Scope()
	{
		scoped_database = m_previousDatabase;
		scoped_events = m_previousEvents;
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
		return isSelf(id) ? tr("Self variable %1").arg(-static_cast<qint64>(id)) : nameIn(database().variables, id);
	}

	QString stringVarName(int id)
	{
		return isSelf(id) ? tr("Self string variable %1").arg(-static_cast<qint64>(id)) : nameIn(database().maniac_string_variables, id);
	}

	QString switchName(int id)
	{
		return isSelf(id) ? tr("Self switch %1").arg(-static_cast<qint64>(id)) : nameIn(database().switches, id);
	}

	QString itemName(int id)
	{
		return nameIn(database().items, id);
	}

	QString heroName(int id)
	{
		return nameIn(database().actors, id);
	}

	QString className(int id)
	{
		return nameIn(database().classes, id);
	}

	QString stateName(int id)
	{
		return nameIn(database().states, id);
	}

	QString skillName(int id)
	{
		return nameIn(database().skills, id);
	}

	QString battleCommandName(int id)
	{
		return nameIn(database().battlecommands.commands, id);
	}

	QString animationName(int id)
	{
		return nameIn(database().animations, id);
	}

	QString conditionName(int id)
	{
		return stateName(id);
	}

	QString eventName(int id)
	{
		if (!scoped_events)
			return ToQString(core().currentMapEvent(id)->name);
		const auto found = std::find_if(scoped_events->begin(), scoped_events->end(), [id](const auto& event) { return event.ID == id; });
		// an event not on the map: as currentMapEvent names it
		return found == scoped_events->end() ? QStringLiteral("<?>") : ToQString(found->name);
	}

	QString commonEventName(int id)
	{
		return nameIn(database().commonevents, id);
	}

	QString troopName(int id)
	{
		return nameIn(database().troops, id);
	}

	QString terrainName(int id)
	{
		return nameIn(database().terrains, id);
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
			return text + QString(": %1, %2").arg(StringizerParts::fileName(move.parameter_string)).arg(move.parameter_a + 1);
		case Code::play_sound_effect:
			return text + ": " + StringizerParts::fileName(move.parameter_string);
		default:
			return text;
	}
}
