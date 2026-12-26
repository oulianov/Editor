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
#include "common/edit_locks.h"
#include "common/logging.h"
#include "qmlbinding/qml_engine.h"
#include <QCoreApplication>
#include <QEvent>
#include <QHash>
#include <QMutex>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSet>
#include <algorithm>
#include <private/qhooks_p.h>
#include <private/qqmlcontextdata_p.h>
#include <private/qqmldata_p.h>

namespace {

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

bool log(Automation&, const QStringList& args) {
	qCInfo(lcAutomation).noquote() << args.mid(1).join(' ');
	return true;
}

bool gc(Automation&, const QStringList&) {
	collectGarbage();
	return true;
}

bool objectsMark(Automation&, const QStringList&) {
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

// as many objects of a class (part of its name) made since objects-mark still there
bool expectObjects(Automation& script, const QStringList& args) {
	int expected = 0;
	if (!toInt(args[2], expected)) {
		return script.usage();
	}
	collectGarbage();
	ObjectCensus& c = census();
	QMutexLocker locker(&c.mutex);
	int found = 0;
	for (QObject* object : std::as_const(c.objects))
		found += QString::fromLatin1(object->metaObject()->className()).contains(args[1]) ? 1 : 0;
	if (found != expected) {
		script.fail(QStringLiteral("%1 object(s) %2 made since objects-mark are there, not %3").arg(found).arg(args[1]).arg(expected));
		return false;
	}
	return true;
}

// the objects made since objects-mark still there, by class (the
// N most numerous); with a class: where some of them come from
bool objectsLog(Automation& script, const QStringList& args) {
	int top = 20;
	if (args.size() >= 2 && !toInt(args[1], top))
		return script.usage();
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
			return script.usage();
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

// what the editors open hold (EditLocks), in the order taken
bool expectLocks(Automation& script, const QStringList& args) {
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
		script.fail(QStringLiteral("the locks held are \"%1\", not \"%2\"").arg(shown, expected));
		return false;
	}
	return true;
}

}

std::span<const AutomationCommand> AutomationCommands::diagnostics() {
	static const AutomationCommand commands[] = {
		{"log", "TEXT...", 0, -1, log},
		{"gc", "", 0, 0, gc},
		{"objects-mark", "", 0, 0, objectsMark},
		{"expect-objects", "CLASS N", 2, 2, expectObjects},
		{"objects-log", "[N [CLASS [PLACES]]]", 0, 3, objectsLog},
		{"expect-locks", "KIND...", 1, -1, expectLocks},
	};
	return commands;
}
