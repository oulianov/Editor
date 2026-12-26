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

#include "combo_popup_list.h"

#include <QQmlProperty>
#include <QVariant>

ComboPopupList::ComboPopupList(QObject* parent) : QObject(parent) {}

void ComboPopupList::classBegin() {
	QObject* combo = parent();
	QObject* popup = combo ? combo->property("popup").value<QObject*>() : nullptr;
	m_list = popup ? popup->property("contentItem").value<QObject*>() : nullptr;
	if (!m_list || !m_list->inherits("QQuickListView")) {
		m_list = nullptr;
		return;
	}
	// a write through QQmlProperty also removes the binding of the style
	QQmlProperty(m_list, QStringLiteral("model")).write(QVariant());
	connect(popup, SIGNAL(aboutToShow()), this, SLOT(fill()));
}

void ComboPopupList::fill() {
	if (!m_list || !parent()) {
		return;
	}
	m_list->setProperty("model", parent()->property("delegateModel"));
	// other entries while the pop-up is there
	connect(parent(), SIGNAL(delegateModelChanged()), this, SLOT(fill()), Qt::UniqueConnection);
}
