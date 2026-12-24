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

#include "call_command_link.h"
#include "common/dbstring.h"
#include "model/call_command.h"
#include "model/event_command_list_model.h"
#include "model/project_data.h"
#include "stringizer.h"
#include <QCoreApplication>
#include <QVariantMap>

CallCommandLink::CallCommandLink(QObject* parent) : QObject(parent) {}

CommandEditSession* CallCommandLink::session() const
{
	return m_session;
}

void CallCommandLink::setSession(CommandEditSession* session)
{
	if (m_session == session) {
		return;
	}
	if (m_session) {
		disconnect(m_session, nullptr, this, nullptr);
	}
	m_session = session;
	if (session) {
		connect(session, &CommandEditSession::revisionChanged, this, &CallCommandLink::changed);
		connect(session, &CommandEditSession::projectChanged, this, &CallCommandLink::changed);
	}
	emit sessionChanged();
	emit changed();
}

const lcf::rpg::Database* CallCommandLink::database() const
{
	return m_session && m_session->project() ? &m_session->project()->database() : nullptr;
}

QVariantList CallCommandLink::commands() const
{
	QVariantList list;
	for (const auto code : CallCommand::callable()) {
		list.append(QVariantMap{{QStringLiteral("value"), static_cast<int>(code)},
			{QStringLiteral("text"), CallCommand::codeText(static_cast<int>(code))}});
	}
	return list;
}

QVariantList CallCommandLink::parameters() const
{
	QVariantList list;
	if (!m_session) {
		return list;
	}
	const Stringizer::DatabaseScope names(database());
	for (const auto& one : CallCommand::parameters(m_session->command())) {
		list.append(QVariantMap{{QStringLiteral("name"), one.name}, {QStringLiteral("meaning"), one.meaning},
			{QStringLiteral("details"), one.details}});
	}
	return list;
}

QString CallCommandLink::convertReason() const
{
	const Stringizer::DatabaseScope names(database());
	return m_session ? CallCommand::whyNotCommand(m_session->command()) : QString();
}

QString CallCommandLink::loadReason() const
{
	const auto& copied = EventCommandListModel::copiedLines();
	if (copied.empty()) {
		return QCoreApplication::translate("ManiacCommandWidget", "No command is copied: copy one in a list of commands first");
	}
	// the reason of the only one, else none of them
	return CallCommand::firstCallable(copied) >= 0 ? QString()
		: QCoreApplication::translate("ManiacCommandWidget", "None of the commands copied can be called");
}

QString CallCommandLink::codeText(int code) const
{
	return CallCommand::codeText(code);
}

bool CallCommandLink::loadCopied()
{
	const auto& copied = EventCommandListModel::copiedLines();
	const int index = CallCommand::firstCallable(copied);
	if (!m_session || index < 0) {
		return false;
	}
	const auto call = CallCommand::toCall(copied[static_cast<size_t>(index)]);
	QVariantList parameters;
	for (const int32_t one : call.parameters) {
		parameters.append(one);
	}
	return m_session->set(QStringLiteral("/parameters"), parameters)
		&& m_session->set(QStringLiteral("/string"), ToQString(call.string));
}
