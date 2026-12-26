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

#include "automation.h"
#include "screenshot.h"
#include "core.h"
#include "common/dbstring.h"
#include "common/editor_settings.h"
#include "common/ini_file.h"
#include "common/soundfont.h"
#include "common/logging.h"
#include "controller/action_catalog.h"
#include "controller/edit_locks.h"
#include "controller/project_controller.h"
#include "controller/database_apply.h"
#include "controller/dialog_service.h"
#include "model/dungeon_generator.h"
#include "model/event_command_defaults.h"
#include "model/game_patches.h"
#include "model/game_runner.h"
#include "model/game_setup.h"
#include "model/map_tools.h"
#include "model/project.h"
#include "model/project_soundfont.h"
#include "model/resource_library.h"
#include "qmlbinding/database_session.h"
#include "qmlbinding/json_t.h"
#include "qmlbinding/project_data_gadget.h"
#include "qmlbinding/qml_dialog_service.h"
#include "qmlbinding/qml_host.h"
#include "qmlbinding/resource_windows.h"
#include "ui/event/command_editor_registry.h"
#include "ui/map/map_canvas_host.h"
#include "ui/picker/pickers.h"
#include "ui/shell/qml_engine.h"
#include "ui/shell/qml_shell.h"
#include "model/editor_update.h"
#include <lcf/ldb/reader.h>
#include <lcf/lmt/reader.h>
#include <lcf/lmu/reader.h>
#include <lcf/reader_util.h>
#include <private/qhooks_p.h>
#include <private/qqmlcontextdata_p.h>
#include <private/qqmldata_p.h>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QSet>
#include <QMetaEnum>
#include <QPointer>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <sstream>

namespace {

// Time for layouts and paints to settle between two commands
constexpr int step_delay = 100;

bool toInt(const QString& text, int& value) {
	bool ok = false;
	value = text.toInt(&ok);
	return ok;
}

// The words of a script line; "a b" is one word and "" an empty one
// (to clear a field), which QProcess::splitCommand would drop
QStringList splitLine(const QString& line) {
	QStringList words;
	QString word;
	bool quoted = false;
	bool started = false;
	for (const QChar c : line) {
		if (c == '"') {
			quoted = !quoted;
			started = true;
		} else if (c.isSpace() && !quoted) {
			if (started) {
				words << word;
			}
			word.clear();
			started = false;
		} else {
			word += c;
			started = true;
		}
	}
	if (started) {
		words << word;
	}
	return words;
}

// The QObjects made since objects-mark that are still there (objects-log):
// what a repeated action leaves behind. Qt's hooks (as GammaRay's) see every
// QObject made and deleted, in any thread
struct ObjectCensus {
	QMutex mutex;
	QSet<QObject*> objects;
	bool installed = false;
	QHooks::AddQObjectCallback add = nullptr;
	QHooks::RemoveQObjectCallback remove = nullptr;
};
ObjectCensus& census() {
	// never destroyed: the hooks stay set until the program ends, and Qt
	// deletes objects (its pixmap cache) after the static variables are gone
	static ObjectCensus* instance = new ObjectCensus;
	return *instance;
}
void censusAdd(QObject* object) {
	ObjectCensus& c = census();
	{
		QMutexLocker locker(&c.mutex);
		c.objects.insert(object);
	}
	if (c.add)
		c.add(object);
}
void censusRemove(QObject* object) {
	ObjectCensus& c = census();
	{
		QMutexLocker locker(&c.mutex);
		c.objects.remove(object);
	}
	if (c.remove)
		c.remove(object);
}

// Deleted later and JavaScript garbage: gone, as they would be in time
void collectGarbage() {
	for (int i = 0; i < 3; ++i) {
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QmlEngine::instance()->collectGarbage();
	}
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

// Where an object comes from: its QML file and line, its parents
QString describeObject(QObject* object) {
	QStringList parts;
	for (QObject* o = object; o && parts.size() < 24; o = o->parent()) {
		QString part = QString::fromLatin1(o->metaObject()->className());
		if (!o->objectName().isEmpty())
			part += '"' + o->objectName() + '"';
		if (const QQmlData* data = QQmlData::get(o); data && data->outerContext)
			part += QStringLiteral("@%1:%2").arg(data->outerContext->url().fileName()).arg(data->lineNumber);
		parts << part;
	}
	if (auto* item = qobject_cast<QQuickItem*>(object)) {
		parts << QStringLiteral("[visual parent: %1, window: %2]")
			.arg(item->parentItem() ? QString::fromLatin1(item->parentItem()->metaObject()->className()) : QStringLiteral("none"))
			.arg(item->window() ? QString::fromLatin1(item->window()->metaObject()->className()) : QStringLiteral("none"));
	}
	parts << (QQmlEngine::objectOwnership(object) == QQmlEngine::JavaScriptOwnership ? QStringLiteral("[js]") : QStringLiteral("[cpp]"));
	return parts.join(QStringLiteral(" < "));
}

// The map of the last generate-dungeon, for the expect-dungeon-* commands
struct GeneratedDungeon {
	lcf::rpg::Map map;
	std::vector<DungeonGenerator::Point> keep;
	uint32_t seed = 0;
};
GeneratedDungeon& lastDungeon() {
	static GeneratedDungeon dungeon;
	return dungeon;
}

// A map with the generator settings of RPG Maker's new maps and the tiles
// of the RTP dungeon chipset (as in TestGame-2003's dungeon maps)
lcf::rpg::Map dungeonSettings(int mode, int width, int height) {
	lcf::rpg::Map map = MapTools::newMap();
	map.width = width;
	map.height = height;
	map.generator_flag = true;
	map.generator_mode = mode;
	map.generator_tile_ids = {4499, 5052, 5046, 4149, 5034, 4199,
		10016, 10017, 10022, 10023, 10054, 10055, 10060, 10061, 10012, 10013, 10018, 10019};
	return map;
}

/** What two databases have different: an entry of a list ("actors 3"), a struct ("terms") */
QStringList databaseDifferences(const lcf::rpg::Database& a, const lcf::rpg::Database& b) {
	QStringList found;
	// the chunks liblcf does not know said apart from the fields
	auto name = [](const QString& what, const auto& x, const auto& y) {
		if constexpr (requires { x.unknown_chunks; }) {
			if (!(x.unknown_chunks == y.unknown_chunks)) {
				return what + QStringLiteral(" (its unknown chunks)");
			}
		}
		return what;
	};
	auto list = [&](const char* kind, const auto& x, const auto& y) {
		if (x.size() != y.size()) {
			found << QStringLiteral("%1: %2 entries instead of %3").arg(kind).arg(y.size()).arg(x.size());
		}
		for (size_t i = 0; i < std::min(x.size(), y.size()); ++i) {
			if (!(x[i] == y[i])) {
				found << name(QStringLiteral("%1 %2").arg(kind).arg(i + 1), x[i], y[i]);
			}
		}
	};
	auto one = [&](const char* what, const auto& x, const auto& y) {
		if (!(x == y)) {
			found << name(QString::fromLatin1(what), x, y);
		}
	};
	list("actors", a.actors, b.actors);
	list("classes", a.classes, b.classes);
	list("skills", a.skills, b.skills);
	list("items", a.items, b.items);
	list("enemies", a.enemies, b.enemies);
	list("troops", a.troops, b.troops);
	list("terrains", a.terrains, b.terrains);
	list("attributes", a.attributes, b.attributes);
	list("states", a.states, b.states);
	list("animations", a.animations, b.animations);
	list("chipsets", a.chipsets, b.chipsets);
	list("switches", a.switches, b.switches);
	list("variables", a.variables, b.variables);
	list("commonevents", a.commonevents, b.commonevents);
	list("battleranimations", a.battleranimations, b.battleranimations);
	list("maniac_string_variables", a.maniac_string_variables, b.maniac_string_variables);
	one("terms", a.terms, b.terms);
	one("system", a.system, b.system);
	one("battlecommands", a.battlecommands, b.battlecommands);
	one("version", a.version, b.version);
	one("the database's unknown chunks", a.unknown_chunks, b.unknown_chunks);
	return found;
}

/** The questions of DatabaseApply: none is expected, the first one is told */
class RecordingDialogs : public DialogService {
public:
	StaleChoice askStale(const QString& what, bool, const QStringList& conflicts) override {
		asked = what + QStringLiteral(": ") + conflicts.join(QStringLiteral(", "));
		return StaleChoice::Cancel;
	}
	QString asked;
};

/**
 * check-database-roundtrip: the project's database through what the
 * database window does with it, compared with the original after each step
 * (operator==, the chunks liblcf does not know too):
 *  1. every value the pages can show, read through the window's JSON
 *     binding (DatabaseSession) and written back as a page writes it;
 *  2. OK: DatabaseApply into a copy of the project, saved as the project
 *     saves it (in memory), read again;
 *  3. rpgsync mode: OK while another program changed the file, the window's
 *     edits merged with the file's (DataMerge), saved and read again.
 * The project and its files stay untouched. Returns the problems found.
 */
QStringList checkDatabaseRoundTrip(Project& project) {
	QStringList problems;
	QElapsedTimer timer;
	timer.start();
	const lcf::rpg::Database original = project.projectData().database();
	const std::string encoding = project.encoding().toStdString();
	const bool xml = project.projectType() != FileFinder::ProjectType::Legacy;
	// the file, in memory: written and read as the project writes and reads it
	std::string written;
	auto save = [&](const lcf::rpg::Database& database) {
		std::ostringstream out;
		const bool ok = xml ? lcf::LDB_Reader::SaveXml(out, database) : lcf::LDB_Reader::Save(out, database, encoding);
		written = out.str();
		return ok;
	};
	auto load = [&]() {
		std::istringstream in(written);
		return xml ? lcf::LDB_Reader::LoadXml(in) : lcf::LDB_Reader::Load(in, encoding);
	};
	auto compare = [&](const QString& step, const lcf::rpg::Database& expected, const lcf::rpg::Database& got) {
		for (const QString& difference : databaseDifferences(expected, got)) {
			problems << step + QStringLiteral(": ") + difference;
		}
	};

	// a project of the check's own, the window's session over it
	ProjectData live = project.projectData();
	RecordingDialogs dialogs;
	bool stale = false;
	lcf::rpg::Database disk = original;
	DatabaseApply::File file;
	file.isStale = [&] { return stale; };
	file.read = [&] { return std::make_unique<lcf::rpg::Database>(disk); };
	file.save = [&] { return save(live.database()); };
	file.reload = [] {};
	DatabaseSession session;
	session.setDialogs(&dialogs);
	session.setFile([&] { return file; });
	session.open(&live);
	Json& json = session.json();

	// 1. every value of the JSON of the binding, read and written back
	int fields = 0;
	int changes = 0;
	const auto connection = QObject::connect(&json, &Json::valueChanged, &session, [&](const QString& pointer) {
		if (++changes <= 20) {
			problems << QStringLiteral("JSON binding: writing back %1 changed it").arg(pointer);
		}
	});
	const QJsonDocument document = QJsonDocument::fromJson(json.toJson(QString()).toUtf8());
	std::function<void(const QJsonValue&, const QString&)> walk = [&](const QJsonValue& value, const QString& path) {
		if (value.isObject()) {
			const QJsonObject object = value.toObject();
			for (auto it = object.begin(); it != object.end(); ++it) {
				walk(it.value(), path + u'/' + it.key());
			}
			return;
		}
		const QJsonArray array = value.toArray();
		if (value.isArray() && !array.isEmpty() && (array.first().isObject() || array.first().isArray())) {
			for (qsizetype i = 0; i < array.size(); ++i) {
				walk(array.at(i), path + u'/' + QString::number(i));
			}
			return;
		}
		// a value or a list of values, as a field of a page writes it
		const JsonNode node = json.node(path);
		if (node.exists() && !node.isBit() && node.type->write) {
			json.set(path, json.value(path));
			++fields;
		}
	};
	walk(document.object(), QString());
	QObject::disconnect(connection);
	compare(QStringLiteral("JSON binding"), original, session.copy().database());
	const qint64 binding_ms = timer.restart();

	// 2. OK: into the project, saved, read again
	if (session.apply() != DatabaseSession::Applied) {
		problems << QStringLiteral("OK: not applied (%1)").arg(session.message() + dialogs.asked);
	}
	compare(QStringLiteral("OK"), original, live.database());
	if (auto saved = load()) {
		compare(QStringLiteral("OK, saved and read again"), original, *saved);
	} else {
		problems << QStringLiteral("OK: the database written cannot be read again");
	}
	const qint64 apply_ms = timer.restart();

	// 3. rpgsync mode: the window changes a name and a Maniac field, another
	// program a term, an item, the system and the database's own chunks
	lcf::rpg::Database expected = original;
	if (!original.actors.empty()) {
		json.set(QStringLiteral("/actors/0/name"), QStringLiteral("Merged"));
		expected.actors[0].name = lcf::DBString("Merged");
	}
	if (!original.enemies.empty()) {
		json.set(QStringLiteral("/enemies/0/maniac_unarmed_animation"), original.enemies[0].maniac_unarmed_animation + 1);
		expected.enemies[0].maniac_unarmed_animation += 1;
	}
	disk.terms.victory = lcf::DBString("Merged victory");
	disk.system.maniac_message_font_size += 1;
	disk.unknown_chunks.push_back({0x7F, {1, 2, 3}});
	if (!disk.items.empty()) {
		disk.items[0].unknown_chunks.push_back({0x7F, {4, 5}});
		expected.items[0] = disk.items[0];
	}
	expected.terms = disk.terms;
	expected.system = disk.system;
	expected.unknown_chunks = disk.unknown_chunks;
	stale = true;
	if (session.apply() != DatabaseSession::Applied) {
		problems << QStringLiteral("merge: not applied (%1)").arg(session.message() + dialogs.asked);
	}
	// the merge keeps the highest save count
	expected.system.save_count = live.database().system.save_count;
	compare(QStringLiteral("merge"), expected, live.database());
	if (auto saved = load()) {
		compare(QStringLiteral("merge, saved and read again"), expected, *saved);
	} else {
		problems << QStringLiteral("merge: the database written cannot be read again");
	}
	const qint64 merge_ms = timer.elapsed();

	qCInfo(lcAutomation).noquote() << QStringLiteral("database round trip: %1 values through the JSON binding in %2 ms (%3 changed), "
		"OK and save in %4 ms, merge in %5 ms; %6 entries, %7 problem(s)")
		.arg(fields).arg(binding_ms).arg(changes).arg(apply_ms).arg(merge_ms)
		.arg(original.actors.size() + original.classes.size() + original.skills.size() + original.items.size()
			+ original.enemies.size() + original.troops.size() + original.terrains.size() + original.attributes.size()
			+ original.states.size() + original.animations.size() + original.chipsets.size() + original.switches.size()
			+ original.variables.size() + original.commonevents.size() + original.battleranimations.size()
			+ original.maniac_string_variables.size())
		.arg(problems.size());
	return problems;
}
}

Automation::Automation(QmlShell& window, const QString& script_file, QObject* parent) :
	QObject(parent), m_window(window), m_quick([this](const QString& message) { fail(message); }), m_file(script_file)
{
	QFile file(script_file);
	if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
		m_lines = QString::fromUtf8(file.readAll()).split('\n');
		m_valid = true;
	}
}

bool Automation::isValid() const {
	return m_valid;
}

void Automation::start() {
	QTimer::singleShot(step_delay, this, &Automation::step);
}

void Automation::fail(const QString& message) {
	m_failures++;
	qCWarning(lcAutomation).noquote() << QString("%1:%2: %3").arg(m_file).arg(m_line).arg(message);
}

void Automation::step() {
	while (m_line < m_lines.size()) {
		QString line = m_lines[m_line++].trimmed();
		if (line.isEmpty() || line.startsWith('#')) {
			continue;
		}
		QStringList args = splitLine(line);
		// a folder of the script's own, empty when it starts (main.cpp)
		const QString script_dir = qEnvironmentVariable("EASYRPG_EDITOR_SCRIPT_DIR");
		for (QString& arg : args) {
			if (!script_dir.isEmpty()) {
				arg.replace(QStringLiteral("$SCRIPT_DIR"), script_dir);
			}
		}
		qCInfo(lcAutomation).noquote() << QString("%1:%2: %3").arg(m_file).arg(m_line).arg(line);

		if (args[0] == "quit") {
			break;
		}

		int delay = step_delay;
		if (args[0] == "wait" && (args.size() != 2 || !toInt(args[1], delay))) {
			fail("usage: wait MILLISECONDS");
			delay = step_delay;
		}
		// Schedule the next command first: commands opening a dialog only
		// return when it is closed, the script goes on inside the dialog
		QTimer::singleShot(delay, this, &Automation::step);
		const int failures = m_failures;
		if (args[0] != "wait" && !run(args)) {
			fail("failed: " + line);
			// one failure per line, even when the command explained it first
			m_failures = std::max(m_failures - 1, failures + 1);
		}
		return;
	}

	qCInfo(lcAutomation).noquote() << QString("%1: done, %2 failure(s)").arg(m_file).arg(m_failures);
	QCoreApplication::exit(std::min(m_failures, 125));
}

bool Automation::run(const QStringList& args) {
	const QString& cmd = args[0];
	int a = 0, b = 0;

	if (cmd == "log") {
		qCInfo(lcAutomation).noquote() << args.mid(1).join(' ');
		return true;
	}
	if (cmd == "gc" && args.size() == 1) {
		collectGarbage();
		return true;
	}
	if (cmd == "objects-mark" && args.size() == 1) {
		collectGarbage();
		ObjectCensus& c = census();
		if (!c.installed) {
			c.add = reinterpret_cast<QHooks::AddQObjectCallback>(qtHookData[QHooks::AddQObject]);
			c.remove = reinterpret_cast<QHooks::RemoveQObjectCallback>(qtHookData[QHooks::RemoveQObject]);
			qtHookData[QHooks::AddQObject] = reinterpret_cast<quintptr>(&censusAdd);
			qtHookData[QHooks::RemoveQObject] = reinterpret_cast<quintptr>(&censusRemove);
			c.installed = true;
		}
		QMutexLocker locker(&c.mutex);
		c.objects.clear();
		return true;
	}
	if (cmd == "expect-objects" && args.size() == 3 && toInt(args[2], a)) {
		// as many objects of a class (part of its name) made since objects-mark still there
		collectGarbage();
		ObjectCensus& c = census();
		QMutexLocker locker(&c.mutex);
		int found = 0;
		for (QObject* object : std::as_const(c.objects))
			found += QString::fromLatin1(object->metaObject()->className()).contains(args[1]) ? 1 : 0;
		if (found != a) {
			fail(QStringLiteral("%1 object(s) %2 made since objects-mark are there, not %3").arg(found).arg(args[1]).arg(a));
			return false;
		}
		return true;
	}
	if (cmd == "objects-log" && args.size() <= 4) {
		// the objects made since objects-mark still there, by class (the
		// N most numerous); with a class: where some of them come from
		int top = 20;
		if (args.size() >= 2 && !toInt(args[1], top))
			return false;
		collectGarbage();
		ObjectCensus& c = census();
		QMutexLocker locker(&c.mutex);
		QHash<QString, int> counts;
		for (QObject* object : std::as_const(c.objects))
			++counts[QString::fromLatin1(object->metaObject()->className())];
		QList<QPair<int, QString>> sorted;
		for (auto it = counts.cbegin(); it != counts.cend(); ++it)
			sorted.append({it.value(), it.key()});
		std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
		qCInfo(lcAutomation).noquote() << QStringLiteral("objects: %1 made since objects-mark still there").arg(c.objects.size());
		for (int i = 0; i < std::min<int>(top, sorted.size()); ++i)
			qCInfo(lcAutomation).noquote() << QStringLiteral("  %1 %2").arg(sorted[i].first, 6).arg(sorted[i].second);
		if (args.size() >= 3) {
			// the places they come from, the most frequent first (PLACES of them)
			int shown = 30;
			if (args.size() == 4 && !toInt(args[3], shown))
				return false;
			QHash<QString, int> places;
			for (QObject* object : std::as_const(c.objects)) {
				if (QString::fromLatin1(object->metaObject()->className()).contains(args[2]))
					++places[describeObject(object)];
			}
			QList<QPair<int, QString>> where;
			for (auto it = places.cbegin(); it != places.cend(); ++it)
				where.append({it.value(), it.key()});
			std::sort(where.begin(), where.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
			for (int i = 0; i < std::min<int>(shown, where.size()); ++i)
				qCInfo(lcAutomation).noquote() << QStringLiteral("  %1x %2").arg(where[i].first).arg(where[i].second);
		}
		return true;
	}
	if (cmd == "expect-locks" && args.size() >= 2) {
		// what the editors open hold (EditLocks), in the order taken
		QStringList held;
		for (const EditLock& lock : EditLocks::instance().locks()) {
			switch (lock.kind) {
			case EditLock::Event:
				held << QStringLiteral("event:%1").arg(lock.map_id);
				break;
			case EditLock::Database:
				held << QStringLiteral("database");
				break;
			case EditLock::Dialog:
				held << QStringLiteral("dialog");
				break;
			}
		}
		const QString shown = held.isEmpty() ? QStringLiteral("none") : held.join(u' ');
		const QString expected = args.mid(1).join(u' ');
		if (shown != expected) {
			fail(QStringLiteral("the locks held are \"%1\", not \"%2\"").arg(shown, expected));
			return false;
		}
		return true;
	}
	// a window of the QML interface in front: its own commands
	if (QQuickWindow* quick = AutomationQuickDriver::frontWindow()) {
		bool handled = false;
		const bool ok = m_quick.run(quick, args, &handled);
		if (handled) {
			return ok;
		}
	}
	if (cmd == "qml-open" && args.size() >= 2) {
		// a window of the QML module, over the main window (tests of its
		// controls), with its properties: list=switches
		QVariantMap properties;
		for (const QString& arg : args.mid(2)) {
			const qsizetype equals = arg.indexOf(u'=');
			if (equals <= 0) {
				fail("usage: qml-open TYPE [PROPERTY=VALUE]...");
				return false;
			}
			properties.insert(arg.left(equals), arg.mid(equals + 1));
		}
		return QmlHost::open(args[1], m_window.handle(), properties) != nullptr;
	}
	if (cmd == "menu-role" && args.size() == 3) {
		// macOS's application menu, which no picture shows: the item of an
		// action with its role in the native menu bar (quit, about,
		// preferences, application: a copy there), the action in a menu of
		// the window's menu bar too, then chosen from the native one
		QmlShell* shell = &m_window;
		QQuickWindow* window = shell->window();
		if (!window) {
			fail("menu-role checks the QML main window");
			return false;
		}
		const QString& name = args[1];
		const QString& role = args[2];
		using Role = ActionCatalog::MenuRole;
		const Role expected = role == "quit" ? Role::Quit : role == "about" ? Role::About
			: role == "preferences" ? Role::Preferences : role == "updates" ? Role::Updates : Role::None;
		if (!shell->actions()->contains(name) || shell->actions()->menuRole(name) != expected) {
			fail(QString("the catalog gives %1 no role %2").arg(name, role));
			return false;
		}
		QVariant places;
		QMetaObject::invokeMethod(window, "menuPlaces", Q_RETURN_ARG(QVariant, places), Q_ARG(QVariant, name), Q_ARG(QVariant, role));
		const QVariantMap found = places.toMap();
		if (!found.value("native").toBool()) {
			fail(QString("no item of %1 with the role %2 in the native menu bar").arg(name, role));
			return false;
		}
		if (found.value("menu").toString().isEmpty()) {
			fail(QString("%1 is in no menu of the menu bar").arg(name));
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
	if ((cmd == "float-dock" && args.size() == 3 && (args[2] == "on" || args[2] == "off"))
			|| (cmd == "expect-dock" && args.size() == 3)) {
		// a dock of the main window in a window of its own (or back), its state:
		// docked, floating, closed
		QString state;
		if (QQuickWindow* window = m_window.window()) {
			QVariant result;
			if (cmd == "float-dock")
				QMetaObject::invokeMethod(window, "setDockFloating", Q_RETURN_ARG(QVariant, result),
					Q_ARG(QVariant, args[1]), Q_ARG(QVariant, args[2] == "on"));
			else
				QMetaObject::invokeMethod(window, "dockState", Q_RETURN_ARG(QVariant, result), Q_ARG(QVariant, args[1]));
			state = result.typeId() == QMetaType::Bool ? (result.toBool() ? "ok" : "") : result.toString();
		}
		if (state.isEmpty()) {
			fail("no dock " + args[1]);
			return false;
		}
		if (cmd == "expect-dock" && state != args[2]) {
			fail(QString("the dock %1 is %2, not %3").arg(args[1], state, args[2]));
			return false;
		}
		return true;
	}

	if (cmd == "open-project-copy" && args.size() == 1) {
		// the project's files (not its pictures and sounds) in a folder of
		// their own: what is saved goes there
		if (!core().project()) {
			fail("no project");
			return false;
		}
		const QDir source = core().project()->projectDir();
		// a copy of a copy: the first one goes once the project left it
		auto copy = std::make_unique<QTemporaryDir>();
		if (!copy->isValid()) {
			fail("cannot make a temporary folder");
			return false;
		}
		for (const QFileInfo& file : source.entryInfoList(QDir::Files | QDir::Hidden)) {
			if (!QFile::copy(file.absoluteFilePath(), copy->filePath(file.fileName()))) {
				fail("cannot copy " + file.fileName());
				return false;
			}
		}
		m_window.LoadProject(copy->path());
		const bool opened = core().project() && core().project()->projectDir() == QDir(copy->path());
		m_projectCopy = std::move(copy);
		return opened;
	}
	if ((cmd == "edit-database-file" || cmd == "expect-database-file" || cmd == "expect-database") && args.size() >= 3) {
		return databaseFile(args);
	}
	if (cmd == "edit-tree-file" && args.size() >= 2) {
		return treeFile(args);
	}
	if (cmd == "log-tree" && args.size() == 1) {
		// what the map tree of the main window shows
		QObject* tree = m_window.window() ? m_window.window()->property("mapTree").value<QObject*>() : nullptr;
		QVariant text, dock;
		if (!tree || !QMetaObject::invokeMethod(tree, "automationState", Q_RETURN_ARG(QVariant, text))) {
			fail("no map tree");
			return false;
		}
		QMetaObject::invokeMethod(m_window.window(), "dockState", Q_RETURN_ARG(QVariant, dock), Q_ARG(QVariant, QStringLiteral("dockMapTree")));
		qCInfo(lcAutomation).noquote() << "map tree:" << dock.toString() << "|" << text.toString();
		return true;
	}
	if (cmd == "qml-map" && args.size() == 2 && toInt(args[1], a)) {
		// the QML map canvas and its palette on a map, in a window over the
		// main one: the controller's document, its tab's when it is open
		auto* controller = m_window.projectController();
		if (!controller || !m_window.hasMap(a)) {
			fail(QString("no map %1").arg(a));
			return false;
		}
		return MapCanvasHost::open(*controller, a, m_window.handle()) != nullptr;
	}
	if (cmd == "dialog-service" && args.size() >= 3) {
		// a question of the QML DialogService, as a controller asks it
		const QString& kind = args[1];
		const bool stale = kind == "stale" || kind == "stale-no-reload";
		const bool question = kind == "question" || kind == "question-cancel";
		const bool message = kind == "information" || kind == "warning" || kind == "error";
		if (!stale && ((!question && !message) || args.size() != 4)) {
			fail("usage: dialog-service stale|stale-no-reload WHAT [CONFLICT]..., "
				"dialog-service question|question-cancel|information|warning|error TITLE TEXT");
			return false;
		}
		QPointer<QWindow> over = AutomationQuickDriver::frontWindow();
		if (!over) {
			over = m_window.handle();
		}
		m_answer = QStringLiteral("(waiting)");
		// queued: the window waits for its answer, the script goes on in it
		QMetaObject::invokeMethod(this, [this, args, over] {
			QmlDialogService dialogs(over);
			const QString& kind = args[1];
			if (kind.startsWith(QLatin1String("stale"))) {
				const StaleChoice choice = dialogs.askStale(args[2], kind == "stale", args.mid(3));
				m_answer = choice == StaleChoice::Reload ? QStringLiteral("reload")
					: choice == StaleChoice::Overwrite ? QStringLiteral("overwrite") : QStringLiteral("cancel");
			} else if (kind.startsWith(QLatin1String("question"))) {
				const auto answer = dialogs.question(args[2], args[3], kind == "question-cancel"
					? DialogService::Buttons::YesNoCancel : DialogService::Buttons::YesNo);
				m_answer = answer == DialogService::Answer::Yes ? QStringLiteral("yes")
					: answer == DialogService::Answer::No ? QStringLiteral("no") : QStringLiteral("cancel");
			} else {
				if (kind == "information") {
					dialogs.information(args[2], args[3]);
				} else if (kind == "warning") {
					dialogs.warning(args[2], args[3]);
				} else {
					dialogs.error(args[2], args[3]);
				}
				m_answer = QStringLiteral("ok");
			}
			qCInfo(lcAutomation).noquote() << "answer:" << m_answer;
		}, Qt::QueuedConnection);
		return true;
	}
	if (cmd == "installed-update" && args.size() >= 2) {
		// the Editor updated itself to VERSION (its notes: NOTES, \n for a
		// new line), then started again: What's New, once
		EditorUpdates::Release release;
		release.version = args[1];
		release.notes = args.size() > 2 ? QString(args[2]).replace(QLatin1String("\\n"), QLatin1String("\n")) : QString();
		release.page = QUrl(QStringLiteral("https://github.com/oulianov/Editor/releases/tag/v") + args[1]);
		EditorUpdater::rememberInstalled(release);
		m_window.showWhatsNew();
		return true;
	}
	if (cmd == "expect-player" && args.size() == 2) {
		// the Player test play runs: none, or one whose path has the text
		const QString player = GameRunner::findPlayer();
		const bool none = args[1] == QLatin1String("none");
		if (none ? !player.isEmpty() : !player.contains(args[1])) {
			fail(QStringLiteral("the Player found is \"%1\"").arg(player));
			return false;
		}
		return true;
	}
	if (cmd == "expect-rtp" && args.size() >= 2) {
		// the RTP folders of the project open, in the order its files are
		// looked for (Core::rtpDirs, as test play passes them)
		const QStringList expected = args.size() == 2 && args[1] == QLatin1String("none") ? QStringList() : args.mid(1);
		QStringList clean;
		for (const QString& folder : expected) {
			clean << QDir::cleanPath(folder);
		}
		if (core().rtpDirs() != clean) {
			fail(QStringLiteral("the RTP folders are \"%1\"").arg(core().rtpDirs().join(QStringLiteral("\", \""))));
			return false;
		}
		return true;
	}
	if (cmd == "project-soundfont" && args.size() >= 2 && core().project()) {
		// the game soundfont as Project Settings sets it on OK (the copy waited for)
		ProjectSoundfont soundfont(core().project()->projectDir().absolutePath());
		if (args[1] == QLatin1String("set") && args.size() >= 3) {
			const QString file = args.mid(2).join(QLatin1Char(' '));
			if (const QString refused = soundfont.check(file); !refused.isEmpty()) {
				fail(QStringLiteral("%1 is refused: %2").arg(file, refused));
				return false;
			}
			soundfont.choose(file);
		} else if (args[1] == QLatin1String("remove") && args.size() == 2) {
			soundfont.remove();
		} else {
			return false;
		}
		if (const QString error = soundfont.applyAndWait(); !error.isEmpty()) {
			fail(error);
			return false;
		}
		qCInfo(lcAutomation).noquote() << "game soundfont:" << soundfont.summary();
		return true;
	}
	if (cmd == "expect-project-soundfont" && args.size() >= 2) {
		// the game soundfont of the project open: its name as Project Settings shows it, or none
		const QString folder = core().project() ? core().project()->projectDir().absolutePath() : QString();
		const QString file = Soundfonts::gameSoundfont(folder);
		const QString expected = args.mid(1).join(QLatin1Char(' '));
		const QString original = Soundfonts::originalName(folder);
		const QString name = file.isEmpty() ? QString()
			: ProjectSoundfont::displayName(Soundfonts::instance().info(file), original, file);
		const bool none = expected == QLatin1String("none");
		if (none ? !file.isEmpty() : (name != expected && original != expected)) {
			fail(file.isEmpty() ? QStringLiteral("the game has no soundfont")
				: QStringLiteral("the game soundfont is \"%1\" (copied from \"%2\")").arg(name, original));
			return false;
		}
		return true;
	}
	if (cmd == "expect-midi-soundfont" && args.size() >= 2) {
		// what the previews play MIDI with now (Soundfonts' Automatic), and its file
		Soundfonts& soundfonts = Soundfonts::instance();
		const auto source = soundfonts.automaticSource();
		static const QMap<QString, Soundfonts::Source> names = {
			{QStringLiteral("game"), Soundfonts::Game}, {QStringLiteral("editor"), Soundfonts::EditorDefault},
			{QStringLiteral("system"), Soundfonts::System}, {QStringLiteral("builtin"), Soundfonts::BuiltIn},
			{QStringLiteral("platform"), Soundfonts::Platform}};
		const QString file = soundfonts.path(source);
		const bool sourceMatches = names.value(args[1], Soundfonts::Automatic) == source;
		const bool fileMatches = args.size() < 3 || QDir::cleanPath(file) == QDir::cleanPath(args.mid(2).join(QLatin1Char(' ')));
		if (!sourceMatches || !fileMatches) {
			fail(QStringLiteral("MIDI plays with %1 \"%2\"").arg(names.key(source, QStringLiteral("?")), file));
			return false;
		}
		return true;
	}
	if (cmd == "expect-rtp-file" && args.size() == 4) {
		// where the project open finds a file of a folder (CharSet...): the
		// game's, else the first RTP folder having it (Project::findFile)
		const int known = ResourceLibraryModel::folderOf(args[1]);
		const auto type = known >= 0 ? ResourceLibraryModel::folderType(known) : FileFinder::FileType::Image;
		const QString found = core().project() ? core().project()->findFile(args[1], args[2], type) : QString();
		const bool none = args[3] == QLatin1String("none");
		if (none ? !found.isEmpty() : QDir::cleanPath(found) != QDir::cleanPath(args[3])) {
			fail(QStringLiteral("%1/%2 is found at \"%3\"").arg(args[1], args[2], found));
			return false;
		}
		return true;
	}
	if ((cmd == "log-game" && args.size() == 1) || (cmd == "expect-game" && args.size() == 3)) {
		// how the Player runs the game open, as the editors read it (GameSetup)
		const QVariantMap values = GameSetup::instance().values();
		auto text = [](const QVariant& value) {
			// a list: its items joined by commas, none: "none"
			if (value.typeId() == QMetaType::QStringList) {
				const QStringList items = value.toStringList();
				return items.isEmpty() ? QStringLiteral("none") : items.join(QLatin1Char(','));
			}
			// a map: KEY=VALUE, by key
			if (value.typeId() == QMetaType::QVariantMap) {
				const QVariantMap map = value.toMap();
				QStringList items;
				for (auto it = map.cbegin(); it != map.cend(); ++it) {
					items << it.key() + QLatin1Char('=') + it.value().toString();
				}
				return items.isEmpty() ? QStringLiteral("none") : items.join(QLatin1Char(','));
			}
			return value.typeId() == QMetaType::Bool ? QString(value.toBool() ? "on" : "off") : value.toString();
		};
		if (cmd == "log-game") {
			QStringList shown;
			for (auto it = values.cbegin(); it != values.cend(); ++it) {
				shown << it.key() + QLatin1Char(' ') + text(it.value());
			}
			qCInfo(lcAutomation).noquote() << "game:" << shown.join(QStringLiteral(", "));
			return true;
		}
		if (!values.contains(args[1])) {
			fail(QStringLiteral("no %1: %2").arg(args[1], QStringList(values.keys()).join(QStringLiteral(", "))));
			return false;
		}
		if (text(values.value(args[1])) != args[2]) {
			fail(QStringLiteral("%1 is %2").arg(args[1], text(values.value(args[1]))));
			return false;
		}
		return true;
	}
	if (cmd == "game-patch" && core().project()
			&& ((args.size() == 3 && toInt(args[2], a)) || (args.size() == 2 && args[1] == QLatin1String("detect")))) {
		// a patch chosen as Project Settings writes it on OK: the patches
		// as read, with this one; detect: the [Patch] section removed
		const Project& project = *core().project();
		std::optional<QMap<QString, int>> values;
		if (args.size() == 3) {
			const auto known = std::find_if(GamePatches::list().begin(), GamePatches::list().end(),
				[&](const GamePatches::Patch& patch) { return args[1].compare(QLatin1String(patch.key), Qt::CaseInsensitive) == 0; });
			if (known == GamePatches::list().end()) {
				fail("no patch " + args[1]);
				return false;
			}
			values = GamePatches::read(project).values;
			values->insert(QString::fromLatin1(known->key), a);
		}
		if (!GamePatches::write(project, values)) {
			fail("EasyRPG.ini cannot be written");
			return false;
		}
		return true;
	}
	if (cmd == "create-project" && args.size() >= 3) {
		// a new game written as New Project does: its format, its add-ons
		const QStringList formats = {QStringLiteral("2003"), QStringLiteral("2000"), QStringLiteral("xml")};
		const int format = static_cast<int>(formats.indexOf(args[2]));
		const QDir folder(args[1]);
		if (format < 0 || folder.exists()) {
			fail(format < 0 ? "no format " + args[2] : args[1] + " exists");
			return false;
		}
		folder.mkpath(QStringLiteral("."));
		const QString error = Project::create(folder, folder.dirName(), static_cast<Project::Format>(format), args.mid(3));
		if (!error.isEmpty()) {
			fail(error);
			return false;
		}
		return true;
	}
	if (cmd == "edit-ini-file" && args.size() == 5 && core().project()) {
		// a value of an ini file of the game written on disk, apart from
		// the Editor, as another program does (an empty value removes the key)
		const QString path = core().project()->findFileOrDefault(args[1]);
		const std::optional<QByteArray> value = args[4].isEmpty() ? std::nullopt : std::optional(args[4].toUtf8());
		if (!IniFile::write(path, args[2].toUtf8(), {{args[3].toUtf8(), value}}, false, false)) {
			fail(path + " cannot be written");
			return false;
		}
		return true;
	}
	if (cmd == "expect-ini-file" && args.size() == 5 && core().project()) {
		// a value of an ini file of the game as written on disk (none: no such key)
		const QString path = core().project()->findFileOrDefault(args[1]);
		QString found = QStringLiteral("none");
		for (const auto& [key, value] : IniFile::read(path, args[2].toUtf8())) {
			if (key.trimmed().compare(args[3].toUtf8(), Qt::CaseInsensitive) == 0) {
				found = QString::fromUtf8(value.trimmed());
			}
		}
		if (found != args[4]) {
			fail(QStringLiteral("[%1] %2 of %3 is %4").arg(args[2], args[3], args[1], found));
			return false;
		}
		return true;
	}
	if ((cmd == "pick-file" && args.size() >= 3) || (cmd == "pick-entry" && args.size() >= 3 && args.size() <= 4)) {
		// a picker as the windows open it (Pickers), over the window in front;
		// its answer for expect-answer: the choice, or cancel
		QPointer<QObject> over = AutomationQuickDriver::frontWindow();
		if (!over) {
			over = m_window.handle();
		}
		m_answer = QStringLiteral("(waiting)");
		QMetaObject::invokeMethod(this, [this, args, over] {
			if (args[0] == "pick-file") {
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
					m_answer = QStringLiteral("applied:") + text(given);
				});
				if (choice) {
					m_answer = text(*choice);
				} else if (!applied) {
					m_answer = QStringLiteral("cancel");
				}
			} else if (core().project()) {
				Pickers::EntryRequest request;
				request.list = args[1];
				request.id = args[2].toInt();
				request.none = args.value(3) == QLatin1String("none");
				const auto id = Pickers::pickEntry(over, core().project()->projectData(), request);
				m_answer = id ? QString::number(*id) : QStringLiteral("cancel");
			}
			qCInfo(lcAutomation).noquote() << "answer:" << m_answer;
		}, Qt::QueuedConnection);
		return true;
	}
	if (cmd == "pick-location" && args.size() >= 4 && args.size() <= 6) {
		// the map location picker as the windows open it, over the window in
		// front: MAP X Y [DIRECTION] [fixed]; its answer map:x:y:direction
		QPointer<QObject> over = AutomationQuickDriver::frontWindow();
		if (!over) {
			over = m_window.handle();
		}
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
		m_answer = QStringLiteral("(waiting)");
		QMetaObject::invokeMethod(this, [this, request, over] {
			const auto chosen = Pickers::pickLocation(over, request);
			m_answer = chosen ? QStringLiteral("%1:%2:%3:%4").arg(chosen->map).arg(chosen->x).arg(chosen->y).arg(chosen->direction)
				: QStringLiteral("cancel");
			qCInfo(lcAutomation).noquote() << "answer:" << m_answer;
		}, Qt::QueuedConnection);
		return true;
	}
	if (cmd == "expect-answer" && args.size() == 2) {
		if (m_answer != args[1]) {
			fail(QStringLiteral("the answer is \"%1\", not \"%2\"").arg(m_answer, args[1]));
			return false;
		}
		return true;
	}
	if (cmd == "color-scheme" && args.size() == 2 && (args[1] == "dark" || args[1] == "light" || args[1] == "system")) {
		// as chosen in the Settings (the script's own): where the platform
		// cannot show it (offscreen), Fusion's colors, with the icons drawn
		// for them
		EditorSettings::instance().setColorScheme(args[1]);
		return true;
	}
	if (cmd == "open-project" && args.size() <= 2) {
		// without a folder: the project open, opened again (none open: the
		// copy the script made)
		const QString folder = args.size() == 2 ? args[1]
			: core().project() ? core().project()->projectDir().absolutePath()
			: m_projectCopy ? m_projectCopy->path() : QString();
		if (folder.isEmpty()) {
			fail("no project open");
			return false;
		}
		m_window.LoadProject(folder);
		return core().project() != nullptr;
	}
	if (cmd == "reload-tree" && args.size() == 1) {
		// as when another program changed the map tree
		return m_window.projectController()->reloadTreeMap();
	}
	if (cmd == "open-copy" && args.size() == 1) {
		// the project copied in the script's folder: what the script writes
		// in it (settings of the export...) stays there
		const QString script_dir = qEnvironmentVariable("EASYRPG_EDITOR_SCRIPT_DIR");
		if (!core().project() || script_dir.isEmpty()) {
			fail("no project, or no folder of the script");
			return false;
		}
		const QDir from = core().project()->projectDir();
		const QString to = QDir(script_dir).filePath(from.dirName());
		QDirIterator it(from.absolutePath(), QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
		while (it.hasNext()) {
			const QString file = it.next();
			const QString target = QDir(to).filePath(from.relativeFilePath(file));
			if (!QDir().mkpath(QFileInfo(target).absolutePath()) || !QFile::copy(file, target)) {
				fail("cannot copy " + file);
				return false;
			}
		}
		m_window.LoadProject(to);
		return core().project() && core().project()->projectDir().absolutePath() == QDir(to).absolutePath();
	}
	if (cmd == "open-map" && args.size() == 2 && toInt(args[1], a)) {
		if (!m_window.hasMap(a)) {
			fail(QString("no map %1").arg(a));
			return false;
		}
		m_window.openScene(a);
		return true;
	}
	if (cmd == "open-event" && args.size() == 3 && toInt(args[1], a) && toInt(args[2], b)) {
		if (!m_window.hasMap(a)) {
			fail(QString("no map %1").arg(a));
			return false;
		}
		// its map shown, then the event (modal)
		if (!m_window.editMapEvent(a, b)) {
			fail(QString("no event %1 on map %2").arg(b).arg(a));
			return false;
		}
		return true;
	}
	if (cmd == "action" && args.size() == 3 && m_window.actions()->contains(args[1])) {
		// a setting of the main window: checked or unchecked, whatever its state
		QmlShell& shell = m_window;
		ActionCatalog* actions = shell.actions();
		if (!actions->isEnabled(args[1])) {
			fail("the action " + args[1] + " is disabled");
			return false;
		}
		if (!actions->isCheckable(args[1]) || (args[2] != "on" && args[2] != "off")) {
			return false;
		}
		if (actions->isChecked(args[1]) != (args[2] == "on")) {
			shell.trigger(args[1], args[2] == "on");
		}
		return true;
	}
	if (cmd == "action" && args.size() == 2) {
		// an action of the main window, from a window over it too
		ActionCatalog* actions = m_window.actions();
		if (!actions->contains(args[1])) {
			fail("no action " + args[1]);
			return false;
		}
		if (!actions->isEnabled(args[1])) {
			fail("the action " + args[1] + " is disabled");
			return false;
		}
		// queued: an action opening a dialog must not block the script
		QMetaObject::invokeMethod(&m_window, [shell = &m_window, name = args[1]] { shell->actions()->trigger(name); }, Qt::QueuedConnection);
		return true;
	}

	if (cmd == "screenshot" && args.size() <= 2) {
		return !Screenshot::save(m_window.window(), args.value(1)).isEmpty();
	}
	if (cmd == "check-command-editors" && args.size() == 1) {
		// the editor of every command, on a new one, loads without a warning
		if (!core().project()) {
			fail("no project");
			return false;
		}
		const QStringList problems = CommandEditorRegistry::checkEditors(core().project()->projectData());
		for (const QString& problem : problems) {
			fail(problem);
		}
		return problems.isEmpty();
	}
	if (cmd == "check-database-roundtrip" && args.size() == 1) {
		// the database through the window's binding, OK and the merge of rpgsync mode, unchanged
		if (!core().project()) {
			fail("no project");
			return false;
		}
		const QStringList problems = checkDatabaseRoundTrip(*core().project());
		for (const QString& problem : problems) {
			fail(problem);
		}
		return problems.isEmpty();
	}
	if (cmd == "check-command-roundtrip" && args.size() <= 2) {
		// every command of the project through its editor and OK, unchanged:
		// the maps (read from their files), the common events, the battle
		// pages. PART/PARTS: a share of them, for Editors run side by side
		int part = 1;
		int parts = 1;
		if (args.size() == 2) {
			const QStringList share = args[1].split(u'/');
			if (share.size() != 2 || !toInt(share[0], part) || !toInt(share[1], parts) || parts < 1 || part < 1 || part > parts) {
				fail("PART/PARTS expected: " + args[1]);
				return false;
			}
		}
		if (!core().project()) {
			fail("no project");
			return false;
		}
		Project& project = *core().project();
		ProjectData& data = project.projectData();
		QElapsedTimer timer;
		timer.start();
		int checked = 0;
		int failures = 0;
		// a command the same as one checked, in the same block and place, gives the same
		QSet<QString> done;
		auto check = [&](const QString& where, const std::vector<lcf::rpg::EventCommand>& commands,
			const CommandEditorRegistry::Context& context) {
			const int size = static_cast<int>(commands.size());
			for (int i = 0; i < size; ++i) {
				const auto& command = commands[static_cast<size_t>(i)];
				const auto code = static_cast<lcf::rpg::EventCommand::Code>(command.code);
				// the editors open on the first line of a command (not Else, End, a next line...)
				if (EventCommandDefaults::isStructural(code) || CommandEditorRegistry::editorOf(code).isEmpty()) {
					continue;
				}
				++checked;
				// the command, its next lines and the lines of its block at its indent (branches, end)
				QString key = QStringLiteral("%1|%2|%3|%4|").arg(context.mapId).arg(context.battle).arg(context.troopMembers).arg(command.code);
				for (int j = i; j < size; ++j) {
					const auto& line = commands[static_cast<size_t>(j)];
					if (j > i && (line.indent < command.indent
						|| (line.indent == command.indent && !EventCommandDefaults::isStructural(static_cast<lcf::rpg::EventCommand::Code>(line.code)))))
					{
						break;
					}
					if (line.indent == command.indent) {
						key += QString::number(line.code) + u':' + ToQString(line.string) + u':';
						for (const int32_t one : line.parameters) {
							key += QString::number(one) + u',';
						}
						key += u'\n';
					}
				}
				if (done.contains(key)) {
					continue;
				}
				done.insert(key);
				if ((done.size() - 1) % parts != part - 1) {
					continue;
				}
				for (const QString& problem : CommandEditorRegistry::checkRoundTrip(data, commands, i, context)) {
					fail(QStringLiteral("%1 L%2 (%3): %4").arg(where).arg(i + 1).arg(commands[i].code).arg(problem));
					++failures;
				}
			}
		};
		for (const auto& info : project.treeMap().maps) {
			if (info.ID <= 0 || info.type != lcf::rpg::TreeMap::MapType_map) {
				continue;
			}
			auto map = project.loadMap(info.ID);
			if (!map) {
				continue;
			}
			QMap<int, lcf::rpg::Event*> events;
			for (auto& event : map->events) {
				events.insert(event.ID, &event);
			}
			for (const auto& event : map->events) {
				for (size_t page = 0; page < event.pages.size(); ++page) {
					CommandEditorRegistry::Context context;
					context.mapId = info.ID;
					context.events = &events;
					check(QStringLiteral("Map%1 EV%2 P%3").arg(info.ID, 4, 10, QChar('0')).arg(event.ID, 4, 10, QChar('0')).arg(page + 1),
						event.pages[page].event_commands, context);
				}
			}
		}
		for (const auto& common : data.database().commonevents) {
			check(QStringLiteral("CE%1").arg(common.ID, 4, 10, QChar('0')), common.event_commands, {});
		}
		for (const auto& troop : data.database().troops) {
			for (size_t page = 0; page < troop.pages.size(); ++page) {
				CommandEditorRegistry::Context context;
				context.battle = true;
				context.troopMembers = static_cast<int>(troop.members.size());
				check(QStringLiteral("Troop%1 P%2").arg(troop.ID, 4, 10, QChar('0')).arg(page + 1), troop.pages[page].event_commands, context);
			}
		}
		qCInfo(lcAutomation).noquote() << QStringLiteral("command round trip: %1 commands (%2 different) in %3 ms, %4 changed or refused")
			.arg(checked).arg(done.size()).arg(timer.elapsed()).arg(failures);
		return failures == 0;
	}
	if (cmd == "qml-smoke" && args.size() == 2) {
		return qmlSmoke(args[1]);
	}
	if (cmd == "select-map" && args.size() == 2 && toInt(args[1], a)) {
		// by id: map names can repeat; 0 is the project
		if (!m_window.selectNode(a, true)) {
			fail(QString("no map %1 in the map tree").arg(a));
			return false;
		}
		return true;
	}
	if (cmd == "drop-map" && args.size() == 4 && toInt(args[1], a) && toInt(args[2], b)
			&& (args[3] == "above" || args[3] == "below" || args[3] == "on")) {
		// A drag and drop in the map tree: the map pressed, then dropped as
		// its drag drops it
		const int position = args[3] == "above" ? 0 : args[3] == "below" ? 1 : 2;
		if (!m_window.canDrop(a, b, position)) {
			fail(QString("the tree refuses map %1 %2 %3").arg(args[1], args[3], args[2]));
			return false;
		}
		m_window.selectNode(a, true);
		return m_window.dropMap(a, b, position);
	}
	if (cmd == "import-image-dialog" && args.size() == 2) {
		// the window of an image import (transparent colour, zoom), without
		// the file chooser before it
		return ResourceWindows::openImportImage(m_window.handle(), args[1]) != nullptr;
	}
	if (cmd == "expect-project" && args.size() == 2) {
		// the project open: none, or one whose folder has the text
		const QString folder = core().project() ? core().project()->projectDir().absolutePath() : QString();
		const bool none = args[1] == QLatin1String("none");
		if (none ? !folder.isEmpty() : !folder.contains(args[1])) {
			fail(QStringLiteral("the project open is \"%1\"").arg(folder));
			return false;
		}
		return true;
	}
	if (cmd == "palette" && (args.size() == 2 || args.size() == 4) && toInt(args[1], a)) {
		// tiles of the palette of the current layer (0: the first after the eraser row), W x H
		int w = 1, h = 1;
		if (args.size() == 4 && (!toInt(args[2], w) || !toInt(args[3], h))) {
			return false;
		}
		const bool upper = core().layer() == Core::UPPER;
		std::vector<short> selection;
		for (int y = 0; y < h; y++) {
			for (int x = 0; x < w; x++) {
				const int index = a + x + y * 6;
				selection.push_back(core().translate(upper ? index + 162 : index, SAMPLE));
			}
		}
		core().setSelection(selection, w, h);
		return true;
	}
	if (cmd == "expect-start" && args.size() == 5) {
		int map = 0, x = 0, y = 0;
		if (!core().project() || !toInt(args[2], map) || !toInt(args[3], x) || !toInt(args[4], y)) {
			return false;
		}
		const auto& start = core().project()->treeMap().start;
		const QMap<QString, std::array<int, 3>> positions = {
			{"party", {start.party_map_id, start.party_x, start.party_y}},
			{"boat", {start.boat_map_id, start.boat_x, start.boat_y}},
			{"ship", {start.ship_map_id, start.ship_x, start.ship_y}},
			{"airship", {start.airship_map_id, start.airship_x, start.airship_y}},
		};
		if (!positions.contains(args[1])) {
			return false;
		}
		const auto& pos = positions[args[1]];
		if (pos[0] != map || pos[1] != x || pos[2] != y) {
			fail(QString("%1 starts at map %2 (%3,%4)").arg(args[1]).arg(pos[0]).arg(pos[1]).arg(pos[2]));
			return false;
		}
		return true;
	}
	if (cmd == "generate-dungeon" && args.size() >= 5 && toInt(args[1], a)) {
		// generate-dungeon MODE W H SEED [granularity=1|2] [upper-wall=0|1] [surround=0|1]
		//   [room=WxH] [floor-b=0|1] [floor-c=0|1] [extra-b=0|1] [extra-c=0|1] [keep=X,Y]...
		// MODE: 0 winding passage, 1 rooms, 2 maze, 3 open room. Logs the dungeon as text.
		int w = 0, h = 0, seed = 0;
		if (a < 0 || a > 3 || !toInt(args[2], w) || !toInt(args[3], h) || !toInt(args[4], seed)) {
			fail("usage: generate-dungeon MODE W H SEED [OPTION=VALUE]...");
			return false;
		}
		GeneratedDungeon& dungeon = lastDungeon();
		dungeon.map = dungeonSettings(a, w, h);
		dungeon.keep.clear();
		dungeon.seed = static_cast<uint32_t>(seed);
		lcf::rpg::Map& map = dungeon.map;
		for (const QString& option : args.mid(5)) {
			const QString key = option.section('=', 0, 0);
			const QString value = option.section('=', 1);
			const bool on = value != "0";
			if (key == "granularity")
				map.generator_tiles = value == "2" ? lcf::rpg::Map::GeneratorTiles_two : lcf::rpg::Map::GeneratorTiles_one;
			else if (key == "upper-wall")
				map.generator_upper_wall = on;
			else if (key == "surround")
				map.generator_surround = on;
			else if (key == "floor-b")
				map.generator_floor_b = on;
			else if (key == "floor-c")
				map.generator_floor_c = on;
			else if (key == "extra-b")
				map.generator_extra_b = on;
			else if (key == "extra-c")
				map.generator_extra_c = on;
			else if (key == "room") {
				map.generator_width = value.section('x', 0, 0).toInt();
				map.generator_height = value.section('x', 1).toInt();
			} else if (key == "keep")
				dungeon.keep.push_back({value.section(',', 0, 0).toInt(), value.section(',', 1).toInt()});
			else {
				fail("unknown option " + option);
				return false;
			}
		}
		DungeonGenerator::generate(map, dungeon.seed, dungeon.keep);
		qCInfo(lcAutomation).noquote() << "dungeon:\n" + QString::fromStdString(DungeonGenerator::toText(map));
		return true;
	}
	if (cmd == "expect-dungeon-connected" && args.size() == 1) {
		// every floor cell reachable from the others, the keep cells too, the border closed
		const std::string problems = DungeonGenerator::check(lastDungeon().map, lastDungeon().keep);
		if (!problems.empty()) {
			fail(QString::fromStdString(problems));
			return false;
		}
		return true;
	}
	if (cmd == "expect-dungeons-valid" && args.size() == 2 && toInt(args[1], a)) {
		// every mode and option, 3 sizes, seeds 0..N-1: generate twice (same result), check
		int runs = 0, failures = 0;
		const int sizes[3][2] = {{20, 15}, {57, 43}, {120, 90}};
		for (int mode = 0; mode < 4; mode++)
		for (int options = 0; options < 8; options++)
		for (const auto& size : sizes)
		for (int seed = 0; seed < a; seed++) {
			lcf::rpg::Map map = dungeonSettings(mode, size[0], size[1]);
			map.generator_tiles = options & 1 ? lcf::rpg::Map::GeneratorTiles_two : lcf::rpg::Map::GeneratorTiles_one;
			map.generator_upper_wall = options & 2;
			map.generator_surround = options & 4;
			map.generator_width = 2 + seed % 7;
			map.generator_height = 2 + seed % 5;
			const std::vector<DungeonGenerator::Point> keep = {{5, 5}, {size[0] - 1, size[1] - 1}};
			lcf::rpg::Map again = map;
			DungeonGenerator::generate(map, static_cast<uint32_t>(seed), keep);
			DungeonGenerator::generate(again, static_cast<uint32_t>(seed), keep);
			std::string problems = DungeonGenerator::check(map, keep);
			if (again.lower_layer != map.lower_layer || again.upper_layer != map.upper_layer)
				problems += " not deterministic";
			runs++;
			if (!problems.empty() && failures++ < 5)
				qCWarning(lcAutomation).noquote() << QString("dungeon mode %1 options %2 size %3x%4 seed %5: %6\n%7")
					.arg(mode).arg(options).arg(size[0]).arg(size[1]).arg(seed)
					.arg(QString::fromStdString(problems), QString::fromStdString(DungeonGenerator::toText(map)));
		}
		qCInfo(lcAutomation).noquote() << QString("dungeons: %1 generated, %2 invalid").arg(runs).arg(failures);
		if (failures > 0) {
			fail(QString("%1 invalid dungeons").arg(failures));
			return false;
		}
		return true;
	}

	fail("unknown command or wrong arguments");
	return false;
}

bool Automation::qmlSmoke(const QString& file) {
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
		fail("the QML window could not be made: " + component.errorString());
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
		fail("the QML window drew nothing");
		return false;
	}
	if (!image.save(file)) {
		fail("cannot save " + file);
		return false;
	}
	auto* hero = window->findChild<QObject*>(QStringLiteral("smokeHero"));
	const QString name = hero ? hero->property("text").toString() : QString();
	const QString expected = core().project() && !core().project()->database().actors.empty()
		? ToQString(core().project()->database().actors.front().name) : QString();
	if (name != expected) {
		fail(QString("the QML window shows the hero \"%1\", not \"%2\"").arg(name, expected));
		return false;
	}
	// the other way: a name given to the field is in the data and shown
	// (in memory only; put back)
	auto* field = window->findChild<QObject*>(QStringLiteral("smokeHeroField"));
	if (!field) {
		fail("the QML window has no field of the hero's name");
		return false;
	}
	if (!expected.isEmpty()) {
		const QString renamed = expected + QStringLiteral(" (QML)");
		field->setProperty("value", renamed);
		const QString in_data = ToQString(core().project()->database().actors.front().name);
		const QString shown = hero->property("text").toString();
		field->setProperty("value", expected);
		if (in_data != renamed || shown != renamed) {
			fail(QString("the name given to the QML field is \"%1\" in the data, \"%2\" in the window").arg(in_data, shown));
			return false;
		}
	}
	qCInfo(lcAutomation).noquote() << QString("QML window: style %1, %2x%3, hero \"%4\" (read and written)")
		.arg(QQuickStyle::name()).arg(image.width()).arg(image.height()).arg(name);
	return true;
}


bool Automation::databaseFile(const QStringList& args) {
	// as another program (rpgsync) reads and writes it, apart from the Editor;
	// expect-database: the one of the project, as read (again)
	auto project = core().project();
	const bool in_project = args[0] == "expect-database";
	std::unique_ptr<lcf::rpg::Database> database = project && !in_project ? project->readDatabase() : nullptr;
	if (!project || (!in_project && !database)) {
		fail("cannot read the database file");
		return false;
	}
	JsonT<lcf::rpg::Database> json;
	json.setData(in_project ? &project->database() : database.get());
	const QString& pointer = args[1];
	const QString value = args.mid(2).join(u' ');
	if (!json.exists(pointer)) {
		fail("no value " + pointer + " in the database");
		return false;
	}
	if (args[0] != "edit-database-file") {
		const QString shown = json.value(pointer).toString();
		if (shown != value) {
			fail(QStringLiteral("the database %1 has \"%2\" at %3, not \"%4\"")
				.arg(in_project ? QStringLiteral("of the project") : QStringLiteral("file"), shown, pointer, value));
			return false;
		}
		return true;
	}
	// a number for the numbers
	const QVariant current = json.value(pointer);
	bool number = false;
	const int as_number = value.toInt(&number);
	if (!json.set(pointer, current.typeId() == QMetaType::QString || !number ? QVariant(value) : QVariant(as_number))) {
		fail("cannot write " + value + " at " + pointer);
		return false;
	}
	const std::string path = project->databaseFile().toStdString();
	const bool saved = project->projectType() == FileFinder::ProjectType::Legacy
		? lcf::LDB_Reader::Save(path, *database, project->encoding().toStdString())
		: lcf::LDB_Reader::SaveXml(path, *database);
	if (!saved) {
		fail("cannot write the database file");
		return false;
	}
	qCInfo(lcAutomation).noquote() << "database file changed:" << pointer << "=" << value;
	return true;
}

bool Automation::treeFile(const QStringList& args) {
	// as another program (rpgsync) reads and writes it, apart from the Editor
	auto project = core().project();
	std::unique_ptr<lcf::rpg::TreeMap> tree = project ? project->readTreeMap() : nullptr;
	if (!tree) {
		fail("cannot read the map tree file");
		return false;
	}
	auto entry = [&tree](int id) -> lcf::rpg::MapInfo* {
		for (auto& map : tree->maps) {
			if (map.ID == id)
				return &map;
		}
		return nullptr;
	};
	const QString& op = args[1];
	int id = 0, other = 0;
	lcf::rpg::MapInfo* map = args.size() >= 3 && toInt(args[2], id) && id > 0 ? entry(id) : nullptr;
	QString usage;
	if (op == "rename" && args.size() == 4 && map) {
		map->name = ToDBString(args[3]);
	} else if (op == "expanded" && args.size() == 4 && map && (args[3] == "on" || args[3] == "off")) {
		map->expanded_node = args[3] == "on";
	} else if (op == "add" && (args.size() == 3 || args.size() == 4) && toInt(args[2], other)
			&& (other == 0 || entry(other))) {
		// a new map, last under its parent, with a blank map file
		id = 1;
		while (entry(id) || QFileInfo::exists(project->mapFile(id)))
			id++;
		lcf::rpg::MapInfo info;
		info.ID = id;
		info.name = ToDBString(args.size() == 4 ? args[3] : QString("MAP%1").arg(id, 4, 10, QChar(u'0')));
		info.parent_map = other;
		info.type = lcf::rpg::TreeMap::MapType_map;
		tree->maps.push_back(info);
		std::sort(tree->maps.begin(), tree->maps.end(),
			[](const lcf::rpg::MapInfo& a, const lcf::rpg::MapInfo& b) { return a.ID < b.ID; });
		tree->tree_order.push_back(id);
		lcf::rpg::Map blank = MapTools::newMap();
		const std::string file = project->mapFile(id).toStdString();
		const auto engine = lcf::GetEngineVersion(project->database());
		if (project->projectType() == FileFinder::ProjectType::EasyRpg
				? !lcf::LMU_Reader::SaveXml(file, blank, engine)
				: !lcf::LMU_Reader::Save(file, blank, engine, project->encoding().toStdString())) {
			fail("cannot write the map file");
			return false;
		}
	} else if (op == "remove" && args.size() == 3 && map) {
		// with what it holds; its files stay
		std::vector<int> gone{id};
		for (size_t i = 0; i < gone.size(); i++) {
			for (const auto& child : tree->maps) {
				if (child.ID != 0 && child.parent_map == gone[i])
					gone.push_back(child.ID);
			}
		}
		auto removed = [&gone](int map_id) { return std::find(gone.begin(), gone.end(), map_id) != gone.end(); };
		tree->maps.erase(std::remove_if(tree->maps.begin(), tree->maps.end(),
			[&](const lcf::rpg::MapInfo& info) { return removed(info.ID); }), tree->maps.end());
		tree->tree_order.erase(std::remove_if(tree->tree_order.begin(), tree->tree_order.end(), removed),
			tree->tree_order.end());
	} else if (op == "move" && args.size() == 4 && map && toInt(args[3], other) && other != id
			&& (other == 0 || entry(other))) {
		// last under its new parent (not under itself)
		for (int above = other; above != 0; above = entry(above) ? entry(above)->parent_map : 0) {
			if (above == id) {
				fail("a map cannot go under itself");
				return false;
			}
		}
		map->parent_map = other;
		auto& order = tree->tree_order;
		order.erase(std::remove(order.begin(), order.end(), id), order.end());
		order.push_back(id);
	} else if (op != "rewrite" || args.size() != 2) {
		fail("usage: edit-tree-file rename ID NAME | expanded ID on|off | add PARENT [NAME] | remove ID | move ID PARENT | rewrite");
		return false;
	}
	if (op == "add" || op == "remove" || op == "move") {
		// the tree order as RPG Maker writes it: depth first, the children
		// in their order, with their depths
		std::vector<int32_t> order{0};
		std::function<void(int, int)> walk = [&](int parent, int depth) {
			for (int32_t child : tree->tree_order) {
				lcf::rpg::MapInfo* info = child != 0 ? entry(child) : nullptr;
				if (info && info->parent_map == parent) {
					info->indentation = depth;
					order.push_back(child);
					walk(child, depth + 1);
				}
			}
		};
		walk(0, 1);
		tree->tree_order = order;
	}
	const std::string path = project->treeMapFile().toStdString();
	const auto engine = lcf::GetEngineVersion(project->database());
	const bool saved = project->projectType() == FileFinder::ProjectType::Legacy
		? lcf::LMT_Reader::Save(path, *tree, engine, project->encoding().toStdString())
		: lcf::LMT_Reader::SaveXml(path, *tree, engine);
	if (!saved) {
		fail("cannot write the map tree file");
		return false;
	}
	qCInfo(lcAutomation).noquote() << "map tree file changed:" << args.mid(1).join(u' ') << (op == "add" ? QString("(map %1)").arg(id) : QString());
	return true;
}
