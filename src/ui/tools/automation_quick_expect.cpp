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

#include "automation_quick_commands.h"
#include "automation_quick_items.h"
#include "common/logging.h"
#include <QQuickItem>
#include <QQuickWindow>
#include <QScreen>
#include <algorithm>

using namespace QuickItems;

namespace {

/** What a control shows; the window itself (its objectName): its title. False once failed */
bool readText(AutomationQuick& quick, const QString& name, QString& text) {
	const QQuickWindow* window = quick.window();
	if (!window->objectName().isEmpty() && name == window->objectName()) {
		text = window->title();
		return true;
	}
	QQuickItem* item = quick.require(name, "control");
	if (item) {
		text = shownText(item);
	}
	return item;
}

bool expect(AutomationQuick& quick, const QStringList& args) {
	const QString expected = textFrom(args, 2);
	QString text;
	if (!readText(quick, args[1], text)) {
		return false;
	}
	return text.contains(expected)
		|| quick.fail(QStringLiteral("%1 does not show \"%2\", it shows:\n%3").arg(args[1], expected, text));
}

bool expectNot(AutomationQuick& quick, const QStringList& args) {
	const QString expected = textFrom(args, 2);
	QString text;
	if (!readText(quick, args[1], text)) {
		return false;
	}
	return !text.contains(expected) || quick.fail(QStringLiteral("%1 shows \"%2\"").arg(args[1], expected));
}

/** A state of an action or a control: its property, its words in the messages */
struct State {
	const char* property;
	const char* on;
	const char* off;
};
constexpr State enabled{"enabled", "enabled", "disabled"};
constexpr State checked{"checked", "checked", "unchecked"};
constexpr State shown{"shown", "shown", "hidden"};

bool wrongState(AutomationQuick& quick, const QString& name, const State& state, bool on) {
	return quick.fail(QStringLiteral("%1 is not %2").arg(name, QLatin1String(on ? state.on : state.off)));
}

/** A control without the property has it off */
bool expectState(AutomationQuick& quick, const QObject* control, const QString& name, const State& state, bool on) {
	return control->property(state.property).toBool() == on || wrongState(quick, name, state, on);
}

/** An action without the property fails, on or off */
bool expectActionState(AutomationQuick& quick, const QObject* action, const QString& name, const State& state, bool on) {
	const QVariant value = action->property(state.property);
	return (value.isValid() && value.toBool() == on) || wrongState(quick, name, state, on);
}

/** An action of the menus of the map, which is no item: a child of the window; null for none */
QObject* menuAction(const AutomationQuick& quick, const QStringList& args) {
	// a submenu too, enabled or not
	QObject* action = args.size() == 3 ? quick.window()->findChild<QObject*>(args[1]) : nullptr;
	return action && (action->inherits("QQuickAction") || (args[0] == QLatin1String("expect-enabled") && action->inherits("QQuickPopup")))
		? action : nullptr;
}

/** NAME on/off: an action of the menus of the map, else a control (its name may be several words) */
bool expectOnOff(AutomationQuick& quick, const QStringList& args, const State& state) {
	const QString name = args.mid(1, args.size() - 2).join(u' ');
	const bool on = args.last() == QLatin1String("on");
	if (const QObject* action = menuAction(quick, args)) {
		return expectActionState(quick, action, name, state, on);
	}
	const QQuickItem* item = quick.require(name, "control");
	return item && expectState(quick, item, name, state, on);
}

bool expectEnabled(AutomationQuick& quick, const QStringList& args) {
	return expectOnOff(quick, args, enabled);
}

bool expectChecked(AutomationQuick& quick, const QStringList& args) {
	return expectOnOff(quick, args, checked);
}

// an action of the menus of the map only
bool expectShown(AutomationQuick& quick, const QStringList& args) {
	const QObject* action = menuAction(quick, args);
	return action ? expectActionState(quick, action, args[1], shown, args[2] == QLatin1String("on")) : quick.leave();
}

// shown: visible with its parents and not of zero size (a tab hidden by its
// width); a control not there (left out of a list) is not shown
bool expectVisible(AutomationQuick& quick, const QStringList& args) {
	const QString name = args.mid(1, args.size() - 2).join(u' ');
	const QQuickItem* item = quick.item(name);
	const bool shown = item && item->isVisible() && item->width() > 0 && item->height() > 0;
	return shown == (args.last() == QLatin1String("on"))
		|| quick.fail(QStringLiteral("%1 is %2").arg(name, QLatin1String(!item ? "not there" : shown ? "shown" : "hidden")));
}

// an entry of a combo box (Ez.ComboBox.optionEnabled)
bool expectOptionEnabled(AutomationQuick& quick, const QStringList& args) {
	int index = 0;
	if (!toInt(args[2], index)) {
		return quick.usage();
	}
	QQuickItem* item = quick.item(args[1]);
	QVariant option;
	if (!item || !QMetaObject::invokeMethod(item, "optionEnabled", Q_RETURN_ARG(QVariant, option), Q_ARG(QVariant, index))) {
		return quick.fail("no combo box " + args[1]);
	}
	const bool on = args[3] == QLatin1String("on");
	return option.toBool() == on
		|| quick.fail(QStringLiteral("the option %1 of %2 is not %3").arg(args[2], args[1], QLatin1String(on ? enabled.on : enabled.off)));
}

// the tab shown of a tab bar
bool expectTab(AutomationQuick& quick, const QStringList& args) {
	const QQuickItem* bar = quick.requireTabBar(args[1]);
	if (!bar) {
		return false;
	}
	const QString expected = textFrom(args, 2);
	const auto* tab = bar->property("currentItem").value<QQuickItem*>();
	const QString text = tab ? buttonText(tab) : QString();
	return text == expected || quick.fail(QStringLiteral("%1 shows the tab \"%2\", not \"%3\"").arg(args[1], text, expected));
}

// a pop-up menu (one of its items is shown), or a pop-up in a window of its own
bool expectMenu(AutomationQuick& quick, const QStringList& args) {
	if (args[1] != QLatin1String("shown") && args[1] != QLatin1String("none")) {
		return quick.usage();
	}
	const auto items = popupsFirst(quick.window());
	const bool menu = !popupWindows(quick.window()).isEmpty() || std::ranges::any_of(items, [](const QQuickItem* item) {
		return item->inherits("QQuickMenuItem") && item->isVisible();
	});
	return menu == (args[1] == QLatin1String("shown")) || quick.fail(menu ? "a menu is shown" : "no menu shown");
}

// the menu shown opens at the point of the item (where it was clicked), its
// top-left corner there; flipped over it where the usable screen ends (the
// Dock, the menu bar), as the menus of the system
bool expectMenuAt(AutomationQuick& quick, const QStringList& args) {
	int x = 0, y = 0;
	if (!toInts(args, 2, {&x, &y})) {
		return quick.usage();
	}
	const QQuickWindow* window = quick.window();
	const QQuickItem* item = quick.require(args[1]);
	if (!item) {
		return false;
	}
	const QPointF point = window->mapToGlobal(item->mapToScene(QPointF(x, y)));
	const QQuickItem* menu = shownPopup(quick.window());
	if (!menu) {
		return quick.fail("no menu shown");
	}
	const QRectF place(menu->window()->mapToGlobal(menu->mapToScene(QPointF(0, 0))), menu->size());
	const QRect screen = window->screen() ? window->screen()->availableGeometry() : QRect();
	QPointF expected = point;
	if (!screen.isEmpty() && point.x() + place.width() > screen.right() + 1) {
		expected.rx() -= place.width();
	}
	if (!screen.isEmpty() && point.y() + place.height() > screen.bottom() + 1) {
		expected.ry() -= place.height();
	}
	const QPointF offset = place.topLeft() - expected;
	qCInfo(lcAutomation).noquote() << QStringLiteral("menu %1x%2 at %3,%4 of %5%6 (offset %7,%8)")
		.arg(place.width()).arg(place.height())
		.arg(place.x() - point.x() + x).arg(place.y() - point.y() + y).arg(args[1])
		.arg(expected != point ? QStringLiteral(", flipped at the edge of the screen (%1x%2)").arg(screen.width()).arg(screen.height()) : QString())
		.arg(offset.x()).arg(offset.y());
	return (std::abs(offset.x()) <= 1 && std::abs(offset.y()) <= 1)
		|| quick.fail(QStringLiteral("the menu is not at %1,%2 of %3: offset %4,%5").arg(x).arg(y).arg(args[1]).arg(offset.x()).arg(offset.y()));
}

}

std::span<const AutomationQuickCommand> AutomationQuickCommands::expectations() {
	static const AutomationQuickCommand commands[] = {
		{"expect", "NAME TEXT", 2, -1, expect},
		{"expect-not", "NAME TEXT", 2, -1, expectNot},
		{"expect-enabled", "NAME on/off", 2, -1, expectEnabled},
		{"expect-checked", "NAME on/off", 2, -1, expectChecked},
		{"expect-shown", "ACTION on/off", 2, 2, expectShown},
		{"expect-visible", "NAME on/off", 2, -1, expectVisible},
		{"expect-option-enabled", "NAME INDEX on/off", 3, 3, expectOptionEnabled},
		{"expect-tab", "NAME TEXT", 2, -1, expectTab},
		{"expect-menu", "shown/none", 1, 1, expectMenu},
		{"expect-menu-at", "NAME X Y", 3, 3, expectMenuAt},
	};
	return commands;
}
