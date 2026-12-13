#pragma once

#include "grammar/Symbol.h"

#include <compare>
#include <string>
#include <vector>

/**
 * @brief A single context-free production rule of the form `lhs -> rhs`.
 *
 * An empty `rhs` represents an epsilon (\L) production.
 */
struct Production {
    Symbol lhs;
    std::vector<Symbol> rhs;

    Production() = default;

    /**
     * @brief Constructs a production, normalizing `{Symbol::epsilon()}` to an empty `rhs`.
     * @param left  Left-hand side non-terminal.
     * @param right Right-hand side sequence of symbols (empty or `{Symbol::epsilon()}` for \L).
     */
    Production(Symbol left, std::vector<Symbol> right);

    /// Returns true if this is an epsilon (\L) production.
    [[nodiscard]] bool isEpsilon() const { return rhs.empty(); }

    /// Formats the production as `LHS -> RHS` (or `LHS -> \L` for epsilon).
    [[nodiscard]] std::string toString() const;

    auto operator<=>(const Production&) const = default;
};
