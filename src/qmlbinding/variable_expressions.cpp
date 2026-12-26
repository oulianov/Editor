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

#include "variable_expressions.h"
#include "model/command_access.h"
#include "model/maniac_expression.h"

#include <algorithm>

using CommandAccess::param;

namespace {

/** The target (p0) of an expression */
constexpr int targetExpression = 4;

bool isControlVars(const lcf::rpg::EventCommand& command) {
	return command.code == static_cast<int>(lcf::rpg::EventCommand::Code::ControlVars);
}

} // namespace

VariableExpressions::VariableExpressions(const lcf::rpg::EventCommand& command) {
	if (!isControlVars(command)) {
		return;
	}
	const auto& parameters = command.parameters;
	const int size = static_cast<int>(parameters.size());
	auto words = [&](int from, int count) {
		std::vector<int32_t> result;
		for (int i = std::max(from, 0); i < std::min(from + count, size); ++i) {
			result.push_back(parameters[i]);
		}
		return result;
	};
	if (param(command, 0) == targetExpression && param(command, 1) >= 0 && param(command, 1) < size) {
		m_targetAt = param(command, 1);
		m_targetWords = words(m_targetAt + 1, param(command, m_targetAt));
	}
	if (param(command, 4) == Operand) {
		m_operandWords = words(6, param(command, 5));
	}
	size_t error = 0;
	if (m_targetWords.empty()) {
		ManiacExpression::encode("1", m_targetWords, error);
	}
	if (m_operandWords.empty()) {
		ManiacExpression::encode("0", m_operandWords, error);
	}
}

void VariableExpressions::place(lcf::rpg::EventCommand& command) {
	if (!isControlVars(command)) {
		return;
	}
	const bool target = param(command, 0) == targetExpression;
	const bool operand = param(command, 4) == Operand;
	if (!target && !operand) {
		return;
	}
	auto parameters = CommandAccess::params(command);
	size_t end = parameters.size();
	if (operand) {
		parameters.resize(6);
		parameters[5] = static_cast<int32_t>(m_operandWords.size());
		parameters.insert(parameters.end(), m_operandWords.begin(), m_operandWords.end());
		end = parameters.size();
	} else {
		// after the parameters of any operand, where it already is when it is there
		end = std::max(m_targetAt, OperandEnd);
		if (m_targetAt >= 0 && m_targetAt < OperandEnd) {
			// the old place of the expression: the next operand writes there
			std::fill(parameters.begin() + std::min<size_t>(m_targetAt, parameters.size()),
				parameters.begin() + std::min<size_t>(OperandEnd, parameters.size()), 0);
		}
	}
	if (target) {
		parameters.resize(end);
		parameters[1] = static_cast<int32_t>(end);
		parameters.push_back(static_cast<int32_t>(m_targetWords.size()));
		parameters.insert(parameters.end(), m_targetWords.begin(), m_targetWords.end());
		m_targetAt = static_cast<int>(end);
	}
	CommandAccess::setParams(command, parameters);
}
