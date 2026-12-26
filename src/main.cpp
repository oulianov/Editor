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

#include "core.h"

#ifndef EDITOR_VERSION
#define EDITOR_VERSION "dev"
#endif
#include "common/translations.h"
#include "common/editor_settings.h"
#include "model/editor_update.h"
#include "ui/shell/qml_shell.h"
#include "ui/tools/automation.h"
#include "ui/tools/screenshot.h"
#include <algorithm>
#include <QGuiApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QLibraryInfo>
#include <QLoggingCategory>
#include <QSettings>
#include <QDebug>
#include <QQuickStyle>
#include <QStyleHints>

int main(int argc, char *argv[]) {
	// whose settings are read: before the application, for the scale
	QCoreApplication::setApplicationName("EasyRPG Editor");
	QCoreApplication::setOrganizationName("EasyRPG");
	QCoreApplication::setOrganizationDomain("easyrpg.org");
	// The scale of every window chosen in the Settings (texts, icons,
	// controls): Qt reads it once, when the application is made. Not for a
	// script (its own settings, the defaults), nor over a QT_SCALE_FACTOR given
	// by the user: one this program set itself (EASYRPG_EDITOR_SCALE, kept by
	// the Editor it starts after an update) is set again from the Settings
	const bool scripted = std::any_of(argv + 1, argv + argc, [](const char* argument) {
		return QByteArrayView(argument).startsWith("--script");
	});
	if (!scripted && (!qEnvironmentVariableIsSet("QT_SCALE_FACTOR") || qEnvironmentVariableIsSet("EASYRPG_EDITOR_SCALE"))) {
		const int percent = QSettings().value(QLatin1String(INTERFACE_SCALE_KEY), 100).toInt();
		if (percent != 100 && percent >= 50 && percent <= 300) {
			qputenv("QT_SCALE_FACTOR", QByteArray::number(percent / 100.0));
			qputenv("EASYRPG_EDITOR_SCALE", "1");
		} else {
			qunsetenv("QT_SCALE_FACTOR");
			qunsetenv("EASYRPG_EDITOR_SCALE");
		}
	}
	QGuiApplication app(argc, argv);
	// Tab goes through every control (buttons, check boxes, lists...), as in
	// RPG Maker 2003's windows, on macOS too (where it only reaches the
	// fields and lists unless the system's keyboard navigation is on)
	QGuiApplication::styleHints()->setTabFocusBehavior(Qt::TabFocusAllControls);
	// The QML interface: KDE's Breeze style, as upstream (Qt's Fusion when it
	// is missing). Kirigami.Theme follows the system palette through
	// Kirigami's own styles/org.kde.desktop/Theme.qml, static Kirigami (vcpkg)
	// or not: Breeze's Kirigami platform plugin, which needs KDE's colour
	// schemes, is left out (builds/vcpkg_overlay/qqc2-breeze-style). No
	// KIRIGAMI_FORCE_STYLE: it would look for a Theme.qml of Breeze, which
	// has none, and fall back to fixed colours
	if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
		QQuickStyle::setStyle(QStringLiteral("org.kde.breeze"));
	}
	QQuickStyle::setFallbackStyle(QStringLiteral("Fusion"));
#if defined(EDITOR_KDE_PLUGIN_DIR)
	// the Kirigami platform plugin of Breeze, outside Qt's folders: a build
	// that runs from its build folder (a packaged one has it with Qt's plugins)
	if (!QDir(QLibraryInfo::path(QLibraryInfo::PluginsPath) + QStringLiteral("/kf6/kirigami")).exists()) {
		QCoreApplication::addLibraryPath(QStringLiteral(EDITOR_KDE_PLUGIN_DIR));
	}
#endif
	// the shortcuts beside the actions of right-click menus too, as on
	// Windows and Linux (macOS hides them by default)
	QCoreApplication::setAttribute(Qt::AA_DontShowShortcutsInContextMenus, false);

	app.setApplicationVersion(QStringLiteral(EDITOR_VERSION));

	// a project folder on the command line, else the last opened project
	QCommandLineParser parser;
	parser.setApplicationDescription("EasyRPG Editor");
	parser.addHelpOption();
	parser.addPositionalArgument("project", QCoreApplication::translate("main", "Project folder to open (EasyRPG or RPG Maker 2000/2003)."), "[project]");
	QCommandLineOption verbose_option("verbose",
		QCoreApplication::translate("main", "Log the details of what the Editor does."));
	QCommandLineOption language_option("language",
		QCoreApplication::translate("main", "Language of the Editor (en, fr, de...), instead of the one chosen in the Editor."),
		"code");
	parser.addOption(language_option);
	parser.addOption(verbose_option);
	QCommandLineOption script_option("script",
		QCoreApplication::translate("main", "Run the Editor commands of <file> and quit, for tests and screenshots (see docs/Automation.adoc)."),
		"file");
	parser.addOption(script_option);
	parser.process(app);

	// The details only on request
	QLoggingCategory::setFilterRules(parser.isSet(verbose_option)
		? QStringLiteral("editor.*.debug=true")
		: QStringLiteral("editor.*.debug=false"));

	const bool automation = parser.isSet(script_option);
	if (automation) {
		// Each script starts from the default settings, in its own file: runs
		// in parallel do not see each other's, nor the user's (last project,
		// window sizes...); only the RTP folders are the user's (with their
		// defaults and the games' choices)
		QVariantMap rtp;
		for (const QString& key : EditorSettings::rtpKeys()) {
			if (QSettings().contains(key)) {
				rtp.insert(key, QSettings().value(key));
			}
		}
		const QString settings_dir = QDir::temp().filePath(
			QStringLiteral("easyrpg-editor-script-%1").arg(QCoreApplication::applicationPid()));
		QDir(settings_dir).removeRecursively();
		QSettings::setDefaultFormat(QSettings::IniFormat);
		QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings_dir);
		for (auto it = rtp.cbegin(); it != rtp.cend(); ++it) {
			QSettings().setValue(it.key(), it.value());
		}
		// $SCRIPT_DIR in the commands of the script (Automation)
		qputenv("EASYRPG_EDITOR_SCRIPT_DIR", settings_dir.toLocal8Bit());
		// the Players a script downloads are its own too (Launchers::folder)
		if (!qEnvironmentVariableIsSet("EASYRPG_EDITOR_LAUNCHER_DIR")) {
			qputenv("EASYRPG_EDITOR_LAUNCHER_DIR", QDir(settings_dir).filePath(QStringLiteral("launchers")).toLocal8Bit());
		}
	}

	// the windows light or dark as chosen in the Settings (the system's by
	// default), with the icons drawn for them, before the first one opens
	EditorSettings::instance().applyColorScheme();

	// load translations: the language chosen in the Editor, else the system's
	QString language = parser.value(language_option);
	if (language.isEmpty()) {
		// scripts find controls by their text: the same language everywhere
		language = automation ? QStringLiteral("en") : QSettings().value(LANGUAGE_KEY).toString();
	}
	Translations::apply(language);

	// main window and project
	// no RTP folder set: nothing asked at start (New Project offers to
	// download the EasyRPG RTP, Editor Settings add the folders)
	QmlShell window;
	if (automation) {
		// Clean up after the window has saved its workspace on aboutToQuit.
		QObject::connect(&app, &QCoreApplication::aboutToQuit, [] {
			QDir(QDir::temp().filePath(QStringLiteral("easyrpg-editor-script-%1")
				.arg(QCoreApplication::applicationPid()))).removeRecursively();
		});
	}

	const QStringList args = parser.positionalArguments();
	if (!args.isEmpty()) {
		window.LoadProject(QDir(args.first()).absolutePath());
	} else if (!automation) {
		window.loadLastProject();
	}
	if (!window.show()) {
		qCritical().noquote() << "Cannot make the main window of the QML interface";
		return 1;
	}

	// just updated by the Editor: what is new in this version
	if (!automation)
		window.showWhatsNew();

	// a newer Editor, looked for in a few seconds, then every hour (Settings)
	EditorUpdater::instance().startAutomaticChecks(automation);

	// Ctrl+Alt+S: where the screenshot went, in the status bar (a script's
	// in its folder)
	Screenshot::installShortcut([&window](const QString& message) { window.showStatusMessage(message, 5000); });
	if (automation) {
		Automation script(window, parser.value(script_option));
		if (!script.isValid()) {
			qCritical().noquote() << "Cannot read the script" << parser.value(script_option);
			return 1;
		}
		script.start();
		const int failures = app.exec();
		// what the script wrote in its folder (its settings, copies, exports, downloads) goes
		const QString script_dir = qEnvironmentVariable("EASYRPG_EDITOR_SCRIPT_DIR");
		if (!script_dir.isEmpty()) {
			QDir(script_dir).removeRecursively();
		}
		return failures;
	}

	// into event loop
	return app.exec();
}
