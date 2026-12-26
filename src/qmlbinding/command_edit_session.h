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

#include <QColor>
#include <QHash>
#include <QImage>
#include <QQuickItem>
#include <QStringList>
#include <QVariant>
#include <QtQmlIntegration>
#include <functional>
#include <memory>
#include <optional>
#include <lcf/rpg/database.h>
#include <lcf/rpg/event.h>
#include <lcf/rpg/eventcommand.h>

#include "command_schema_view.h"
#include "json.h"
#include "json_t.h"
#include "json_view.h"
#include "variable_expressions.h"

class MoveRouteModel;
class ProjectData;
class QWindow;

/**
 * What an editor of an event command edits: a copy of the command as JSON,
 * so the Ez controls bind to it (Ez.SpinBox { jsonData: session; key:
 * "/parameters/2" }):
 *
 * - "/code", "/indent", "/string": the command;
 * - "/parameters": all of them (a list); "/parameters/N": one, also beyond
 *   the end (it reads the default of its field, and grows the list when
 *   written: the new parameters get the defaults of the schema's fields);
 * - "/parameters/N@shift:bits": some bits of one, the others kept;
 * - "/lines": the text of a message or comment, its lines joined by "\n";
 * - "/defaults/ID": the default value of the field ID, read-only (what a
 *   field greyed by its rules shows).
 *
 * A value the editor does not know stays as it is until a control writes it.
 * When a write makes a field of the schema shown (a mode chosen), it gets
 * its default value. The editors of some commands
 * suggest values too (a hero's name when the hero changes...).
 *
 * The context of the editor comes with it: the database of the project
 * (database, its lists for the Ez.RefComboBox), the engine and the patches
 * of the game (rpg2k3, commands2k3, maniac: GameSetup's, followed while the
 * editor is open), the maps and the events of the map of the event.
 *
 * Its files: command_edit_session.cpp (the values, read and written),
 * _rules.cpp (the fields shown and enabled), _project.cpp (the lists, maps,
 * tiles, music and symbols of the project), _pickers.cpp (the windows to
 * choose a value). Beside them: CommandSchemaView (the schema for QML),
 * CommandAdjustments (what a write changes besides), VariableExpressions.
 */
class CommandEditSession : public Json {
	Q_OBJECT
	QML_ELEMENT
	QML_UNCREATABLE("Made by the command editors (CommandEditorRegistry)")
	Q_PROPERTY(int code READ code NOTIFY revisionChanged)
	/** Grows on every change: the bindings reading the rules depend on it */
	Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)
	Q_PROPERTY(CommandSchemaView* schema READ schema CONSTANT)
	/** The database of the project (null without a project) */
	Q_PROPERTY(JsonView* database READ database NOTIFY projectChanged)
	/** The database is RPG Maker 2003's (GameSetup::rpg2k3) */
	Q_PROPERTY(bool rpg2k3 READ isRpg2k3 NOTIFY gameChanged)
	/** RPG Maker 2003's commands and options run (GameSetup::commands2k3) */
	Q_PROPERTY(bool commands2k3 READ commands2k3 NOTIFY gameChanged)
	/** The game uses the Maniac Patch (GameSetup::maniac) */
	Q_PROPERTY(bool maniac READ maniac NOTIFY gameChanged)
	/** A command of a troop's battle page */
	Q_PROPERTY(bool battle READ battle NOTIFY contextChanged)
	/** The command was just added (cancel removes it) */
	Q_PROPERTY(bool isNew READ isNew NOTIFY contextChanged)
	/** The map of the event (0: a common event or a battle page) */
	Q_PROPERTY(int mapId READ mapId NOTIFY contextChanged)
	/** The map the cells of the event are on: its own, else the map open (0: none) */
	Q_PROPERTY(int eventMap READ eventMap NOTIFY contextChanged)
	/** The maps of the project: {value, text} ("0001: name") */
	Q_PROPERTY(QVariantList maps READ maps NOTIFY projectChanged)
	/** The events of the map of the event: {value, text} */
	Q_PROPERTY(QVariantList events READ events NOTIFY contextChanged)
	/** The pages of the keyboard of Enter Hero Name in the encoding of the game: {value, text} */
	Q_PROPERTY(QVariantList characterSets READ characterSets NOTIFY projectChanged)
	/** A cell can be chosen on a map (pickLocation) */
	Q_PROPERTY(bool canPickLocation READ canPickLocation CONSTANT)
	/** A tile can be chosen in the chipset (pickTile) */
	Q_PROPERTY(bool canPickTile READ canPickTile CONSTANT)
	/**
	 * Move Event: its target, frequency and moves as a MoveRouteModel
	 * (null for the other commands); its changes are the command's
	 */
	Q_PROPERTY(QObject* moveRoute READ moveRoute CONSTANT)

public:
	using Code = lcf::rpg::EventCommand::Code;

	explicit CommandEditSession(const lcf::rpg::EventCommand& command, QObject* parent = nullptr);
	~CommandEditSession() override;

	JsonNode node(const QString& jsonPtr) const override;
	bool isRpg2k3() const override;

	/** The command edited */
	const lcf::rpg::EventCommand& command() const {
		return m_command;
	}
	int code() const {
		return m_command.code;
	}
	int revision() const {
		return m_revision;
	}
	CommandSchemaView* schema() const {
		return m_schemaView;
	}
	JsonView* database();

	/** The project whose database the editor shows (and its pickers edit) */
	void setProject(ProjectData* project);
	ProjectData* project() const {
		return m_project;
	}
	/** Where the command is (the defaults: an event of no map, new) */
	void setContext(bool battle, bool isNew, int mapId, const QVariantList& events);
	bool battle() const {
		return m_battle;
	}
	bool isNew() const {
		return m_isNew;
	}
	int mapId() const {
		return m_mapId;
	}
	int eventMap() const;
	bool commands2k3() const;
	/** RPG Maker 2003 1.10 and later's commands and options run (GameSetup::commands2k3e) */
	bool commands2k3e() const;
	bool maniac() const;
	QVariantList maps() const;
	QVariantList events() const {
		return m_events;
	}
	/** The events of a map, as events (0 or the map of the event: those;
	 *  another map: read from its file once) */
	Q_INVOKABLE QVariantList eventsOf(int mapId) const;
	/** An event as the lists of events show it: {value, text} ("0001: name"),
	 *  and the graphic of its first page, shown small (Ez.RefComboBox):
	 *  charset (empty: none or a tile), charsetIndex, facing, frame */
	static QVariantMap eventChoice(const lcf::rpg::Event& event);
	QVariantList characterSets() const;

	/** The lines of a message or comment ("/lines"), the first one being the string */
	QStringList lines() const {
		return m_lines;
	}
	void setLines(const QStringList& lines);

	/** The pointer of a field of the schema ("" for none) */
	Q_INVOKABLE QString path(const QString& fieldId) const;
	/** The value of a number field */
	Q_INVOKABLE int read(const QString& fieldId) const;
	/** Writes a number field, as its control would */
	Q_INVOKABLE bool write(const QString& fieldId, int value);
	/** Its rules show the field */
	Q_INVOKABLE bool isVisible(const QString& fieldId) const;
	/**
	 * The form shows the field: its rules show it, else it is greyed (with
	 * its default value), unless the form hides what does not apply (the
	 * Maniac Patch) or another field takes its place (one on the same bits
	 * with the same label: the transitions of erasing or showing)
	 */
	Q_INVOKABLE bool isShown(const QString& fieldId) const;
	/** Its rules let it be changed, in this engine (RPG Maker 2003, its commands, the Maniac Patch) */
	Q_INVOKABLE bool isEnabled(const QString& fieldId) const;
	/**
	 * The command has a value of its own in the field (what CommandOrigin
	 * counts as used): a number other than its default, a text not empty.
	 * A field of an add-on the game does not run, set so, has a warning tag
	 */
	Q_INVOKABLE bool isSet(const QString& fieldId) const;
	/**
	 * The field is offered for its add-on (CommandOrigin::shown): the game
	 * runs it, or what it does not run is shown greyed (Editor Settings), or
	 * the command has a value of it (its rules show it and isSet()): that
	 * one stays as it is. isShown() follows it
	 */
	Q_INVOKABLE bool originShown(const QString& fieldId) const;
	/** The rules of a field showing it, except the ones on another field */
	Q_INVOKABLE bool holdsExcept(const QString& fieldId, const QString& otherId) const;
	/** The field shown in place of a field with a mode (replaces): the one whose rules hold, "" for none */
	Q_INVOKABLE QString replacementOf(const QString& fieldId) const;
	/** The engine has what the field needs (RPG Maker 2003, its commands, the Maniac Patch) */
	Q_INVOKABLE bool engineHas(const QString& fieldId) const;
	/** The engine has what the command needs */
	Q_INVOKABLE bool engineHasCommand() const;

	/**
	 * Values of the editor beside the command (the texts of the choices of
	 * Show Choices...): what CommandEditorRegistry gives and takes back
	 */
	Q_INVOKABLE QVariant extra(const QString& key) const;
	Q_INVOKABLE void setExtra(const QString& key, const QVariant& value);
	QVariantMap extras() const {
		return m_extras;
	}

	/**
	 * The Maniac Patch expression of a field (Expression: the words from its
	 * parameter to the last one) as text: {text, readable (false: the Player
	 * could not read it, it is kept)}
	 */
	Q_INVOKABLE QVariantMap expression(const QString& fieldId) const;
	/** Writes the expression of a field from its text: -1, else the offset of the error (nothing written) */
	Q_INVOKABLE int setExpression(const QString& fieldId, const QString& text);

	/**
	 * Control Variables with the Maniac Patch: the expression of the target
	 * (target) or of the operand, {text, readable}. Each is kept while the
	 * other target or operand is chosen, and placed again in the parameters
	 * when one is (the operand's after p5, the target's after the operand)
	 */
	Q_INVOKABLE QVariantMap variableExpression(bool target) const;
	/** Writes it from its text: -1, else the offset of the error (nothing written) */
	Q_INVOKABLE int setVariableExpression(bool target, const QString& text);

	/** Where the symbols of messages come from (ExFont::load): the game's font, its RPG_RT.exe, EasyRPG's */
	Q_INVOKABLE QString symbolsSource();
	/** A symbol of messages ($A: 0, $a: 26) in color, its pixels scale times larger */
	Q_INVOKABLE QImage symbolImage(int index, const QColor& color, int scale);
	/** The code of a symbol: "$A" */
	Q_INVOKABLE static QString symbolCode(int index);

	/** The IDs of the items one equips (weapons, shields, armors, helmets, accessories) */
	Q_INVOKABLE QVariantList equipmentIds() const;

	/** The name of an entry of the database list ("0012: Potion"), "" for none */
	Q_INVOKABLE QString entryName(const QString& list, int id) const;

	/**
	 * Picks an entry of a database list in its picker (Pickers::pickEntry,
	 * over the window of from): the ID, null when cancelled
	 */
	Q_INVOKABLE QVariant pickEntry(const QString& list, int id, bool none, QQuickItem* from);
	/**
	 * Picks a cell of a map (map 0: the map of the event), with a facing
	 * when direction is not -1: {map, x, y, direction}, null when cancelled
	 * or without a picker
	 */
	Q_INVOKABLE QVariant pickLocation(int map, int x, int y, int direction, QQuickItem* from);
	/** Picks a tile of the chipset of the map of the event, or of another
	 *  one: its place in it, or its ID in the map (id); null when cancelled
	 *  or without a picker */
	Q_INVOKABLE QVariant pickTile(int layer, int tile, QQuickItem* from, bool id = false, int chipset = 0);
	/** A tile of the chipset of the map of the event, to draw it:
	 *  {chipset, tile} (a tile ID of the palette), empty without the map */
	Q_INVOKABLE QVariantMap tileGraphic(int layer, int tile) const;
	/** The music the map of the event plays (its own, or of a map above
	 *  it): {path, volume, tempo, balance}, empty for none */
	Q_INVOKABLE QVariantMap mapMusic() const;
	/** Opens the guide at the topic of the command, next to from */
	Q_INVOKABLE void help(QQuickItem* from);

	/**
	 * OK of the editor: the check of CommandEditorRegistry (branches to
	 * delete asked...). False: the editor stays open
	 */
	Q_INVOKABLE bool accept();
	using Acceptor = std::function<bool(CommandEditSession&)>;
	void setAcceptor(Acceptor acceptor) {
		m_acceptor = std::move(acceptor);
	}

	bool canPickLocation() const {
		return true;
	}
	bool canPickTile() const {
		return true;
	}
	QObject* moveRoute() const;

signals:
	void revisionChanged();
	void projectChanged();
	/** The project, or its engine or patches (GameSetup) */
	void gameChanged();
	void contextChanged();

private:
	struct Slot;
	friend struct CommandEditSessionNodes;

	/** The default of the field is a text (a file...), not a number */
	bool defaultIsText(const QString& fieldId) const;
	/** The value of a slot */
	QVariant readSlot(const Slot& slot) const;
	/** Writes a slot (changed: the command differs now); false: not a value of it */
	bool writeSlot(const Slot& slot, const QVariant& value, bool* changed);
	const CommandSchema::Field* field(const QString& id) const;
	const CommandSchema::Schema* schemaOf() const;

	lcf::rpg::EventCommand m_command;
	QStringList m_lines;
	CommandSchemaView* m_schemaView = nullptr;
	ProjectData* m_project = nullptr;
	JsonT<lcf::rpg::Database> m_database;
	bool m_battle = false;
	bool m_isNew = true;
	int m_mapId = 0;
	// the chipset of the map of tileGraphic(), read once
	mutable int m_chipsetMap = 0;
	mutable int m_chipset = 0;
	QVariantList m_events;
	/** The events of the other maps read (eventsOf) */
	mutable QHash<int, QVariantList> m_mapEvents;
	QVariantMap m_extras;
	Acceptor m_acceptor;
	int m_revision = 0;
	mutable QHash<QString, std::shared_ptr<Slot>> m_slots;
	/** Control Variables: its expressions (Maniac Patch) */
	VariableExpressions m_expressions;
	void makeMoveRoute();
	/** Move Event: the route edited */
	MoveRouteModel* m_moveRoute = nullptr;
	/** The ExFont of the game, read once asked */
	std::optional<std::pair<QImage, QString>> m_symbols;
};
