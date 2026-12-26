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

#include "automation_quick_items.h"
#include <QAbstractItemModel>
#include <QGuiApplication>
#include <QQuickItem>
#include <QQuickWindow>
#include <algorithm>

namespace {

/** Adds every item of a tree, the hidden ones too */
void collect(QQuickItem* item, QList<QQuickItem*>& items) {
	if (!item) {
		return;
	}
	items.append(item);
	for (QQuickItem* child : item->childItems()) {
		collect(child, items);
	}
}

/** The lines of a list model: the cells of a line separated by " | ", the current one marked with ">" */
QString modelText(const QAbstractItemModel* model, int current, const QString& role) {
	int text_role = Qt::DisplayRole;
	if (!role.isEmpty()) {
		text_role = model->roleNames().key(role.toUtf8(), Qt::DisplayRole);
	}
	QStringList lines;
	for (int row = 0; row < model->rowCount(); ++row) {
		QStringList cells;
		for (int column = 0; column < model->columnCount(); ++column) {
			cells << model->index(row, column).data(text_role).toString();
		}
		lines << (row == current ? QStringLiteral("> ") : QStringLiteral("  ")) + cells.join(QStringLiteral(" | "));
	}
	return lines.join(u'\n');
}

}

QList<QQuickItem*> QuickItems::tree(QQuickItem* item) {
	QList<QQuickItem*> items;
	collect(item, items);
	return items;
}

QList<QQuickWindow*> QuickItems::popupWindows(const QQuickWindow* window) {
	QList<QQuickWindow*> popups;
	for (QWindow* top : QGuiApplication::topLevelWindows()) {
		auto* quick = qobject_cast<QQuickWindow*>(top);
		if (!quick || quick == window || !quick->isVisible() || quick->type() != Qt::Popup) {
			continue;
		}
		// over this window (a submenu: over its menu)
		const QWindow* parent = quick->transientParent();
		while (parent && parent != window && parent->type() == Qt::Popup) {
			parent = parent->transientParent();
		}
		if (!parent || parent == window) {
			popups.prepend(quick);
		}
	}
	return popups;
}

QList<QQuickItem*> QuickItems::all(QQuickWindow* window) {
	QList<QQuickItem*> items;
	collect(window->contentItem(), items);
	for (QQuickWindow* popup : popupWindows(window)) {
		collect(popup->contentItem(), items);
	}
	return items;
}

QList<QQuickItem*> QuickItems::popupsFirst(QQuickWindow* window) {
	QList<QQuickItem*> items;
	for (QQuickWindow* popup : popupWindows(window)) {
		collect(popup->contentItem(), items);
	}
	collect(window->contentItem(), items);
	return items;
}

QList<QQuickItem*> QuickItems::searchOrder(QQuickWindow* window) {
	QList<QQuickItem*> popups;
	for (QQuickWindow* popup : popupWindows(window)) {
		popups += all(popup);
	}
	QList<QQuickItem*> others;
	for (QQuickItem* item : all(window)) {
		bool in_popup = item->window() != window;
		for (const QQuickItem* parent = item; parent && !in_popup; parent = parent->parentItem()) {
			in_popup = parent->inherits("QQuickOverlay");
		}
		(in_popup ? popups : others).append(item);
	}
	return popups + others;
}

QQuickItem* QuickItems::named(const QList<QQuickItem*>& items, const QString& name) {
	QQuickItem* hidden = nullptr;
	for (QQuickItem* item : items) {
		if (item->objectName() == name) {
			if (item->isVisible()) {
				return item;
			}
			hidden = hidden ? hidden : item;
		}
	}
	return hidden;
}

QQuickItem* QuickItems::find(QQuickWindow* window, const QString& name) {
	const auto items = searchOrder(window);
	if (QQuickItem* item = named(items, name)) {
		return item;
	}
	// a button by its text
	QQuickItem* hidden = nullptr;
	for (QQuickItem* item : items) {
		if (isButton(item)) {
			const QString text = buttonText(item);
			if (text == name || text == name + QStringLiteral("...")) {
				if (item->isVisible()) {
					return item;
				}
				hidden = hidden ? hidden : item;
			}
		}
	}
	return hidden;
}

QQuickItem* QuickItems::shownPopup(QQuickWindow* window) {
	for (QQuickItem* item : all(window)) {
		if (item->inherits("QQuickPopupItem") && item->isVisible() && item->width() > 0) {
			return item;
		}
	}
	return nullptr;
}

bool QuickItems::isItemView(const QQuickItem* item) {
	return item->inherits("QQuickItemView");
}

bool QuickItems::isButton(const QQuickItem* item) {
	return item->inherits("QQuickAbstractButton");
}

bool QuickItems::isControl(const QQuickItem* item) {
	// the text fields are text items, not QQuickControls; those of a combo
	// box or a spin box are their parts
	if (item->inherits("QQuickTextField") || item->inherits("QQuickTextArea")) {
		const QQuickItem* parent = item->parentItem();
		return !parent || (!parent->inherits("QQuickComboBox") && !parent->inherits("QQuickSpinBox"));
	}
	return item->inherits("QQuickControl") && !item->inherits("QQuickScrollBar")
		&& !item->inherits("QQuickScrollIndicator") && !item->inherits("QQuickToolTip");
}

QString QuickItems::buttonText(const QQuickItem* item) {
	return item->property("text").toString().remove(u'&');
}

QString QuickItems::shownText(QQuickItem* item) {
	// an item drawing what it shows itself (Ez.ArrayTable) says it
	if (item->metaObject()->indexOfMethod("automationText()") >= 0) {
		QVariant text;
		QMetaObject::invokeMethod(item, "automationText", Q_RETURN_ARG(QVariant, text));
		return text.toString();
	}
	if (item->inherits("QQuickComboBox")) {
		return item->property("displayText").toString();
	}
	if (item->inherits("QQuickSpinBox")) {
		const QVariant shown = item->property("displayText");
		return shown.isValid() ? shown.toString() : item->property("value").toString();
	}
	if (item->inherits("QQuickProgressBar")) {
		// "3/10", "busy" while the end is not known
		if (item->property("indeterminate").toBool()) {
			return QStringLiteral("busy");
		}
		return QStringLiteral("%1/%2").arg(item->property("value").toDouble()).arg(item->property("to").toDouble());
	}
	if (item->inherits("QQuickTabBar")) {
		QStringList names;
		const int count = item->property("count").toInt();
		for (int i = 0; i < count; ++i) {
			QQuickItem* tab = itemAt(item, i);
			names << (tab ? buttonText(tab) : QString());
		}
		return names.join(QStringLiteral(" | "));
	}
	if (item->inherits("QQuickDialogButtonBox")) {
		// its buttons from left to right, as the platform orders them
		QList<QQuickItem*> buttons;
		const int count = item->property("count").toInt();
		for (int i = 0; i < count; ++i) {
			QQuickItem* button = itemAt(item, i);
			if (button && button->isVisible()) {
				buttons.append(button);
			}
		}
		std::ranges::sort(buttons, {}, [](const QQuickItem* button) { return button->x(); });
		QStringList names;
		for (const QQuickItem* button : buttons) {
			names << buttonText(button);
		}
		return names.join(QStringLiteral(" | "));
	}
	if (auto* model = item->property("model").value<QAbstractItemModel*>()) {
		// the current line of a list, or of a table (its row)
		const QVariant current = item->property("currentIndex").isValid() ? item->property("currentIndex") : item->property("currentRow");
		return modelText(model, current.isValid() ? current.toInt() : -1, item->property("textRole").toString());
	}
	const QVariant text = item->property("text");
	if (text.isValid()) {
		return text.toString();
	}
	return item->property("title").toString();
}

QString QuickItems::describe(const QQuickItem* item) {
	QString name = item->objectName();
	for (const QQuickItem* parent = item->parentItem(); name.isEmpty() && parent; parent = parent->parentItem()) {
		if (!parent->objectName().isEmpty()) {
			name = parent->objectName() + QStringLiteral("/…");
		}
	}
	if (name.isEmpty() && isButton(item)) {
		name = QStringLiteral("\"%1\"").arg(buttonText(item));
	}
	QString type = QString::fromLatin1(item->metaObject()->className());
	// "CheckBox_QMLTYPE_12": the type of the file
	type = type.section(QStringLiteral("_QML"), 0, 0);
	return QStringLiteral("%1 (%2)").arg(name, type);
}

QString QuickItems::rectText(const QRectF& rect) {
	return QStringLiteral("%1,%2 %3x%4").arg(qRound(rect.x())).arg(qRound(rect.y())).arg(qRound(rect.width())).arg(qRound(rect.height()));
}

QPointF QuickItems::center(const QQuickItem* item) {
	return item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
}

QRectF QuickItems::sceneRect(const QQuickItem* item) {
	return item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
}

QQuickItem* QuickItems::itemAt(QQuickItem* bar, int index) {
	QQuickItem* item = nullptr;
	QMetaObject::invokeMethod(bar, "itemAt", Q_RETURN_ARG(QQuickItem*, item), Q_ARG(int, index));
	return item;
}

int QuickItems::findRow(const QAbstractItemModel* model, const QString& text) {
	for (const auto flags : {Qt::MatchExactly, Qt::MatchContains}) {
		const QModelIndexList found = model->match(model->index(0, 0), Qt::DisplayRole, text, 1, flags);
		if (!found.isEmpty()) {
			return found.first().row();
		}
	}
	return -1;
}
