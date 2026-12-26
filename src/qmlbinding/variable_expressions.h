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

#include <cstdint>
#include <vector>
#include <lcf/rpg/eventcommand.h>

/**
 * Control Variables with the Maniac Patch: the expressions of its target and
 * of its operand, as words. Each is kept while the other target or operand
 * is chosen, and placed again in the parameters when one is (the operand's
 * after p5, the target's after the operand).
 */
class VariableExpressions {
public:
	/** The operand (p4) of the expression */
	static constexpr int Operand = 21;
	/** The parameters of the other operands end before it (the ternary operator uses p10) */
	static constexpr int OperandEnd = 11;

	/** Those of the command, else what a new one starts from (V[1] for the
	 *  target, 0 for the value); none for another command */
	explicit VariableExpressions(const lcf::rpg::EventCommand& command);

	const std::vector<int32_t>& words(bool target) const {
		return target ? m_targetWords : m_operandWords;
	}
	void setWords(bool target, std::vector<int32_t> words) {
		(target ? m_targetWords : m_operandWords) = std::move(words);
	}
	/** Places those the command uses in its parameters */
	void place(lcf::rpg::EventCommand& command);

private:
	std::vector<int32_t> m_targetWords;
	std::vector<int32_t> m_operandWords;
	/** The parameter of the count of the target's words, -1: nowhere */
	int m_targetAt = -1;
};
