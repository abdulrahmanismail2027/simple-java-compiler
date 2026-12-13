#pragma once

#include "grammar/FirstFollow.h"
#include "grammar/Grammar.h"
#include "grammar/ParseTable.h"

/**
 * @brief Builds the LL(1) predictive parsing table of @p grammar.
 *
 * Every cell `M[A, a]` with `a` in FOLLOW(A) and no production is marked `Synch` for
 * panic-mode recovery; all other unfilled cells stay `Error`.
 *
 * Construction does not stop at a conflict, so the returned table reports all of them.
 * The grammar is LL(1) only if `hasConflicts()` is false, which callers must check before
 * parsing with the table.
 *
 * @param sets FIRST and FOLLOW sets computed from the same @p grammar.
 * @throws std::logic_error If @p grammar has no start symbol.
 * @throws std::invalid_argument If @p sets does not cover the symbols of @p grammar.
 */
[[nodiscard]] ParseTable buildParseTable(const Grammar& grammar, const FirstFollow& sets);
