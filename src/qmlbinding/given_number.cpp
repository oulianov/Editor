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

#include "given_number.h"

#include <private/qqmlproperty_p.h>

GivenNumber::GivenNumber(QObject* parent) : QObject(parent) {
}

void GivenNumber::setGiven(int given) {
	if (m_given == given) {
		return;
	}
	m_given = given;
	emit givenChanged();
	if (!m_replaced) {
		emit passedChanged();
	}
}

void GivenNumber::setPassed(int passed) {
	if (m_replaced && m_passed == passed) {
		return;
	}
	m_replaced = true;
	m_passed = passed;
	emit passedChanged();
	if (m_complete) {
		pass(passed);
	}
}

void GivenNumber::put(int number) {
	// passed follows at once, when it depends on it
	setGiven(number);
	pass(m_replaced ? m_passed : number);
}

void GivenNumber::setTarget(const QQmlProperty& property) {
	m_property = property;
}

void GivenNumber::write(const QVariant& value) {
	put(value.toInt());
}

void GivenNumber::componentComplete() {
	// the first number is written past the interceptors: read from the
	// property, before its item completes and bounds it
	m_complete = true;
	setGiven(m_property.read().toInt());
	if (m_replaced) {
		pass(m_passed);
	}
}

void GivenNumber::pass(int number) {
	QQmlPropertyPrivate::write(m_property, number, QQmlPropertyData::BypassInterceptor | QQmlPropertyData::DontRemoveBinding);
}
