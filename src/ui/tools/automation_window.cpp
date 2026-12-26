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
#include "screenshot.h"
#include "core.h"
#include "common/dbstring.h"
#include "common/editor_settings.h"
#include "common/logging.h"
#include "controller/action_catalog.h"
#include "controller/project_controller.h"
#include "model/editor_update.h"
#include "model/project.h"
#include "qmlbinding/project_data_gadget.h"
#include "qmlbinding/qml_host.h"
#include "qmlbinding/resource_windows.h"
#include "ui/map/map_canvas_host.h"
#include "qmlbinding/qml_engine.h"
#include "ui/shell/qml_shell.h"
#include <QEventLoop>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSet>
#include <QTimer>
#include <memory>

namespace {

bool qmlSmoke(Automation& script, const QStringList& args) {
	const QString& file = args[1];
	// The QML stack of the interface in one window (Kirigami, Breeze, a dock
	// of KDDockWidgets, the project's data): it must load, show the first
	// hero of the project and draw something
	QQmlApplicationEngine* engine = QmlEngine::instance();
	auto* project_data = engine->singletonInstance<ProjectDataGadget*>(
		QStringLiteral("org.easyrpg.editor"), QStringLiteral("ProjectData"));
	if (project_data && core().project()) {
		project_data->setProjectData(&core().project()->projectData());
	}
	QQmlComponent component(engine, QStringLiteral("org.easyrpg.editor"), QStringLiteral("SmokeWindow"));
	std::unique_ptr<QObject> object(component.create());
	auto* window = qobject_cast<QQuickWindow*>(object.get());
	if (!window) {
		script.fail("the QML window could not be made: " + component.errorString());
		return false;
	}
	window->show();
	// the first frame, drawn by the render loop
	QEventLoop loop;
	QObject::connect(window, &QQuickWindow::frameSwapped, &loop, &QEventLoop::quit);
	QTimer::singleShot(5000, &loop, &QEventLoop::quit);
	loop.exec();
	const QImage image = window->grabWindow();
	window->close();

	QSet<QRgb> colors;
	for (int y = 0; y < image.height() && colors.size() < 3; y += 7) {
		for (int x = 0; x < image.width() && colors.size() < 3; x += 7) {
			colors.insert(image.pixel(x, y));
		}
	}
	if (image.isNull() || colors.size() < 3) {
		script.fail("the QML window drew nothing");
		return false;
	}
	if (!image.save(file)) {
		script.fail("cannot save " + file);
		return false;
	}
	auto* hero = window->findChild<QObject*>(QStringLiteral("smokeHero"));
	const QString name = hero ? hero->property("text").toString() : QString();
	const QString expected = core().project() && !core().project()->database().actors.empty()
		? ToQString(core().project()->database().actors.front().name) : QString();
	if (name != expected) {
		script.fail(QString("the QML window shows the hero \"%1\", not \"%2\"").arg(name, expected));
		return false;
	}
	// the other way: a name given to the field is in the data and shown
	// (in memory only; put back)
	auto* field = window->findChild<QObject*>(QStringLiteral("smokeHeroField"));
	if (!field) {
		script.fail("the QML window has no field of the hero's name");
		return false;
	}
	if (!expected.isEmpty()) {
		const QString renamed = expected + QStringLiteral(" (QML)");
		field->setProperty("value", renamed);
		const QString in_data = ToQString(core().project()->database().actors.front().name);
		const QString shown = hero->property("text").toString();
		field->setProperty("value", expected);
		if (in_data != renamed || shown != renamed) {
			script.fail(QString("the name given to the QML field is \"%1\" in the data, \"%2\" in the window").arg(in_data, shown));
			return false;
		}
	}
	qCInfo(lcAutomation).noquote() << QString("QML window: style %1, %2x%3, hero \"%4\" (read and written)")
		.arg(QQuickStyle::name()).arg(image.width()).arg(image.height()).arg(name);
	return true;
}

// a window of the QML module, over the main window (tests of its
// controls), with its properties: list=switches
bool qmlOpen(Automation& script, const QStringList& args) {
	QVariantMap properties;
	for (const QString& arg : args.mid(2)) {
		const qsizetype equals = arg.indexOf(u'=');
		if (equals <= 0) {
			return script.usage();
		}
		properties.insert(arg.left(equals), arg.mid(equals + 1));
	}
	return QmlHost::open(args[1], script.window().handle(), properties) != nullptr;
}

// macOS's application menu, which no picture shows: the item of an
// action with its role in the native menu bar (quit, about,
// preferences, application: a copy there), the action in a menu of
// the window's menu bar too, then chosen from the native one
bool menuRole(Automation& script, const QStringList& args) {
	QmlShell* shell = &script.window();
	QQuickWindow* window = shell->window();
	if (!window) {
		script.fail("menu-role checks the QML main window");
		return false;
	}
	const QString& name = args[1];
	const QString& role = args[2];
	using Role = ActionCatalog::MenuRole;
	const Role expected = role == "quit" ? Role::Quit : role == "about" ? Role::About
		: role == "preferences" ? Role::Preferences : role == "updates" ? Role::Updates : Role::None;
	if (!shell->actions()->contains(name) || shell->actions()->menuRole(name) != expected) {
		script.fail(QString("the catalog gives %1 no role %2").arg(name, role));
		return false;
	}
	QVariant places;
	QMetaObject::invokeMethod(window, "menuPlaces", Q_RETURN_ARG(QVariant, places), Q_ARG(QVariant, name), Q_ARG(QVariant, role));
	const QVariantMap found = places.toMap();
	if (!found.value("native").toBool()) {
		script.fail(QString("no item of %1 with the role %2 in the native menu bar").arg(name, role));
		return false;
	}
	if (found.value("menu").toString().isEmpty()) {
		script.fail(QString("%1 is in no menu of the menu bar").arg(name));
		return false;
	}
	qCInfo(lcAutomation).noquote() << QString("  %1 | %2 | %3%4").arg(name, role, found.value("menu").toString(),
		found.value("shown").toBool() ? QStringLiteral(" | shown by the platform") : QString());
	// queued: the window it opens must not block the script
	QMetaObject::invokeMethod(window, [window, name, role] {
		QMetaObject::invokeMethod(window, "triggerNativeItem", Q_ARG(QVariant, name), Q_ARG(QVariant, role));
	}, Qt::QueuedConnection);
	return true;
}

// a dock of the main window in a window of its own (or back), its state:
// docked, floating, closed
bool dock(Automation& script, const QStringList& args) {
	const QString& cmd = args[0];
	if (cmd == "float-dock" && args[2] != "on" && args[2] != "off") {
		return script.usage();
	}
	QString state;
	if (QQuickWindow* window = script.window().window()) {
		QVariant result;
		if (cmd == "float-dock")
			QMetaObject::invokeMethod(window, "setDockFloating", Q_RETURN_ARG(QVariant, result),
				Q_ARG(QVariant, args[1]), Q_ARG(QVariant, args[2] == "on"));
		else
			QMetaObject::invokeMethod(window, "dockState", Q_RETURN_ARG(QVariant, result), Q_ARG(QVariant, args[1]));
		state = result.typeId() == QMetaType::Bool ? (result.toBool() ? "ok" : "") : result.toString();
	}
	if (state.isEmpty()) {
		script.fail("no dock " + args[1]);
		return false;
	}
	if (cmd == "expect-dock" && state != args[2]) {
		script.fail(QString("the dock %1 is %2, not %3").arg(args[1], state, args[2]));
		return false;
	}
	return true;
}

// what the map tree of the main window shows
bool logTree(Automation& script, const QStringList&) {
	QObject* tree = script.window().window() ? script.window().window()->property("mapTree").value<QObject*>() : nullptr;
	QVariant text, dock;
	if (!tree || !QMetaObject::invokeMethod(tree, "automationState", Q_RETURN_ARG(QVariant, text))) {
		script.fail("no map tree");
		return false;
	}
	QMetaObject::invokeMethod(script.window().window(), "dockState", Q_RETURN_ARG(QVariant, dock), Q_ARG(QVariant, QStringLiteral("dockMapTree")));
	qCInfo(lcAutomation).noquote() << "map tree:" << dock.toString() << "|" << text.toString();
	return true;
}

// the QML map canvas and its palette on a map, in a window over the
// main one: the controller's document, its tab's when it is open
bool qmlMap(Automation& script, const QStringList& args) {
	int id = 0;
	if (!toInt(args[1], id)) {
		return script.usage();
	}
	auto* controller = script.window().projectController();
	if (!controller || !script.window().hasMap(id)) {
		script.fail(QString("no map %1").arg(id));
		return false;
	}
	return MapCanvasHost::open(*controller, id, script.window().handle()) != nullptr;
}

// the Editor updated itself to VERSION (its notes: NOTES, \n for a
// new line), then started again: What's New, once
bool installedUpdate(Automation& script, const QStringList& args) {
	EditorUpdates::Release release;
	release.version = args[1];
	release.notes = args.size() > 2 ? QString(args[2]).replace(QLatin1String("\\n"), QLatin1String("\n")) : QString();
	release.page = QUrl(QStringLiteral("https://github.com/oulianov/Editor/releases/tag/v") + args[1]);
	EditorUpdater::rememberInstalled(release);
	script.window().showWhatsNew();
	return true;
}

// as chosen in the Settings (the script's own): where the platform
// cannot show it (offscreen), Fusion's colors, with the icons drawn
// for them
bool colorScheme(Automation& script, const QStringList& args) {
	if (args[1] != "dark" && args[1] != "light" && args[1] != "system") {
		return script.usage();
	}
	EditorSettings::instance().setColorScheme(args[1]);
	return true;
}

bool openMap(Automation& script, const QStringList& args) {
	int id = 0;
	if (!toInt(args[1], id)) {
		return script.usage();
	}
	if (!script.window().hasMap(id)) {
		script.fail(QString("no map %1").arg(id));
		return false;
	}
	script.window().openScene(id);
	return true;
}

bool openEvent(Automation& script, const QStringList& args) {
	int map = 0, event = 0;
	if (!toInt(args[1], map) || !toInt(args[2], event)) {
		return script.usage();
	}
	if (!script.window().hasMap(map)) {
		script.fail(QString("no map %1").arg(map));
		return false;
	}
	// its map shown, then the event (modal)
	if (!script.window().editMapEvent(map, event)) {
		script.fail(QString("no event %1 on map %2").arg(event).arg(map));
		return false;
	}
	return true;
}

// an action of the main window, from a window over it too; with on or off: a
// checkable one checked or unchecked, whatever its state
bool action(Automation& script, const QStringList& args) {
	QmlShell& shell = script.window();
	const ActionCatalog* actions = shell.actions();
	const QString& name = args[1];
	if (!actions->contains(name)) {
		script.fail("no action " + name);
		return false;
	}
	if (!actions->isEnabled(name)) {
		script.fail("the action " + name + " is disabled");
		return false;
	}
	if (args.size() == 3) {
		if (!actions->isCheckable(name) || (args[2] != "on" && args[2] != "off")) {
			return script.usage();
		}
		if (actions->isChecked(name) != (args[2] == "on")) {
			shell.trigger(name, args[2] == "on");
		}
		return true;
	}
	// queued: an action opening a dialog must not block the script
	QMetaObject::invokeMethod(&shell, [&shell, name] { shell.actions()->trigger(name); }, Qt::QueuedConnection);
	return true;
}

bool screenshot(Automation& script, const QStringList& args) {
	return !Screenshot::save(script.window().window(), args.value(1)).isEmpty();
}

// by id: map names can repeat; 0 is the project
bool selectMap(Automation& script, const QStringList& args) {
	int id = 0;
	if (!toInt(args[1], id)) {
		return script.usage();
	}
	if (!script.window().selectNode(id, true)) {
		script.fail(QString("no map %1 in the map tree").arg(id));
		return false;
	}
	return true;
}

// A drag and drop in the map tree: the map pressed, then dropped as
// its drag drops it
bool dropMap(Automation& script, const QStringList& args) {
	int id = 0, target = 0;
	if (!toInt(args[1], id) || !toInt(args[2], target)) {
		return script.usage();
	}
	if (args[3] != "above" && args[3] != "below" && args[3] != "on") {
		return script.usage();
	}
	const int position = args[3] == "above" ? 0 : args[3] == "below" ? 1 : 2;
	if (!script.window().canDrop(id, target, position)) {
		script.fail(QString("the tree refuses map %1 %2 %3").arg(args[1], args[3], args[2]));
		return false;
	}
	script.window().selectNode(id, true);
	return script.window().dropMap(id, target, position);
}

// the window of an image import (transparent colour, zoom), without
// the file chooser before it
bool importImageDialog(Automation& script, const QStringList& args) {
	return ResourceWindows::openImportImage(script.window().handle(), args[1]) != nullptr;
}

// tiles of the palette of the current layer (0: the first after the eraser row), W x H
bool palette(Automation& script, const QStringList& args) {
	int first = 0;
	if (!toInt(args[1], first)) {
		return script.usage();
	}
	int w = 1, h = 1;
	if (args.size() == 3 || (args.size() == 4 && (!toInt(args[2], w) || !toInt(args[3], h)))) {
		return script.usage();
	}
	const bool upper = core().layer() == Core::UPPER;
	std::vector<short> selection;
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			const int index = first + x + y * 6;
			selection.push_back(core().translate(upper ? index + 162 : index, SAMPLE));
		}
	}
	core().setSelection(selection, w, h);
	return true;
}

}

std::span<const AutomationCommand> AutomationCommands::window() {
	static const AutomationCommand commands[] = {
		{"qml-open", "TYPE [PROPERTY=VALUE]...", 1, -1, qmlOpen},
		{"menu-role", "ACTION quit/about/preferences/updates/application", 2, 2, menuRole},
		{"float-dock", "DOCK on/off", 2, 2, dock},
		{"expect-dock", "DOCK docked/floating/closed", 2, 2, dock},
		{"log-tree", "", 0, 0, logTree},
		{"qml-map", "ID", 1, 1, qmlMap},
		{"installed-update", "VERSION [NOTES]", 1, -1, installedUpdate},
		{"color-scheme", "dark/light/system", 1, 1, colorScheme},
		{"open-map", "ID", 1, 1, openMap},
		{"open-event", "MAP EVENT", 2, 2, openEvent},
		{"action", "NAME [on/off]", 1, 2, action},
		{"screenshot", "[FILE]", 0, 1, screenshot},
		{"qml-smoke", "FILE", 1, 1, qmlSmoke},
		{"select-map", "ID", 1, 1, selectMap},
		{"drop-map", "ID TARGET above/below/on", 3, 3, dropMap},
		{"import-image-dialog", "FILE", 1, 1, importImageDialog},
		{"palette", "INDEX [W H]", 1, 3, palette},
	};
	return commands;
}
