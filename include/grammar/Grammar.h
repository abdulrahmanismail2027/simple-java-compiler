#pragma once

#include "grammar/Production.h"
#include "grammar/Symbol.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

/**
 * @brief Context-free grammar storing ordered symbols and productions grouped by LHS.
 *
 * Preserves first-seen insertion order for non-terminals and terminals, with the
 * start symbol always pinned at the front of `getNonTerminals()`.
 */
class Grammar {
    std::optional<Symbol> start_symbol;
    std::vector<Symbol> non_terminals;
    std::vector<Symbol> terminals;
    std::vector<Symbol> reserved_non_terminals;
    std::map<Symbol, std::vector<Production>> productions;

    void rebuildSymbolSets();

public:
    Grammar() = default;

    /// Constructs an empty grammar with the given start non-terminal.
    explicit Grammar(const Symbol& start);

    /**
     * @brief Validates a production and normalizes `{Symbol::epsilon()}` to an empty RHS.
     * @throws std::invalid_argument If LHS is invalid, epsilon is mixed with other symbols,
     *         or RHS contains empty symbols or reserved `$`.
     */
    [[nodiscard]] static Production normalizeProduction(Production production);

    /**
     * @brief Sets the grammar's start symbol and pins it to the front of `getNonTerminals()`.
     * @throws std::invalid_argument If @p symbol is not a valid non-terminal.
     */
    void setStartSymbol(const Symbol& symbol);

    /**
     * @brief Validates and adds a production (ignoring exact duplicates).
     *
     * Sets `start_symbol` to `production.lhs` if no start symbol has been set yet.
     * @throws std::invalid_argument If @p production fails validation.
     */
    void addProduction(Production production);

    /**
     * @brief Replaces all productions for @p lhs and rebuilds the active symbol lists.
     *
     * Passing an empty vector removes @p lhs's productions. Note: mutating calls may
     * reallocate the vectors returned by `getNonTerminals()` / `getTerminals()`.
     * @throws std::invalid_argument If @p lhs is invalid or any production's LHS mismatches @p lhs.
     */
    void setProductions(const Symbol& lhs, std::vector<Production> new_productions);

    /**
     * @brief Removes all productions for @p lhs and prunes any orphaned symbols.
     * @throws std::invalid_argument If @p lhs is invalid or is the grammar's start symbol.
     */
    void removeNonTerminal(const Symbol& lhs);

    /**
     * @brief Generates and reserves a fresh non-terminal name (e.g. `A'`, `A''`).
     *
     * Repeated calls with the same @p base_name return distinct names even before
     * productions are added for them.
     * @throws std::invalid_argument If @p base_name is empty.
     */
    [[nodiscard]] Symbol makeUniqueNonTerminal(const std::string& base_name);

    /// Returns true if a start symbol has been set.
    [[nodiscard]] bool hasStartSymbol() const;

    /**
     * @brief Returns the grammar's start symbol.
     * @throws std::logic_error If no start symbol has been set.
     */
    [[nodiscard]] const Symbol& getStartSymbol() const;

    /// Returns all active non-terminals in deterministic order (start symbol first).
    [[nodiscard]] const std::vector<Symbol>& getNonTerminals() const;

    /// Returns all active terminals in deterministic insertion order.
    [[nodiscard]] const std::vector<Symbol>& getTerminals() const;

    /// Returns all productions for @p lhs (or an empty vector if none exist).
    [[nodiscard]] const std::vector<Production>& getProductionsFor(const Symbol& lhs) const;

    /// Returns all productions across the grammar in non-terminal order.
    [[nodiscard]] std::vector<Production> getAllProductions() const;

    /// Returns true if @p symbol is an active non-terminal in this grammar.
    [[nodiscard]] bool hasNonTerminal(const Symbol& symbol) const;

    /// Returns true if @p symbol is an active terminal in this grammar.
    [[nodiscard]] bool hasTerminal(const Symbol& symbol) const;

    /// Returns non-terminals referenced in RHS rules that have no productions defined.
    [[nodiscard]] std::vector<Symbol> getUndefinedNonTerminals() const;
};
