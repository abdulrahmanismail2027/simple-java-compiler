#pragma once

#include "grammar/Grammar.h"
#include "grammar/Symbol.h"

#include <map>
#include <set>
#include <span>
#include <string>
#include <vector>

using SymbolSet = std::set<Symbol>;

/**
 * @brief FIRST and FOLLOW sets of every non-terminal in a Grammar.
 *
 * FIRST sets hold terminals, plus `Symbol::epsilon()` for nullable non-terminals.
 * FOLLOW sets hold terminals, plus `Symbol::endOfInput()`, and never contain epsilon.
 * Both are computed as fixpoints, so left-recursive grammars are handled safely.
 */
class FirstFollow {
    std::vector<Symbol> non_terminals;
    std::map<Symbol, SymbolSet> first_sets;
    std::map<Symbol, SymbolSet> follow_sets;

    void computeFirst(const Grammar& grammar);
    void computeFollow(const Grammar& grammar);

public:
    /**
     * @brief Computes the FIRST and FOLLOW sets of @p grammar.
     * @throws std::logic_error If @p grammar has no start symbol.
     * @throws std::invalid_argument If a non-terminal is used but has no productions.
     */
    explicit FirstFollow(const Grammar& grammar);

    /**
     * @brief Returns FIRST(@p non_terminal).
     * @throws std::invalid_argument If @p non_terminal is not part of the grammar.
     */
    [[nodiscard]] const SymbolSet& first(const Symbol& non_terminal) const;

    /**
     * @brief Returns FOLLOW(@p non_terminal).
     * @throws std::invalid_argument If @p non_terminal is not part of the grammar.
     */
    [[nodiscard]] const SymbolSet& follow(const Symbol& non_terminal) const;

    /**
     * @brief Returns FIRST of a string of grammar symbols, such as a production RHS.
     *
     * The result contains epsilon if every symbol is nullable or @p sequence is empty.
     * @throws std::invalid_argument If @p sequence contains an unknown non-terminal.
     */
    [[nodiscard]] SymbolSet firstOf(std::span<const Symbol> sequence) const;

    /// Formats both sets of every non-terminal, one set per line.
    [[nodiscard]] std::string toString() const;
};
