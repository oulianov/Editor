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
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickItem>
#include <QQuickWindow>
#include <algorithm>
#include <optional>
#include <qpa/qwindowsysteminterface.h>

using namespace QuickItems;

namespace {

bool isOption(const QQuickItem* item) {
	return item->inherits("QQuickCheckBox") || item->inherits("QQuickRadioButton") || item->inherits("QQuickSwitch");
}

/** In something that scrolls: what it shows is not bounded by the window */
bool scrolls(const QQuickItem* item) {
	for (const QQuickItem* parent = item->parentItem(); parent; parent = parent->parentItem()) {
		if (parent->inherits("QQuickFlickable")) {
			return true;
		}
	}
	return false;
}

/** Where a Text item draws its text, in the scene */
QRectF textRect(const QQuickItem* text) {
	const qreal width = text->property("contentWidth").toReal();
	const qreal height = text->property("contentHeight").toReal();
	const int horizontal = text->property("effectiveHorizontalAlignment").toInt();
	const int vertical = text->property("verticalAlignment").toInt();
	qreal x = 0;
	if (horizontal & Qt::AlignRight) {
		x = text->width() - width;
	} else if (horizontal & Qt::AlignHCenter) {
		x = (text->width() - width) / 2;
	}
	qreal y = 0;
	if (vertical & Qt::AlignBottom) {
		y = text->height() - height;
	} else if (vertical & Qt::AlignVCenter) {
		y = (text->height() - height) / 2;
	}
	return text->mapRectToScene(QRectF(x, y, width, height));
}

/** The first Text item in an item (itself included) */
QQuickItem* findText(QQuickItem* item) {
	if (!item) {
		return nullptr;
	}
	if (item->inherits("QQuickText")) {
		return item;
	}
	for (QQuickItem* child : item->childItems()) {
		if (QQuickItem* text = findText(child)) {
			return text;
		}
	}
	return nullptr;
}

/** What an option draws: its box and its text, without its padding */
QRectF optionRect(QQuickItem* option) {
	QRectF rect;
	if (auto* indicator = option->property("indicator").value<QQuickItem*>(); indicator && indicator->isVisible()) {
		rect = sceneRect(indicator);
	}
	auto* content = option->property("contentItem").value<QQuickItem*>();
	if (QQuickItem* text = findText(content); text && !option->property("text").toString().isEmpty()) {
		rect = rect.united(textRect(text));
	} else if (content) {
		rect = rect.united(sceneRect(content));
	}
	return rect.isNull() ? sceneRect(option) : rect;
}

/** An option and what it draws, in the scene */
using Option = std::pair<QQuickItem*, QRectF>;

/** The options of a window */
QList<Option> optionBounds(QQuickWindow* window) {
	QList<Option> options;
	for (QQuickItem* item : all(window)) {
		if (isOption(item) && item->isVisible()) {
			options.append({item, optionRect(item)});
		}
	}
	return options;
}

/** The space between two options of one column (negative: they overlap); none when side by side */
std::optional<qreal> optionClearance(const Option& first, const Option& second) {
	const auto& [a, bounds_a] = first;
	const auto& [b, bounds_b] = second;
	if (a->parentItem() != b->parentItem() || bounds_a.left() >= bounds_b.right() || bounds_b.left() >= bounds_a.right()) {
		return std::nullopt;
	}
	return std::max(bounds_a.top(), bounds_b.top()) - std::min(bounds_a.bottom(), bounds_b.bottom());
}

/** Calls report(first, second, space) for the options of one column closer than space pixels */
template <typename Report>
void closeOptions(QQuickWindow* window, qreal space, Report report) {
	const auto options = optionBounds(window);
	for (qsizetype i = 0; i < options.size(); ++i) {
		for (qsizetype j = i + 1; j < options.size(); ++j) {
			const auto gap = optionClearance(options[i], options[j]);
			if (gap && *gap < space) {
				report(options[i], options[j], *gap);
			}
		}
	}
}

bool checkLayout(AutomationQuick& quick, const QStringList&) {
	QQuickWindow* window = quick.window();
	// the window has its size (its resize may still be queued), the layouts follow when it is drawn
	QWindowSystemInterface::flushWindowSystemEvents();
	window->grabWindow();

	int problems = 0;
	const QRectF bounds(0, 0, window->width(), window->height());
	auto report = [&](const QString& message) {
		problems++;
		quick.fail(message);
	};
	for (QQuickItem* item : all(window)) {
		if (!item->isVisible() || item->width() <= 0 || item->height() <= 0) {
			continue;
		}
		if (isControl(item)) {
			// smaller than it needs: its text or its box is cut (one pixel of
			// rounding is fine); fields scroll their text, they can be
			// narrower, and a scroll view is smaller than what it scrolls
			const bool needs_width = isButton(item) || item->inherits("QQuickComboBox") || item->inherits("QQuickSpinBox");
			const qreal width = needs_width ? item->implicitWidth() : 0;
			const bool scroll_view = item->inherits("QQuickScrollView");
			if (!scroll_view && (item->width() + 1 < width || item->height() + 1 < item->implicitHeight())) {
				report(QStringLiteral("squeezed: %1 is %2x%3, needs %4x%5").arg(describe(item))
					.arg(qRound(item->width())).arg(qRound(item->height()))
					.arg(qRound(width)).arg(qRound(item->implicitHeight())));
			}
			// past the edge of the window (what scrolls is not)
			const QRectF rect = sceneRect(item);
			if (!scrolls(item) && !bounds.adjusted(-1, -1, 1, 1).contains(rect)) {
				report(QStringLiteral("outside the window: %1 at %2, the window is %3x%4").arg(describe(item), rectText(rect))
					.arg(window->width()).arg(window->height()));
			}
		}
		// a text wider or taller than its item, unless elided on purpose
		if (item->inherits("QQuickText") && item->property("elide").toInt() == Qt::ElideNone
				&& !item->property("text").toString().isEmpty()) {
			const bool wraps = item->property("wrapMode").toInt() != 0;
			const qreal content_width = item->property("contentWidth").toReal();
			const qreal content_height = item->property("contentHeight").toReal();
			if ((!wraps && content_width > item->width() + 1) || content_height > item->height() + 1) {
				report(QStringLiteral("cut text: %1 \"%2\" is %3x%4, its text %5x%6").arg(describe(item),
					item->property("text").toString().left(40)).arg(qRound(item->width())).arg(qRound(item->height()))
					.arg(qRound(content_width)).arg(qRound(content_height)));
			}
		}
	}
	// check boxes and radio buttons never touch
	closeOptions(window, 1, [&](const Option& first, const Option& second, qreal gap) {
		report(QStringLiteral("overlapping options: %1 and %2 (%3px apart)").arg(describe(first.first), describe(second.first)).arg(gap));
	});
	qCInfo(lcAutomation).noquote() << QStringLiteral("layout of %1 (%2x%3, minimum %4x%5): %6 problem(s)")
		.arg(window->objectName()).arg(window->width()).arg(window->height())
		.arg(window->minimumWidth()).arg(window->minimumHeight()).arg(problems);
	// each problem is a failure, reported already
	return true;
}

bool checkDisabled(AutomationQuick& quick, const QStringList&) {
	QQuickWindow* window = quick.window();
	// a disabled control is faded (Ez.Metrics.disabledOpacity): Breeze draws
	// it nearly as an enabled one with Kirigami's basic theme
	constexpr qreal faded = 0.7;
	int problems = 0;
	for (QQuickItem* item : all(window)) {
		if (!item->isVisible() || item->isEnabled() || item->width() <= 0 || item->height() <= 0) {
			continue;
		}
		QQuickItem* parent = item->parentItem();
		// the text inside a combo box or a spin box is the box's
		const bool inner_field = parent && (parent->inherits("QQuickComboBox") || parent->inherits("QQuickSpinBox"));
		const bool control = isButton(item) || item->inherits("QQuickComboBox") || item->inherits("QQuickSpinBox")
			|| item->inherits("QQuickSlider") || item->inherits("QQuickLabel")
			|| ((item->inherits("QQuickTextField") || item->inherits("QQuickTextArea")) && !inner_field);
		if (!control) {
			continue;
		}
		qreal opacity = 1;
		for (QQuickItem* up = item; up; up = up->parentItem()) {
			opacity *= up->opacity();
		}
		if (opacity > faded) {
			problems++;
			quick.fail(QStringLiteral("drawn as enabled: %1 is disabled, at opacity %2").arg(describe(item)).arg(opacity));
		}
	}
	qCInfo(lcAutomation).noquote() << QStringLiteral("disabled controls of %1: %2 problem(s)")
		.arg(window->objectName()).arg(problems);
	return true;
}

bool checkOptionSpacing(AutomationQuick& quick, const QStringList& args) {
	int space = 0;
	if (!toInt(args[1], space) || space < 0) {
		return quick.usage();
	}
	closeOptions(quick.window(), space, [&](const Option& first, const Option& second, qreal gap) {
		quick.fail(QStringLiteral("options %1 and %2 have %3px clearance, require %4px (%5 and %6)")
			.arg(describe(first.first), describe(second.first)).arg(gap).arg(space)
			.arg(rectText(first.second), rectText(second.second)));
	});
	return true;
}

bool inspectControls(AutomationQuick& quick, const QStringList& args) {
	QJsonArray controls;
	for (QQuickItem* item : all(quick.window())) {
		const bool section = item->property("body").value<QQuickItem*>() && item->property("title").isValid();
		if (!isControl(item) && !section) {
			continue;
		}
		QJsonObject control{{"name", item->objectName()}, {"enabled", item->isEnabled()}, {"visible", item->isVisible()}};
		if (item->inherits("QQuickSpinBox")) {
			control.insert("type", "spin");
			control.insert("value", item->property("value").toInt());
			control.insert("minimum", item->property("from").toInt());
			control.insert("maximum", item->property("to").toInt());
		} else if (item->inherits("QQuickComboBox")) {
			control.insert("type", "combo");
			control.insert("value", item->property("currentIndex").toInt());
			QJsonArray texts;
			const int count = item->property("count").toInt();
			for (int i = 0; i < count; ++i) {
				QString text;
				QMetaObject::invokeMethod(item, "textAt", Q_RETURN_ARG(QString, text), Q_ARG(int, i));
				texts.append(text);
			}
			control.insert("items", texts);
		} else if (isButton(item) && item->property("checkable").toBool()) {
			control.insert("type", "check");
			control.insert("value", item->property("checked").toBool());
			control.insert("text", buttonText(item));
		} else if (item->inherits("QQuickTextField")) {
			control.insert("type", "text");
			control.insert("value", item->property("text").toString());
		} else if (item->inherits("QQuickTextArea")) {
			control.insert("type", "plain-text");
			control.insert("value", item->property("text").toString());
		} else if (section) {
			control.insert("type", "group");
			control.insert("text", item->property("title").toString());
		} else {
			continue;
		}
		const QRectF rect = sceneRect(item);
		control.insert("x", qRound(rect.x()));
		control.insert("y", qRound(rect.y()));
		control.insert("width", qRound(rect.width()));
		control.insert("height", qRound(rect.height()));
		control.insert("minimumWidth", qRound(item->implicitWidth()));
		controls.append(control);
	}
	QFile file(args[1]);
	return file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(controls).toJson()) >= 0;
}

}

std::span<const AutomationQuickCommand> AutomationQuickCommands::layout() {
	static const AutomationQuickCommand commands[] = {
		{"check-layout", "", 0, 0, checkLayout},
		{"check-disabled", "", 0, 0, checkDisabled},
		{"check-option-spacing", "PIXELS", 1, 1, checkOptionSpacing},
		{"inspect-controls", "FILE", 1, 1, inspectControls},
	};
	return commands;
}
