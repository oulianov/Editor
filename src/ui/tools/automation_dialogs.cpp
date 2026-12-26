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

#include "automation_commands.h"
#include "core.h"
#include "common/logging.h"
#include "model/project.h"
#include "qmlbinding/qml_dialog_service.h"
#include "qmlbinding/pickers.h"
#include "ui/shell/qml_shell.h"
#include <QMetaEnum>
#include <QPointer>
#include <QQuickWindow>
#include <functional>

namespace {

/**
 * A window that asks something, over the window in front; what it is answered
 * is kept for expect-answer. Queued: the window waits for its answer, the
 * script goes on in it.
 */
bool ask(Automation& script, const std::function<void(QWindow*)>& question) {
	QPointer<QWindow> over = AutomationQuickDriver::frontWindow();
	if (!over) {
		over = script.window().handle();
	}
	script.setAnswer(QStringLiteral("(waiting)"));
	QMetaObject::invokeMethod(&script, [&script, question, over] {
		question(over);
		qCInfo(lcAutomation).noquote() << "answer:" << script.answer();
	}, Qt::QueuedConnection);
	return true;
}

// a question of the QML DialogService, as a controller asks it
bool dialogService(Automation& script, const QStringList& args) {
	const QString& kind = args[1];
	const bool stale = kind == "stale" || kind == "stale-no-reload";
	const bool question = kind == "question" || kind == "question-cancel";
	const bool message = kind == "information" || kind == "warning" || kind == "error";
	if (!stale && ((!question && !message) || args.size() != 4)) {
		return script.usage();
	}
	return ask(script, [&script, args](QWindow* over) {
		QmlDialogService dialogs(over);
		const QString& kind = args[1];
		if (kind.startsWith(QLatin1String("stale"))) {
			const StaleChoice choice = dialogs.askStale(args[2], kind == "stale", args.mid(3));
			script.setAnswer(choice == StaleChoice::Reload ? QStringLiteral("reload")
				: choice == StaleChoice::Overwrite ? QStringLiteral("overwrite") : QStringLiteral("cancel"));
		} else if (kind.startsWith(QLatin1String("question"))) {
			const auto answer = dialogs.question(args[2], args[3], kind == "question-cancel"
				? DialogService::Buttons::YesNoCancel : DialogService::Buttons::YesNo);
			script.setAnswer(answer == DialogService::Answer::Yes ? QStringLiteral("yes")
				: answer == DialogService::Answer::No ? QStringLiteral("no") : QStringLiteral("cancel"));
		} else {
			if (kind == "information") {
				dialogs.information(args[2], args[3]);
			} else if (kind == "warning") {
				dialogs.warning(args[2], args[3]);
			} else {
				dialogs.error(args[2], args[3]);
			}
			script.setAnswer(QStringLiteral("ok"));
		}
	});
}

// The pickers as the windows open them (Pickers), over the window in front;
// their answer for expect-answer: the choice, or cancel

bool pickFile(Automation& script, const QStringList& args) {
	return ask(script, [&script, args](QWindow* over) {
		Pickers::FileRequest request;
		request.folder = args[1];
		bool ok = false;
		const int preview = QMetaEnum::fromType<Pickers::Preview>().keyToValue(args[2].toLatin1(), &ok);
		request.preview = ok ? static_cast<Pickers::Preview>(preview) : Pickers::Preview::Image;
		// NAME and INDEX, then the settings of a sound as in the data
		// (volume=81...)
		QStringList positional;
		for (const QString& arg : args.mid(3)) {
			const QString key = arg.section(u'=', 0, 0);
			const int value = arg.section(u'=', 1).toInt();
			if (!arg.contains(u'=')) {
				positional << arg;
			} else if (key == QLatin1String("fadein")) {
				request.current.fadeIn = value;
			} else if (key == QLatin1String("volume")) {
				request.current.volume = value;
			} else if (key == QLatin1String("tempo")) {
				request.current.tempo = value;
			} else if (key == QLatin1String("balance")) {
				request.current.balance = value;
			}
		}
		request.current.name = positional.value(0);
		request.current.index = positional.value(1).toInt();
		auto text = [](const Pickers::FileChoice& choice) {
			return QStringList{choice.name, QString::number(choice.index), QString::number(choice.direction),
				QString::number(choice.pattern), QString::number(choice.hue), QString::number(choice.fadeIn),
				QString::number(choice.volume), QString::number(choice.tempo), QString::number(choice.balance)}.join(u':');
		};
		bool applied = false;
		// Apply: the choice given while the picker stays
		const auto choice = Pickers::pickFile(over, request, [&](const Pickers::FileChoice& given) {
			applied = true;
			script.setAnswer(QStringLiteral("applied:") + text(given));
		});
		if (choice) {
			script.setAnswer(text(*choice));
		} else if (!applied) {
			script.setAnswer(QStringLiteral("cancel"));
		}
	});
}

bool pickEntry(Automation& script, const QStringList& args) {
	return ask(script, [&script, args](QWindow* over) {
		if (!core().project()) {
			return;
		}
		Pickers::EntryRequest request;
		request.list = args[1];
		request.id = args[2].toInt();
		request.none = args.value(3) == QLatin1String("none");
		const auto id = Pickers::pickEntry(over, core().project()->projectData(), request);
		script.setAnswer(id ? QString::number(*id) : QStringLiteral("cancel"));
	});
}

// MAP X Y [DIRECTION] [fixed]; its answer map:x:y:direction
bool pickLocation(Automation& script, const QStringList& args) {
	Pickers::LocationRequest request;
	request.current = {args[1].toInt(), args[2].toInt(), args[3].toInt(), 0};
	for (const QString& arg : args.mid(4)) {
		if (arg == QLatin1String("fixed")) {
			request.fixedMap = true;
		} else {
			request.facing = true;
			request.current.direction = arg.toInt();
		}
	}
	return ask(script, [&script, request](QWindow* over) {
		const auto chosen = Pickers::pickLocation(over, request);
		script.setAnswer(chosen ? QStringLiteral("%1:%2:%3:%4").arg(chosen->map).arg(chosen->x).arg(chosen->y).arg(chosen->direction)
			: QStringLiteral("cancel"));
	});
}

bool expectAnswer(Automation& script, const QStringList& args) {
	if (script.answer() != args[1]) {
		script.fail(QStringLiteral("the answer is \"%1\", not \"%2\"").arg(script.answer(), args[1]));
		return false;
	}
	return true;
}

}

std::span<const AutomationCommand> AutomationCommands::dialogs() {
	static const AutomationCommand commands[] = {
		{"dialog-service", "stale/stale-no-reload WHAT [CONFLICT]..., question/question-cancel/information/warning/error TITLE TEXT", 2, -1, dialogService},
		{"pick-file", "FOLDER PREVIEW [NAME [INDEX]] [SETTING=VALUE...]", 2, -1, pickFile},
		{"pick-entry", "LIST ID [none]", 2, 3, pickEntry},
		{"pick-location", "MAP X Y [DIRECTION] [fixed]", 3, 5, pickLocation},
		{"expect-answer", "VALUE", 1, 1, expectAnswer},
	};
	return commands;
}
