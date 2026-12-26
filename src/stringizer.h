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

#include <lcf/rpg/movecommand.h>

#include <QString>
#include <vector>
#include <lcf/rpg/eventcommand.h>

namespace lcf::rpg {
	class Database;
	class Event;
}
#include <qcoreapplication.h>

namespace Stringizer {
#ifdef PLEASE_HELP_LINGUIST
	/*
	 * NOTE: We need to help linguist, macro name is totally made up.
	 * See comment at top of source file for reasoning.
	 */
	Q_DECLARE_TR_FUNCTIONS(Stringizer)
#else
	// This is normally copied from qcoreapplication.h by the macro...
	static inline QString tr(const char *sourceText, const char *disambiguation = nullptr, int n = -1)
	{
		return QCoreApplication::translate("Stringizer", sourceText, disambiguation, n);
	}
#endif
	QString stringize(const lcf::rpg::EventCommand& com);

	/**
	 * While it lives, the names of the lines are read from this database (a
	 * database window's copy: the entries made or renamed there, before
	 * Apply), not from the project's, and those of the events from events
	 * (the map of the commands), not from the map shown; null: the
	 * project's, the map shown
	 */
	class Scope
	{
	public:
		explicit Scope(const lcf::rpg::Database* database, const std::vector<lcf::rpg::Event>* events = nullptr);
		~Scope();
		Scope(const Scope&) = delete;
		Scope& operator=(const Scope&) = delete;
	private:
		const lcf::rpg::Database* m_previousDatabase;
		const std::vector<lcf::rpg::Event>* m_previousEvents;
	};
	/** A Scope of the database alone */
	using DatabaseScope = Scope;

	// Common stringize operations
	/** An id as the lines and the boxes show it: 0012, -0001 */
	QString idNumber(int id);
	/** A switch, variable or string variable of the event itself: in the
	 *  games of the Maniac Patch, -1 is its first one, -2 its second one... */
	bool isSelf(int id);
	/** The names of the variables, string variables and switches; "Self
	 *  variable 1" for -1 (isSelf) */
	QString varName(int id);
	/** The name of a string variable of the Maniac Patch (T[id]) */
	QString stringVarName(int id);
	QString switchName(int id);
	QString itemName(int id);
	QString heroName(int id);
	QString className(int id);
	QString stateName(int id);
	QString skillName(int id);
	QString battleCommandName(int id);
	QString animationName(int id);
	QString conditionName(int id);
	QString eventName(int id);
	QString commonEventName(int id);
	QString troopName(int id);
	QString terrainName(int id);
	QString mapName(int id);
	QString direction(int id);
	QString moveCommand(int id);
	/** A move of a move route, with its switch, graphic or sound */
	QString moveCommand(const lcf::rpg::MoveCommand& move);
	QString eraseTransitionName(int id);
	QString showTransitionName(int id);
}
