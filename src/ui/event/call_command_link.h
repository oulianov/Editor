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

#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariantList>
#include <QtQmlIntegration>
#include "qmlbinding/command_edit_session.h"

/**
 * What the window of Call Command (CallCommandEditor.qml) shows of the
 * command called, and its conversions (CallCommand), on the Call Command of
 * its session:
 *
 *   Ez.CallCommandLink { id: link; session: root.session }
 */
class CallCommandLink : public QObject
{
	Q_OBJECT
	QML_ELEMENT
	Q_PROPERTY(CommandEditSession* session READ session WRITE setSession NOTIFY sessionChanged)
	/** The commands that can be called in the game: {value: the code, text: "11110: Show Picture"} */
	Q_PROPERTY(QVariantList commands READ commands CONSTANT)
	/** What each value written in the command is in the command called:
	 *  {name, meaning, details} (CallCommand::Parameter) */
	Q_PROPERTY(QVariantList parameters READ parameters NOTIFY changed)
	/** Why the command called cannot be written instead ("": it can) */
	Q_PROPERTY(QString convertReason READ convertReason NOTIFY changed)
	/** Why the commands copied cannot be loaded ("": one of them can) */
	Q_PROPERTY(QString loadReason READ loadReason CONSTANT)

public:
	explicit CallCommandLink(QObject* parent = nullptr);

	CommandEditSession* session() const;
	void setSession(CommandEditSession* session);
	QVariantList commands() const;
	QVariantList parameters() const;
	QString convertReason() const;
	QString loadReason() const;

	/** A code as commands has it, also one that is not there ("1234: Unknown command") */
	Q_INVOKABLE QString codeText(int code) const;
	/** The first command copied in a list that can be called: its code, its
	 *  string (a text) and its parameters (constants) into the Call Command */
	Q_INVOKABLE bool loadCopied();

signals:
	void sessionChanged();
	/** The Call Command, or the names of the database */
	void changed();

private:
	/** The database the names are read from (null: the project's) */
	const lcf::rpg::Database* database() const;

	QPointer<CommandEditSession> m_session;
};
