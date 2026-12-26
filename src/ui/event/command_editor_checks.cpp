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

// The checks of the automation: the editor of every command is made, and
// its OK leaves a command as it was
#include "command_editor_registry.h"
#include "common/dbstring.h"
#include "model/command_schema.h"
#include "model/event_command_defaults.h"
#include "qmlbinding/command_edit_session.h"
#include "qmlbinding/qml_host.h"
#include "qmlbinding/qml_engine.h"

#include <QCoreApplication>
#include <QHash>
#include <QPointer>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQuickItem>
#include <QQuickWindow>
#include <algorithm>
#include <functional>

namespace {
using Code = lcf::rpg::EventCommand::Code;
using Command = lcf::rpg::EventCommand;

/** While it lives, gives the warnings of QML */
class WarningCollector {
public:
	explicit WarningCollector(std::function<void(const QString&)> add) {
		QQmlEngine* engine = QmlEngine::instance();
		m_connection = QObject::connect(engine, &QQmlEngine::warnings, engine, [add = std::move(add)](const QList<QQmlError>& errors) {
			for (const auto& error : errors) {
				add(error.toString());
			}
		});
	}
	~WarningCollector() {
		QObject::disconnect(m_connection);
	}
	WarningCollector(const WarningCollector&) = delete;
	WarningCollector& operator=(const WarningCollector&) = delete;

private:
	QMetaObject::Connection m_connection;
};

/** The editor as CommandEditorWindow makes it, in an item of its own (a
 *  window per command takes far longer); nullptr: not made */
QObject* makeEditor(const QString& type, CommandEditSession* session) {
	static QHash<QString, QQmlComponent*> components;
	static QQuickItem* body = new QQuickItem;
	QQmlEngine* engine = QmlEngine::instance();
	QQmlComponent*& component = components[type];
	if (!component) {
		component = new QQmlComponent(engine, QStringLiteral("org.easyrpg.editor"), type, engine);
	}
	QObject* editor = component->isReady() ? component->beginCreate(engine->rootContext()) : nullptr;
	if (editor) {
		component->setInitialProperties(editor, {{QStringLiteral("session"), QVariant::fromValue(session)}});
		if (auto* item = qobject_cast<QQuickItem*>(editor)) {
			item->setParentItem(body);
		}
		component->completeCreate();
	}
	return editor;
}

/** A command for a log: its code, indent, parameters and string */
QString describe(const Command& command) {
	QStringList numbers;
	for (const int32_t one : command.parameters) {
		numbers << QString::number(one);
	}
	return QStringLiteral("%1 (indent %2) [%3] \"%4\"").arg(command.code).arg(command.indent)
		.arg(numbers.join(QStringLiteral(", ")), ToQString(command.string));
}

bool same(const Command& a, const Command& b) {
	return a.code == b.code && a.indent == b.indent && a.string == b.string && a.parameters == b.parameters;
}

/** The lines that differ, one text per line */
QStringList differences(const std::vector<Command>& before, const std::vector<Command>& after) {
	QStringList lines;
	auto text = [](const std::vector<Command>& list, size_t i) { return i < list.size() ? describe(list[i]) : QStringLiteral("none"); };
	for (size_t i = 0; i < std::max(before.size(), after.size()); ++i) {
		if (i >= before.size() || i >= after.size() || !same(before[i], after[i])) {
			lines << QStringLiteral("line %1: %2 -> %3").arg(i).arg(text(before, i), text(after, i));
		}
	}
	return lines;
}
}

QStringList CommandEditorRegistry::checkEditors(ProjectData& project) {
	QStringList problems;
	QString current;
	const WarningCollector warnings([&](const QString& warning) {
		problems << QStringLiteral("%1: %2").arg(current, warning);
	});
	for (const auto& tag : Command::kCodeTags) {
		const auto code = static_cast<Code>(tag.value);
		const QString type = editorOf(code);
		if (type.isEmpty()) {
			continue;
		}
		current = QStringLiteral("%1 (%2)").arg(QString::fromLatin1(tag.name), type);
		// a command too special for a form has its own editor
		const CommandSchema::Schema* schema = CommandSchema::find(code);
		if (schema && schema->custom && handWrittenEditorOf(code).isEmpty()) {
			problems << current + QStringLiteral(": no hand-written editor");
		}
		const std::vector<Command> commands = EventCommandDefaults::make(code);
		Context context;
		// the battle versions in a battle
		context.battle = QString::fromLatin1(tag.name).endsWith(QLatin1String("_B"));
		context.isNew = true;
		const auto session = makeSession(nullptr, project, commands, 0, context, false, nullptr);
		// deleted once hidden
		QPointer<QQuickWindow> window = QmlHost::open(QStringLiteral("CommandEditorWindow"), nullptr, {
			{QStringLiteral("session"), QVariant::fromValue(session.get())},
			{QStringLiteral("editorType"), type},
		});
		if (!window || !window->property("editor").value<QObject*>()) {
			problems << current + QStringLiteral(": not made");
		}
		if (window) {
			// drawn once: its layout settles
			window->grabWindow();
			window->close();
		}
		// the window and what its editor left go before the session
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	}
	return problems;
}

QStringList CommandEditorRegistry::checkRoundTrip(ProjectData& project, const std::vector<Command>& commands, int index,
	const Context& context)
{
	const Command& command = commands[static_cast<size_t>(index)];
	const auto code = static_cast<Code>(command.code);
	const QString type = editorOf(code);
	// Teleport: a picker of a location, nothing to read back
	if (type.isEmpty() || code == Code::Teleport) {
		return {};
	}
	QStringList problems;
	const WarningCollector warnings([&](const QString& warning) { problems << warning; });

	// the session of run(), on the window OK would close
	std::vector<Command> result;
	auto* session = makeSession(nullptr, project, commands, index, context, false, &result).release();
	const QPointer<QObject> editor = makeEditor(type, session);
	if (!editor) {
		problems << QStringLiteral("the editor %1 is not made").arg(type);
	} else {
		// OK of CommandEditorWindow: the editor's own check, then the session's
		QVariant ready = true;
		if (editor->metaObject()->indexOfMethod("accept()") >= 0) {
			QMetaObject::invokeMethod(editor, "accept", Q_RETURN_ARG(QVariant, ready));
		}
		if (!ready.toBool() || !session->accept()) {
			problems << QStringLiteral("OK refused");
		} else {
			problems << differences(commands, result);
		}
	}
	// the editor and what it left go before the session
	delete editor;
	session->deleteLater();
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	return problems;
}
