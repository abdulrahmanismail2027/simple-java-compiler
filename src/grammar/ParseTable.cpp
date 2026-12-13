#include "grammar/ParseTable.h"

#include "grammar/Grammar.h"

#include <algorithm>
#include <cstddef>
#include <iomanip>
#include <ranges>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <utility>

std::string TableEntry::toString() const {
    if (isSynch()) {
        return "synch";
    }
    if (isProduction() && production.has_value()) {
        return production->toString();
    }
    return "";
}

std::string TableConflict::toString() const {
    return "LL(1) conflict at M[" + non_terminal.name + ", " + terminal.name + "]: '" +
           existing_production.toString() + "' vs '" +
           conflicting_production.toString() + "'";
}

void ParseTable::registerNonTerminal(const Symbol& symbol) {
    if (!std::ranges::contains(non_terminals, symbol)) {
        non_terminals.push_back(symbol);
    }
}

void ParseTable::registerTerminal(const Symbol& symbol) {
    if (!std::ranges::contains(terminals, symbol)) {
        terminals.push_back(symbol);
    }
}

void ParseTable::validateNonTerminalKey(const Symbol& non_terminal) {
    if (!non_terminal.isNonTerminal() || non_terminal.name.empty()) {
        throw std::invalid_argument("ParseTable row key must be a non-empty non-terminal");
    }
    if (non_terminal.name == "$") {
        throw std::invalid_argument(
            "Reserved end-of-input symbol '$' cannot be used as a row key");
    }
}

void ParseTable::validateTerminalKey(const Symbol& terminal) {
    if (terminal.isEndOfInput()) {
        if (terminal != Symbol::endOfInput()) {
            throw std::invalid_argument("End-of-input column key must be Symbol::endOfInput()");
        }
        return;
    }
    if (!terminal.isTerminal() || terminal.name.empty()) {
        throw std::invalid_argument(
            "ParseTable column key must be a non-empty terminal or end-of-input '$'");
    }
    if (terminal.name == "$") {
        throw std::invalid_argument(
            "Use Symbol::endOfInput() rather than Symbol::terminal(\"$\") for '$'");
    }
}

ParseTable::ParseTable(const Grammar& grammar)
    : ParseTable(
          grammar.getStartSymbol(),
          grammar.getNonTerminals(),
          grammar.getTerminals()) {}

ParseTable::ParseTable(
    const Symbol& start,
    const std::vector<Symbol>& non_terminal_list,
    const std::vector<Symbol>& terminal_list
) {
    setStartSymbol(start);

    for (const Symbol& non_terminal : non_terminal_list) {
        validateNonTerminalKey(non_terminal);
        registerNonTerminal(non_terminal);
    }

    for (const Symbol& terminal : terminal_list) {
        validateTerminalKey(terminal);
        registerTerminal(terminal);
    }

    registerTerminal(Symbol::endOfInput());
}

void ParseTable::setStartSymbol(const Symbol& start) {
    validateNonTerminalKey(start);

    start_symbol = start;
    std::erase(non_terminals, start);
    non_terminals.insert(non_terminals.begin(), start);
}

bool ParseTable::setProduction(
    const Symbol& non_terminal,
    const Symbol& terminal,
    Production production
) {
    validateNonTerminalKey(non_terminal);
    validateTerminalKey(terminal);
    production = Grammar::normalizeProduction(std::move(production));
    if (production.lhs != non_terminal) {
        throw std::invalid_argument("Production LHS must match ParseTable row non-terminal");
    }

    registerNonTerminal(non_terminal);
    registerTerminal(terminal);

    auto& cell = table[non_terminal][terminal];
    if (cell.isProduction() && cell.production.has_value()) {
        if (*cell.production == production) {
            return true;
        }
        TableConflict conflict{
            .non_terminal = non_terminal,
            .terminal = terminal,
            .existing_production = *cell.production,
            .conflicting_production = std::move(production),
        };
        if (!std::ranges::contains(conflicts, conflict)) {
            conflicts.push_back(std::move(conflict));
        }
        return false;
    }

    cell = TableEntry::fromProduction(std::move(production));
    return true;
}

void ParseTable::setSynch(const Symbol& non_terminal, const Symbol& terminal) {
    validateNonTerminalKey(non_terminal);
    validateTerminalKey(terminal);

    registerNonTerminal(non_terminal);
    registerTerminal(terminal);

    if (auto& cell = table[non_terminal][terminal]; cell.isError()) {
        cell = TableEntry::synch();
    }
}

TableEntry ParseTable::getEntry(
    const Symbol& non_terminal,
    const Symbol& terminal
) const {
    validateNonTerminalKey(non_terminal);
    validateTerminalKey(terminal);

    if (const auto row = table.find(non_terminal); row != table.end()) {
        if (const auto cell = row->second.find(terminal); cell != row->second.end()) {
            return cell->second;
        }
    }
    return TableEntry::error();
}

bool ParseTable::hasStartSymbol() const {
    return start_symbol.has_value();
}

const Symbol& ParseTable::getStartSymbol() const {
    if (!start_symbol.has_value()) {
        throw std::logic_error("ParseTable has no start symbol");
    }
    return *start_symbol;
}

const std::vector<Symbol>& ParseTable::getNonTerminals() const {
    return non_terminals;
}

const std::vector<Symbol>& ParseTable::getTerminals() const {
    return terminals;
}

bool ParseTable::hasNonTerminal(const Symbol& symbol) const {
    return std::ranges::contains(non_terminals, symbol);
}

bool ParseTable::hasTerminal(const Symbol& symbol) const {
    return std::ranges::contains(terminals, symbol);
}

bool ParseTable::hasConflicts() const {
    return !conflicts.empty();
}

const std::vector<TableConflict>& ParseTable::getConflicts() const {
    return conflicts;
}

std::string ParseTable::toString() const {
    constexpr std::string_view kHeaderLabel = "NonTerminal";
    std::size_t row_header_width = kHeaderLabel.size();
    for (const Symbol& nt : non_terminals) {
        row_header_width = std::max(row_header_width, nt.name.size());
    }

    std::vector<std::size_t> col_widths;
    col_widths.reserve(terminals.size());
    for (const Symbol& terminal : terminals) {
        col_widths.push_back(terminal.name.size());
    }

    std::vector<std::vector<std::string>> rendered_rows;
    rendered_rows.reserve(non_terminals.size());
    for (const Symbol& nt : non_terminals) {
        std::vector<std::string> row;
        row.reserve(terminals.size());
        const auto row_it = table.find(nt);
        for (const auto& [terminal, width] : std::views::zip(terminals, col_widths)) {
            std::string cell_text;
            if (row_it != table.end()) {
                if (const auto cell_it = row_it->second.find(terminal);
                    cell_it != row_it->second.end()) {
                    cell_text = cell_it->second.toString();
                }
            }
            width = std::max(width, cell_text.size());
            row.push_back(std::move(cell_text));
        }
        rendered_rows.push_back(std::move(row));
    }

    std::ostringstream out;
    out << std::left << std::setw(static_cast<int>(row_header_width)) << kHeaderLabel;
    for (const auto& [terminal, width] : std::views::zip(terminals, col_widths)) {
        out << " | " << std::setw(static_cast<int>(width)) << terminal.name;
    }
    out << '\n';

    out << std::string(row_header_width, '-');
    for (const std::size_t width : col_widths) {
        out << "-+-" << std::string(width, '-');
    }
    out << '\n';

    for (const auto& [nt, row] : std::views::zip(non_terminals, rendered_rows)) {
        out << std::left << std::setw(static_cast<int>(row_header_width)) << nt.name;
        for (const auto& [cell_text, width] : std::views::zip(row, col_widths)) {
            out << " | " << std::setw(static_cast<int>(width)) << cell_text;
        }
        out << '\n';
    }

    return out.str();
}
