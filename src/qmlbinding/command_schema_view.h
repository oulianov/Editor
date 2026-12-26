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
#include <QString>
#include <QVariant>
#include <QtQmlIntegration>

#include "model/command_schema.h"

/**
 * The schema of a command for QML (CommandSchema::Schema): its fields as
 * maps, and the layout of its form (SchemaForm.qml). The texts are
 * {context, text, number}: QML translates them (qsTranslate), so they follow
 * the language of the interface.
 *
 * A field: {id, kind ("Number", "Switch"...), label, index, shift, bits,
 * path (its pointer in the session), minimum, maximum, step, defaultValue,
 * suffix, items [{value, text, rpg2003, maniac, kept, origin}], radio,
 * slider, inline, inverted, hidden, extension, rpg2003, maniac, equipment,
 * off, folder, link, limit, list (the database list of an ID: "switches"...),
 * none (the items before the list's entries: {text, value}, or null),
 * origin, wide (its control takes the width of its row: the lists, the
 * texts)}. The origin of a field or an item is the add-on it comes from
 * (CommandOrigin::ofFlags: "maniac", "rpg2003"...; "" for none): the
 * editors grey it while the game does not run it, and tag it (Ez.Origins).
 *
 * sections: [{title (a text or null), rows}], a row: {field, inline: [the
 * fields after it on its row], options: [{item, inline}] for radio buttons,
 * each with the fields on its line}.
 */
class CommandSchemaView : public QObject {
	Q_OBJECT
	QML_ELEMENT
	QML_UNCREATABLE("A command editor's session makes it")
	/** There is a schema (else: the raw editor) */
	Q_PROPERTY(bool valid READ valid CONSTANT)
	/** The editor is hand-written (the fields describe it) */
	Q_PROPERTY(bool custom READ custom CONSTANT)
	/** Its fields hide when their rules fail (as the Maniac Patch editors); else they are greyed */
	Q_PROPERTY(bool hides READ hides CONSTANT)
	/** The add-on the command comes from (CommandOrigin::ofCode), "" for none */
	Q_PROPERTY(QString origin READ origin CONSTANT)
	Q_PROPERTY(QVariantMap title READ title CONSTANT)
	Q_PROPERTY(QVariantList fields READ fields CONSTANT)
	Q_PROPERTY(QVariantList sections READ sections CONSTANT)

public:
	explicit CommandSchemaView(const CommandSchema::Schema* schema, QObject* parent = nullptr);

	bool valid() const {
		return m_schema != nullptr;
	}
	bool custom() const;
	bool hides() const;
	QString origin() const;
	QVariantMap title() const;
	QVariantList fields() const {
		return m_fields;
	}
	QVariantList sections() const {
		return m_sections;
	}
	const CommandSchema::Schema* schema() const {
		return m_schema;
	}

	/** The field with this id as a map (empty for none) */
	Q_INVOKABLE QVariantMap field(const QString& id) const;

	/** A text as QML translates it: {context, text, number} */
	static QVariantMap label(const CommandSchema::Label& label);
	/** The pointer of a field in a session: "/parameters/3", "/parameters/0@4:4", "/string" */
	static QString pathOf(const CommandSchema::Field& field);
	/** The list of the database of an ID kind ("switches"...), "" for the others */
	static QString listOf(CommandSchema::Kind kind);

private:
	QVariantMap fieldMap(const CommandSchema::Field& field) const;
	/** The form: sections of rows, the inline fields after the field of their row */
	void makeSections();

	const CommandSchema::Schema* m_schema;
	QVariantList m_fields;
	QVariantList m_sections;
};
