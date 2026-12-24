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
#include <QQmlParserStatus>
#include <QQmlProperty>
#include <QtQmlIntegration>
#include <private/qqmlpropertyvalueinterceptor_p.h>

/**
 * The number QML gives to a whole number property of an item (its binding, an
 * assignment, a Binding), known before the item bounds it, and the one
 * the property gets in its place. The binding of the property stays:
 *
 *   Ez.GivenNumber on from { id: low; passed: Math.min(low.given, 0) }
 *
 * from: 5 in the pages gives low.given 5 and from 0. What the item writes in
 * the property itself (a step of a spin box) does not come through it.
 */
class GivenNumber : public QObject, public QQmlPropertyValueInterceptor, public QQmlParserStatus {
	Q_OBJECT
	Q_INTERFACES(QQmlPropertyValueInterceptor QQmlParserStatus)
	QML_ELEMENT
	/** The number given; written, only what is known of it changes (not the property) */
	Q_PROPERTY(int given READ given WRITE setGiven NOTIFY givenChanged)
	/** The number the property gets (not set: the one given) */
	Q_PROPERTY(int passed READ passed WRITE setPassed NOTIFY passedChanged)

public:
	explicit GivenNumber(QObject* parent = nullptr);

	int given() const {
		return m_given;
	}
	void setGiven(int given);
	int passed() const {
		return m_replaced ? m_passed : m_given;
	}
	void setPassed(int passed);

	/** Gives a number to the property, as its binding would (which stays) */
	Q_INVOKABLE void put(int number);

	void setTarget(const QQmlProperty& property) override;
	void write(const QVariant& value) override;
	void classBegin() override {}
	void componentComplete() override;

signals:
	void givenChanged();
	void passedChanged();

private:
	void pass(int number);

	QQmlProperty m_property;
	int m_given = 0;
	int m_passed = 0;
	/** passed is set */
	bool m_replaced = false;
	bool m_complete = false;
};
