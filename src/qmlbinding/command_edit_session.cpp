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

#include "command_edit_session.h"
#include "command_adjustments.h"
#include "common/dbstring.h"
#include "common/editor_settings.h"
#include "json_view.h"
#include "model/command_access.h"
#include "model/game_setup.h"
#include "model/maniac_expression.h"
#include "model/move_route_model.h"
#include "model/project.h"
#include "model/project_data.h"

#include <QRegularExpression>
#include <QSignalBlocker>
#include <algorithm>
#include <cmath>
#include <limits>

using namespace CommandSchema;

namespace {

/** Some bits of a parameter, as a field of the schema */
Field bitsOf(int index, int shift, int bits) {
	Field field;
	field.index = index;
	field.shift = shift;
	field.bits = bits;
	return field;
}

/** An expression of the Maniac Patch for QML: {text, readable} */
QVariantMap expressionMap(const std::vector<int32_t>& words) {
	std::string text;
	const bool readable = words.empty() || ManiacExpression::decode(words, text);
	return {{QStringLiteral("text"), QString::fromStdString(text)}, {QStringLiteral("readable"), readable}};
}

bool sameParameters(const std::vector<int32_t>& parameters, const lcf::rpg::EventCommand& command) {
	return std::equal(parameters.begin(), parameters.end(), command.parameters.begin(), command.parameters.end());
}

/** A text from QML, nothing for another value */
std::optional<QString> toText(const QVariant& value) {
	if (!value.isValid() || value.typeId() == QMetaType::QVariantList || !value.canConvert<QString>()) {
		return std::nullopt;
	}
	return value.toString();
}

/** A number from QML (a double, a bool, a text), rounded */
std::optional<qint64> toNumber(const QVariant& value) {
	switch (value.typeId()) {
		case QMetaType::Bool:
			return value.toBool() ? 1 : 0;
		case QMetaType::Double:
		case QMetaType::Float: {
			const double d = value.toDouble();
			if (std::isnan(d)) {
				return std::nullopt;
			}
			return static_cast<qint64>(std::clamp(std::round(d), -9e18, 9e18));
		}
		default: {
			bool ok = false;
			const qint64 n = value.toLongLong(&ok);
			if (ok) {
				return n;
			}
			const double d = value.toDouble(&ok);
			if (ok && !std::isnan(d)) {
				return static_cast<qint64>(std::clamp(std::round(d), -9e18, 9e18));
			}
			return std::nullopt;
		}
	}
}

} // namespace

/*
 * The session as JSON
 */

struct CommandEditSession::Slot {
	enum class What { Root, Code, Indent, String, Lines, Parameters, Bits, Default };

	CommandEditSession* session = nullptr;
	What what = What::Root;
	/** Default: the field */
	QString field;
	int index = 0;
	int shift = 0;
	int bits = 32;
};

/** The JsonNodeTypes of the values of a session: they read and write through their slot */
struct CommandEditSessionNodes {
	using Slot = CommandEditSession::Slot;

	static const Slot& slot(const void* data) {
		return *static_cast<const Slot*>(data);
	}
	static QVariant read(const void* data) {
		return slot(data).session->readSlot(slot(data));
	}
	static bool write(void* data, const QVariant& value, bool* changed) {
		return slot(data).session->writeSlot(slot(data), value, changed);
	}
	static qsizetype size(const void* data) {
		const Slot& one = slot(data);
		return one.what == Slot::What::Parameters ? static_cast<qsizetype>(one.session->m_command.parameters.size()) : -1;
	}
	static bool bit(const void*, qsizetype, bool missing) {
		return missing;
	}
	static bool setBit(void*, qsizetype, bool, bool, bool*) {
		return false;
	}
	static std::string json(void* data) {
		const QVariant value = read(data);
		if (value.typeId() == QMetaType::QString) {
			return '"' + value.toString().replace(u'\\', QStringLiteral("\\\\")).replace(u'"', QStringLiteral("\\\"")).toStdString() + '"';
		}
		if (value.typeId() == QMetaType::QVariantList) {
			QStringList numbers;
			for (const auto& number : value.toList()) {
				numbers << number.toString();
			}
			return '[' + numbers.join(u',').toStdString() + ']';
		}
		return value.toString().toStdString();
	}
	static QVariant nothing(const void*) {
		return {};
	}

	static const JsonNodeType& type(const Slot& slot) {
		static const JsonNodeType root = {JsonNodeType::Kind::Object, &jsonTypeTag<Slot>, &nothing, nullptr,
			&size, &bit, &setBit, &json, nullptr};
		static const JsonNodeType number = {JsonNodeType::Kind::Integer, &jsonTypeTag<int32_t>, &read, &write,
			&size, &bit, &setBit, &json, nullptr};
		static const JsonNodeType text = {JsonNodeType::Kind::String, &jsonTypeTag<lcf::DBString>, &read, &write,
			&size, &bit, &setBit, &json, nullptr};
		static const JsonNodeType array = {JsonNodeType::Kind::Array, &jsonTypeTag<lcf::DBArray<int32_t>>, &read, &write,
			&size, &bit, &setBit, &json, nullptr};
		switch (slot.what) {
			case Slot::What::Root:
				return root;
			case Slot::What::String:
			case Slot::What::Lines:
				return text;
			case Slot::What::Default:
				return slot.session->defaultIsText(slot.field) ? text : number;
			case Slot::What::Parameters:
				return array;
			default:
				return number;
		}
	}
};

CommandEditSession::CommandEditSession(const lcf::rpg::EventCommand& command, QObject* parent) :
	Json(parent), m_command(command), m_expressions(command)
{
	m_schemaView = new CommandSchemaView(CommandSchema::find(static_cast<Code>(command.code)), this);
	m_lines = {ToQString(command.string)};
	connect(this, &Json::valueChanged, this, [this] {
		++m_revision;
		emit revisionChanged();
	});
	// the patches or the engine of the game changed: the fields of the
	// Maniac Patch and of RPG Maker 2003 are shown, enabled or not
	connect(&GameSetup::instance(), &GameSetup::changed, this, [this] {
		++m_revision;
		emit gameChanged();
		emit revisionChanged();
	});
	// what the game does not run, shown greyed or hidden (Editor Settings)
	connect(&EditorSettings::instance(), &EditorSettings::changed, this, [this] {
		++m_revision;
		emit revisionChanged();
	});
	if (command.code == static_cast<int>(Code::MoveEvent)) {
		makeMoveRoute();
	}
}

void CommandEditSession::makeMoveRoute() {
	m_moveRoute = new MoveRouteModel(this);
	m_moveRoute->setCommand(m_command, std::string());
	// the route as the command: written at every change
	auto write = [this] {
		const std::string encoding = m_project ? m_project->project().encoding().toStdString() : std::string();
		m_moveRoute->writeCommand(m_command, encoding);
		notifyChanged(QString());
	};
	connect(m_moveRoute, &MoveRouteModel::movesChanged, this, write);
	connect(m_moveRoute, &MoveRouteModel::repeatChanged, this, write);
	connect(m_moveRoute, &MoveRouteModel::skippableChanged, this, write);
	connect(m_moveRoute, &MoveRouteModel::targetChanged, this, write);
	connect(m_moveRoute, &MoveRouteModel::frequencyChanged, this, write);
}

CommandEditSession::~CommandEditSession() = default;

JsonNode CommandEditSession::node(const QString& jsonPtr) const {
	if (auto found = m_slots.value(jsonPtr)) {
		return {&CommandEditSessionNodes::type(*found), found.get(), -1};
	}
	auto slot = std::make_shared<Slot>();
	slot->session = const_cast<CommandEditSession*>(this);
	static const QRegularExpression parameter(QStringLiteral("^/parameters/(\\d+)(?:@(\\d+):(\\d+))?$"));
	if (jsonPtr.isEmpty()) {
		slot->what = Slot::What::Root;
	} else if (jsonPtr == QLatin1String("/code")) {
		slot->what = Slot::What::Code;
	} else if (jsonPtr == QLatin1String("/indent")) {
		slot->what = Slot::What::Indent;
	} else if (jsonPtr == QLatin1String("/string")) {
		slot->what = Slot::What::String;
	} else if (jsonPtr == QLatin1String("/lines")) {
		slot->what = Slot::What::Lines;
	} else if (jsonPtr == QLatin1String("/parameters")) {
		slot->what = Slot::What::Parameters;
	} else if (jsonPtr.startsWith(QLatin1String("/defaults/")) && field(jsonPtr.mid(10))) {
		slot->what = Slot::What::Default;
		slot->field = jsonPtr.mid(10);
	} else if (const auto match = parameter.match(jsonPtr); match.hasMatch()) {
		slot->what = Slot::What::Bits;
		slot->index = match.captured(1).toInt();
		if (match.hasCaptured(2)) {
			slot->shift = match.captured(2).toInt();
			slot->bits = match.captured(3).toInt();
		}
		// a parameter of RPG Maker: a few hundred at most (a shop's goods)
		if (slot->index > 4096 || slot->bits < 1 || slot->shift < 0 || slot->shift + slot->bits > 32) {
			return {};
		}
	} else {
		return {};
	}
	m_slots.insert(jsonPtr, slot);
	return {&CommandEditSessionNodes::type(*slot), slot.get(), -1};
}

bool CommandEditSession::isRpg2k3() const {
	return m_project && GameSetup::instance().rpg2k3();
}

bool CommandEditSession::commands2k3() const {
	return m_project && GameSetup::instance().commands2k3();
}

bool CommandEditSession::commands2k3e() const {
	return m_project && GameSetup::instance().commands2k3e();
}

bool CommandEditSession::maniac() const {
	return m_project && GameSetup::instance().maniac();
}

JsonView* CommandEditSession::database() {
	return m_project ? m_database.view(QString()) : nullptr;
}

void CommandEditSession::setProject(ProjectData* project) {
	m_project = project;
	m_database.setData(project ? &project->database() : nullptr);
	if (m_moveRoute && project) {
		// the texts of the moves in the encoding of the game
		const QSignalBlocker blocker(m_moveRoute);
		m_moveRoute->setCommand(m_command, project->project().encoding().toStdString());
	}
	emit projectChanged();
	emit gameChanged();
}

void CommandEditSession::setContext(bool battle, bool isNew, int mapId, const QVariantList& events) {
	m_battle = battle;
	m_isNew = isNew;
	m_mapId = mapId;
	m_events = events;
	emit contextChanged();
}

void CommandEditSession::setLines(const QStringList& lines) {
	m_lines = lines.isEmpty() ? QStringList{QString()} : lines;
	m_command.string = ToDBString(m_lines.front());
	notifyChanged(QString());
}

const Schema* CommandEditSession::schemaOf() const {
	return m_schemaView->schema();
}

const Field* CommandEditSession::field(const QString& id) const {
	const Schema* schema = schemaOf();
	return schema ? schema->field(id.toStdString()) : nullptr;
}

QString CommandEditSession::path(const QString& fieldId) const {
	const Field* found = field(fieldId);
	return found ? CommandSchemaView::pathOf(*found) : QString();
}

int CommandEditSession::read(const QString& fieldId) const {
	const Field* found = field(fieldId);
	return found && found->isNumber() ? CommandSchema::read(*found, m_command) : 0;
}

bool CommandEditSession::write(const QString& fieldId, int value) {
	const Field* found = field(fieldId);
	if (!found || !found->isNumber()) {
		return false;
	}
	return set(CommandSchemaView::pathOf(*found), value);
}

QVariant CommandEditSession::extra(const QString& key) const {
	return m_extras.value(key);
}

void CommandEditSession::setExtra(const QString& key, const QVariant& value) {
	m_extras.insert(key, value);
}

QVariantMap CommandEditSession::expression(const QString& fieldId) const {
	const Field* found = field(fieldId);
	if (!found || found->index < 0) {
		return {};
	}
	const auto& parameters = m_command.parameters;
	const size_t first = std::min<size_t>(found->index, parameters.size());
	return expressionMap({parameters.begin() + first, parameters.end()});
}

int CommandEditSession::setExpression(const QString& fieldId, const QString& text) {
	const Field* found = field(fieldId);
	if (!found || found->index < 0) {
		return 0;
	}
	std::vector<int32_t> words;
	size_t error = 0;
	if (!ManiacExpression::encode(text.toStdString(), words, error)) {
		return static_cast<int>(error);
	}
	auto parameters = CommandAccess::params(m_command);
	parameters.resize(found->index);
	parameters.insert(parameters.end(), words.begin(), words.end());
	if (!sameParameters(parameters, m_command)) {
		CommandAccess::setParams(m_command, parameters);
		notifyChanged(QString());
	}
	return -1;
}

QVariantMap CommandEditSession::variableExpression(bool target) const {
	return expressionMap(m_expressions.words(target));
}

int CommandEditSession::setVariableExpression(bool target, const QString& text) {
	std::vector<int32_t> words;
	size_t error = 0;
	if (!ManiacExpression::encode(text.toStdString(), words, error)) {
		return static_cast<int>(error);
	}
	m_expressions.setWords(target, std::move(words));
	const auto before = CommandAccess::params(m_command);
	m_expressions.place(m_command);
	if (!sameParameters(before, m_command)) {
		notifyChanged(QString());
	}
	return -1;
}

bool CommandEditSession::accept() {
	return !m_acceptor || m_acceptor(*this);
}

QObject* CommandEditSession::moveRoute() const {
	return m_moveRoute;
}

/*
 * Reading and writing
 */

bool CommandEditSession::defaultIsText(const QString& fieldId) const {
	const Field* found = field(fieldId);
	return found && !found->isNumber();
}

QVariant CommandEditSession::readSlot(const Slot& slot) const {
	switch (slot.what) {
		case Slot::What::Root:
			return {};
		case Slot::What::Default: {
			const Field* found = field(slot.field);
			if (!found || !found->isNumber()) {
				return QString();
			}
			return CommandSchema::defaultOf(*found, m_command);
		}
		case Slot::What::Code:
			return m_command.code;
		case Slot::What::Indent:
			return m_command.indent;
		case Slot::What::String:
			return ToQString(m_command.string);
		case Slot::What::Lines:
			return m_lines.join(u'\n');
		case Slot::What::Parameters: {
			QVariantList list;
			for (int32_t value : m_command.parameters) {
				list.append(value);
			}
			return list;
		}
		case Slot::What::Bits: {
			const Field target = bitsOf(slot.index, slot.shift, slot.bits);
			const Schema* schema = schemaOf();
			if (!schema || slot.index < static_cast<int>(m_command.parameters.size())) {
				return CommandSchema::read(target, m_command);
			}
			// missing: what CommandSchema::write grows the list with
			const auto missing = static_cast<uint32_t>(CommandSchema::defaultParameter(*schema, slot.index, m_command));
			return static_cast<int>((missing & target.mask()) >> target.shift);
		}
	}
	return {};
}

bool CommandEditSession::writeSlot(const Slot& slot, const QVariant& value, bool* changed) {
	*changed = false;
	const lcf::rpg::EventCommand before = m_command;
	int index = -1;
	switch (slot.what) {
		case Slot::What::Root:
		case Slot::What::Default:
			// a field greyed shows its default: nothing to write
			return false;
		case Slot::What::Code:
		case Slot::What::Indent: {
			const auto number = toNumber(value);
			if (!number) {
				return false;
			}
			int32_t& target = slot.what == Slot::What::Code ? m_command.code : m_command.indent;
			const auto clamped = static_cast<int32_t>(std::clamp<qint64>(*number, 0, std::numeric_limits<int32_t>::max()));
			*changed = target != clamped;
			target = clamped;
			break;
		}
		case Slot::What::String: {
			const auto text = toText(value);
			if (!text) {
				return false;
			}
			*changed = ToQString(m_command.string) != *text;
			m_command.string = ToDBString(*text);
			if (!m_lines.isEmpty()) {
				m_lines.front() = *text;
			}
			break;
		}
		case Slot::What::Lines: {
			const auto text = toText(value);
			if (!text) {
				return false;
			}
			const QStringList lines = text->split(u'\n');
			*changed = lines != m_lines;
			m_lines = lines;
			m_command.string = ToDBString(m_lines.front());
			break;
		}
		case Slot::What::Parameters: {
			if (!value.canConvert<QVariantList>() || value.typeId() == QMetaType::QString) {
				return false;
			}
			std::vector<int32_t> parameters;
			for (const auto& one : value.toList()) {
				const auto number = toNumber(one);
				if (!number) {
					return false;
				}
				parameters.push_back(static_cast<int32_t>(std::clamp<qint64>(*number, std::numeric_limits<int32_t>::min(),
					std::numeric_limits<int32_t>::max())));
			}
			*changed = !sameParameters(parameters, m_command);
			CommandAccess::setParams(m_command, parameters);
			break;
		}
		case Slot::What::Bits: {
			const auto number = toNumber(value);
			if (!number) {
				return false;
			}
			qint64 low = std::numeric_limits<int32_t>::min();
			qint64 high = std::numeric_limits<int32_t>::max();
			if (slot.bits < 32) {
				low = 0;
				high = (qint64(1) << slot.bits) - 1;
			}
			static const Schema none;
			const Schema* schema = schemaOf();
			*changed = CommandSchema::write(schema ? *schema : none, bitsOf(slot.index, slot.shift, slot.bits), m_command,
				static_cast<int>(std::clamp(*number, low, high)));
			index = slot.index;
			break;
		}
	}
	if (*changed && slot.what != Slot::What::Parameters && slot.what != Slot::What::Code) {
		const lcf::DBString text = m_command.string;
		CommandAdjustments::apply(schemaOf(), m_command, before, index, m_project ? &m_project->database() : nullptr,
			isRpg2k3(), m_expressions);
		if (m_command.string != text) {
			// the name of another hero suggested
			m_lines = {ToQString(m_command.string)};
		}
	}
	if (*changed) {
		// the other values of the parameter, the rules: everything is read again
		notifyChanged(QString());
	}
	return true;
}
