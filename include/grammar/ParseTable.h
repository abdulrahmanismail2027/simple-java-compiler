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

enum class EntryType : std::uint8_t {
    Error,
    Synch,
    Production,
};

struct TableEntry {
    EntryType type = EntryType::Error;
    std::optional<Production> production;

    [[nodiscard]] bool isError() const { return type == EntryType::Error; }
    [[nodiscard]] bool isSynch() const { return type == EntryType::Synch; }
    [[nodiscard]] bool isProduction() const { return type == EntryType::Production; }

    [[nodiscard]] static TableEntry error() {
        return {};
    }

    [[nodiscard]] static TableEntry synch() {
        return {.type = EntryType::Synch, .production = std::nullopt};
    }

    [[nodiscard]] static TableEntry fromProduction(Production prod) {
        return {.type = EntryType::Production, .production = std::move(prod)};
    }

    [[nodiscard]] std::string toString() const;

    bool operator==(const TableEntry&) const = default;
};

struct TableConflict {
    Symbol non_terminal;
    Symbol terminal;
    Production existing_production;
    Production conflicting_production;

    [[nodiscard]] std::string toString() const;

    bool operator==(const TableConflict&) const = default;
};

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
    explicit ParseTable(const Grammar& grammar);
    ParseTable(
        const Symbol& start,
        const std::vector<Symbol>& non_terminal_list,
        const std::vector<Symbol>& terminal_list
    );

    void setStartSymbol(const Symbol& start);

    bool setProduction(
        const Symbol& non_terminal,
        const Symbol& terminal,
        Production production
    );
    void setSynch(const Symbol& non_terminal, const Symbol& terminal);

    [[nodiscard]] TableEntry getEntry(
        const Symbol& non_terminal,
        const Symbol& terminal
    ) const;

    [[nodiscard]] bool hasStartSymbol() const;
    [[nodiscard]] const Symbol& getStartSymbol() const;
    [[nodiscard]] const std::vector<Symbol>& getNonTerminals() const;
    [[nodiscard]] const std::vector<Symbol>& getTerminals() const;
    [[nodiscard]] bool hasNonTerminal(const Symbol& symbol) const;
    [[nodiscard]] bool hasTerminal(const Symbol& symbol) const;
    [[nodiscard]] bool hasConflicts() const;
    [[nodiscard]] const std::vector<TableConflict>& getConflicts() const;
    [[nodiscard]] std::string toString() const;
};
