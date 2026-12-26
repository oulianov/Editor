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

#pragma once

#include <QObject>
#include <QPointer>
#include <QQmlParserStatus>
#include <QtQmlIntegration>

/**
 * Keeps the list of a closed combo box empty (Ez.ComboBox). The style's
 * pop-up is made with the box, and its ListView, as tall as its content,
 * makes a line for every entry at once: a page of the database made
 * thousands of them, never seen. Put in a combo box, it empties that list
 * as the box is made (before its entries come) and gives it the entries when
 * the pop-up first opens.
 *
 * The pop-up is the one of the style: a box replacing it (Ez.RefComboBox)
 * never opens it, its list stays empty.
 */
class ComboPopupList : public QObject, public QQmlParserStatus {
	Q_OBJECT
	QML_ELEMENT
	Q_INTERFACES(QQmlParserStatus)

public:
	explicit ComboPopupList(QObject* parent = nullptr);

	void classBegin() override;
	void componentComplete() override {}

private slots:
	/** The pop-up opens: its list shows the entries from there */
	void fill();

private:
	QPointer<QObject> m_list;
};
