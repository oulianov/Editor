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

// Which fields the editor of a command shows and enables: the rules of the
// schema (CommandSchema), the engine and the patches of the game, the
// Editor Settings
#include "command_edit_session.h"
#include "model/command_origin.h"

#include <algorithm>
#include <string_view>

using namespace CommandSchema;

namespace {

/** They edit the same value, under the same label: the alternatives of a
 *  mode (the transitions of erasing or showing) */
bool areAlternatives(const Field& a, const Field& b) {
	const bool sameValue = a.index < 0 || b.index < 0 ? a.usesString() && b.usesString()
		: a.index == b.index && (a.mask() & b.mask()) != 0;
	const auto label = [](const Field& one) { return std::string_view(one.label.text ? one.label.text : ""); };
	return sameValue && label(a) == label(b);
}

/** A choice with items of the Maniac Patch: RPG Maker's values are another field's */
bool hasManiacItems(const Field& field) {
	return field.kind == Kind::Choice
		&& std::any_of(field.items.begin(), field.items.end(), [](const auto& one) { return bool(one.flags & Flag::Maniac); });
}

/** The value is one of the Maniac Patch (or unknown) */
bool isManiacValue(const Field& field, int value) {
	const auto item = std::find_if(field.items.begin(), field.items.end(), [value](const auto& one) { return one.value == value; });
	return item == field.items.end() || (item->flags & Flag::Maniac);
}

} // namespace

bool CommandEditSession::isVisible(const QString& fieldId) const {
	const Field* found = field(fieldId);
	return found && CommandSchema::isVisible(*schemaOf(), *found, m_command);
}

bool CommandEditSession::isShown(const QString& fieldId) const {
	const Field* found = field(fieldId);
	if (!found || (found->flags & Flag::Hidden)) {
		return false;
	}
	const Schema& schema = *schemaOf();
	if (!originShown(fieldId)) {
		// of an add-on the game does not run, hidden (Editor Settings)
		return false;
	}
	if ((found->flags & Flag::NotManiac) && maniac()) {
		// a field of the Maniac Patch edits it
		return false;
	}
	if ((found->flags & Flag::ManiacOnly) && !maniac()) {
		// an option of the Maniac Patch in another game: greyed as the rules
		// show it (its tag says what it needs), not its notes
		if (!found->hasValue()) {
			return false;
		}
		if (hasManiacItems(*found)) {
			// this one only while the command has one of the patch's values
			return CommandSchema::isVisible(schema, *found, m_command)
				&& isManiacValue(*found, CommandSchema::read(*found, m_command));
		}
	}
	if (CommandSchema::isVisible(schema, *found, m_command)) {
		return true;
	}
	if (m_schemaView->hides()) {
		return false;
	}
	// greyed, unless an alternative is shown, or greyed before it (not one per mode)
	const auto takesPlace = [&](const Field& other) {
		const bool greyed = &other < found && !(other.flags & Flag::Hidden)
			&& !(other.flags & (maniac() ? Flag::NotManiac : Flag::ManiacOnly));
		return greyed || CommandSchema::isVisible(schema, other, m_command);
	};
	return std::none_of(schema.fields.begin(), schema.fields.end(), [&](const Field& other) {
		return &other != found && other.hasValue() && areAlternatives(*found, other) && takesPlace(other);
	});
}

bool CommandEditSession::isEnabled(const QString& fieldId) const {
	const Field* found = field(fieldId);
	return found && CommandSchema::isEnabled(*schemaOf(), *found, m_command) && engineHas(fieldId) && engineHasCommand();
}

bool CommandEditSession::isSet(const QString& fieldId) const {
	const Field* found = field(fieldId);
	if (!found || !found->hasValue()) {
		return false;
	}
	if (found->isNumber()) {
		return CommandSchema::read(*found, m_command) != CommandSchema::defaultOf(*found, m_command);
	}
	return found->usesString() && !m_command.string.empty();
}

bool CommandEditSession::originShown(const QString& fieldId) const {
	const Field* found = field(fieldId);
	if (!found || (found->flags & Flag::NotManiac)) {
		return true;
	}
	if (CommandOrigin::shown(CommandOrigin::ofFlags(found->flags))) {
		return true;
	}
	return CommandSchema::holds(*schemaOf(), found->visible, m_command) && isSet(fieldId);
}

bool CommandEditSession::holdsExcept(const QString& fieldId, const QString& otherId) const {
	const Field* found = field(fieldId);
	if (!found) {
		return false;
	}
	const QByteArray other = otherId.toUtf8();
	std::vector<Condition> conditions;
	for (const auto& condition : found->visible) {
		if (other != condition.field) {
			conditions.push_back(condition);
		}
	}
	return CommandSchema::holds(*schemaOf(), conditions, m_command);
}

QString CommandEditSession::replacementOf(const QString& fieldId) const {
	const Field* found = field(fieldId);
	const Field* other = found ? CommandSchema::replacementOf(*schemaOf(), *found, m_command) : nullptr;
	return other ? QString::fromUtf8(other->id) : QString();
}

bool CommandEditSession::engineHas(const QString& fieldId) const {
	const Field* found = field(fieldId);
	if (!found) {
		return true;
	}
	return !((found->flags & Flag::Rpg2003) && !commands2k3()) && !((found->flags & Flag::Rpg2003E) && !commands2k3e())
		&& !((found->flags & Flag::Engine2003) && !isRpg2k3()) && !((found->flags & Flag::Maniac) && !maniac());
}

bool CommandEditSession::engineHasCommand() const {
	// the commands of the Maniac Patch stay editable (the palette offers
	// them only in its games)
	const Schema* schema = schemaOf();
	return !schema || !((schema->flags & Flag::Rpg2003) && !commands2k3());
}
