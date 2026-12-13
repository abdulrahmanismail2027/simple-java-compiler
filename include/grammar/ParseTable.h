#pragma once

#include "grammar/Production.h"
#include "grammar/Symbol.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

class Grammar;

/// Action stored in a cell `M[NonTerminal, Terminal]` of an LL(1) predictive parsing table.
enum class EntryType : std::uint8_t {
    Error,      ///< Empty error cell: panic-mode discards the current input token.
    Synch,      ///< Synchronizing cell: panic-mode pops the non-terminal from the stack.
    Production, ///< Valid LL(1) rule to expand on the stack.
};

/// Single cell entry in a ParseTable.
struct TableEntry {
    EntryType type = EntryType::Error;
    std::optional<Production> production;

    [[nodiscard]] bool isError() const { return type == EntryType::Error; }
    [[nodiscard]] bool isSynch() const { return type == EntryType::Synch; }
    [[nodiscard]] bool isProduction() const { return type == EntryType::Production; }

    /// Creates an empty Error cell.
    [[nodiscard]] static TableEntry error() {
        return {};
    }

    /// Creates a panic-mode Synch cell.
    [[nodiscard]] static TableEntry synch() {
        return {.type = EntryType::Synch, .production = std::nullopt};
    }

    /// Creates a Production cell holding @p prod.
    [[nodiscard]] static TableEntry fromProduction(Production prod) {
        return {.type = EntryType::Production, .production = std::move(prod)};
    }

    /// Formats the cell as `""`, `"synch"`, or `LHS -> RHS`.
    [[nodiscard]] std::string toString() const;

    bool operator==(const TableEntry&) const = default;
};

/// Records an LL(1) conflict when two distinct productions map to the same table cell.
struct TableConflict {
    Symbol non_terminal;
    Symbol terminal;
    Production existing_production;
    Production conflicting_production;

    /// Formats a human-readable LL(1) conflict diagnostic.
    [[nodiscard]] std::string toString() const;

    bool operator==(const TableConflict&) const = default;
};

/**
 * @brief Self-contained LL(1) predictive parsing table `M[NonTerminal, Terminal]`.
 *
 * Stores the start symbol, ordered row/column headers (including `$`), cell entries
 * (`Error`, `Synch`, or `Production`), and any LL(1) conflicts detected during construction.
 */
class ParseTable {
    std::optional<Symbol> start_symbol;
    std::vector<Symbol> non_terminals;
    std::vector<Symbol> terminals;
    std::map<Symbol, std::map<Symbol, TableEntry>> table;
    std::vector<TableConflict> conflicts;

    void registerNonTerminal(const Symbol& symbol);
    void registerTerminal(const Symbol& symbol);
    static void validateNonTerminalKey(const Symbol& non_terminal);
    static void validateTerminalKey(const Symbol& terminal);

public:
    ParseTable() = default;

    /**
     * @brief Initializes row and column headers from @p grammar and appends `$`.
     * @throws std::logic_error If @p grammar has no start symbol.
     */
    explicit ParseTable(const Grammar& grammar);

    /**
     * @brief Initializes table headers explicitly and ensures `$` is included in columns.
     * @throws std::invalid_argument If any symbol key is invalid.
     */
    ParseTable(
        const Symbol& start,
        const std::vector<Symbol>& non_terminal_list,
        const std::vector<Symbol>& terminal_list
    );

    /**
     * @brief Sets the table's start symbol and pins it to the front of `getNonTerminals()`.
     * @throws std::invalid_argument If @p start is not a valid non-terminal.
     */
    void setStartSymbol(const Symbol& start);

    /**
     * @brief Sets a production at `M[non_terminal, terminal]`, overwriting `Error` or `Synch`.
     *
     * If a different production is already stored in that cell, keeps the existing entry,
     * records a deduplicated TableConflict, and returns `false`.
     * @return `true` if inserted (or identical to the existing production), `false` on conflict.
     * @throws std::invalid_argument If keys are invalid or `production.lhs != non_terminal`.
     */
    bool setProduction(
        const Symbol& non_terminal,
        const Symbol& terminal,
        Production production
    );

    /**
     * @brief Marks `M[non_terminal, terminal]` as `Synch` if the cell is currently `Error`.
     *
     * Never overwrites an existing `Production` entry.
     * @throws std::invalid_argument If keys are invalid.
     */
    void setSynch(const Symbol& non_terminal, const Symbol& terminal);

    /**
     * @brief Looks up `M[non_terminal, terminal]`, returning `TableEntry::error()` if absent.
     * @throws std::invalid_argument If @p non_terminal or @p terminal is not a valid key type.
     */
    [[nodiscard]] TableEntry getEntry(
        const Symbol& non_terminal,
        const Symbol& terminal
    ) const;

    /// Returns true if a start symbol has been set.
    [[nodiscard]] bool hasStartSymbol() const;

    /**
     * @brief Returns the start symbol used to initialize the LL(1) parsing stack.
     * @throws std::logic_error If no start symbol has been set.
     */
    [[nodiscard]] const Symbol& getStartSymbol() const;

    /// Returns all row non-terminals in deterministic order (start symbol first).
    [[nodiscard]] const std::vector<Symbol>& getNonTerminals() const;

    /// Returns all column terminals in deterministic order (including `$`).
    [[nodiscard]] const std::vector<Symbol>& getTerminals() const;

    /// Returns true if @p symbol is registered as a row non-terminal.
    [[nodiscard]] bool hasNonTerminal(const Symbol& symbol) const;

    /// Returns true if @p symbol is registered as a column terminal (or `$`).
    [[nodiscard]] bool hasTerminal(const Symbol& symbol) const;

    /// Returns true if any LL(1) conflicts were recorded (grammar is not LL(1)).
    [[nodiscard]] bool hasConflicts() const;

    /// Returns all recorded LL(1) conflicts in discovery order.
    [[nodiscard]] const std::vector<TableConflict>& getConflicts() const;

    /// Renders the full predictive parsing table as an aligned ASCII grid.
    [[nodiscard]] std::string toString() const;
};
