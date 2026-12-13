#include "grammar/Grammar.h"

#include <algorithm>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace {

void validateNonTerminal(const Symbol& symbol, const std::string_view label) {
    if (!symbol.isNonTerminal() || symbol.name.empty()) {
        throw std::invalid_argument(std::string(label) + " must be a non-empty non-terminal");
    }
    if (symbol.name == "$") {
        throw std::invalid_argument(
            "Reserved end-of-input symbol '$' cannot be used as a non-terminal");
    }
}

void pushUnique(std::vector<Symbol>& list, const Symbol& symbol) {
    if (!std::ranges::contains(list, symbol)) {
        list.push_back(symbol);
    }
}

void keepAndAppend(
    std::vector<Symbol>& ordered,
    const std::vector<Symbol>& active,
    const Symbol* const pinned_first = nullptr
) {
    std::vector<Symbol> next;
    if (pinned_first != nullptr) {
        next.push_back(*pinned_first);
    }
    for (const Symbol& existing : ordered) {
        if (std::ranges::contains(active, existing)) {
            pushUnique(next, existing);
        }
    }
    for (const Symbol& symbol : active) {
        pushUnique(next, symbol);
    }
    ordered = std::move(next);
}

}

Grammar::Grammar(const Symbol& start) {
    setStartSymbol(start);
}

void Grammar::rebuildSymbolSets() {
    std::vector<Symbol> active_non_terminals;
    std::vector<Symbol> active_terminals;

    if (start_symbol.has_value()) {
        pushUnique(active_non_terminals, *start_symbol);
    }

    for (const auto& [lhs, rules] : productions) {
        if (rules.empty()) {
            continue;
        }
        pushUnique(active_non_terminals, lhs);
        for (const Production& prod : rules) {
            for (const Symbol& symbol : prod.rhs) {
                if (symbol.isNonTerminal()) {
                    pushUnique(active_non_terminals, symbol);
                } else if (symbol.isTerminal()) {
                    pushUnique(active_terminals, symbol);
                }
            }
        }
    }

    keepAndAppend(
        non_terminals,
        active_non_terminals,
        start_symbol.has_value() ? &*start_symbol : nullptr);
    keepAndAppend(terminals, active_terminals);
}

Production Grammar::normalizeProduction(Production production) {
    validateNonTerminal(production.lhs, "Production LHS");

    if (production.rhs.size() == 1 && production.rhs.front().isEpsilon()) {
        production.rhs.clear();
        return production;
    }

    for (const Symbol& symbol : production.rhs) {
        if (symbol.isEpsilon()) {
            throw std::invalid_argument(
                "Epsilon cannot be combined with other symbols in a production");
        }
        if (symbol.isEndOfInput()) {
            throw std::invalid_argument(
                "End-of-input symbol '$' cannot appear in a production RHS");
        }
        if (symbol.name.empty()) {
            throw std::invalid_argument("Production RHS contains an empty symbol");
        }
        if (symbol.name == "$") {
            throw std::invalid_argument(
                "Reserved end-of-input symbol '$' cannot appear in a production RHS");
        }
    }

    return production;
}

void Grammar::setStartSymbol(const Symbol& symbol) {
    validateNonTerminal(symbol, "Start symbol");

    start_symbol = symbol;
    std::erase(reserved_non_terminals, symbol);
    rebuildSymbolSets();
}

void Grammar::addProduction(Production production) {
    production = normalizeProduction(std::move(production));
    std::erase(reserved_non_terminals, production.lhs);

    if (!start_symbol.has_value()) {
        start_symbol = production.lhs;
    }
    pushUnique(non_terminals, production.lhs);

    for (const Symbol& symbol : production.rhs) {
        if (symbol.isNonTerminal()) {
            std::erase(reserved_non_terminals, symbol);
            pushUnique(non_terminals, symbol);
        } else if (symbol.isTerminal()) {
            pushUnique(terminals, symbol);
        }
    }

    if (auto& bucket = productions[production.lhs];
        !std::ranges::contains(bucket, production)) {
        bucket.push_back(std::move(production));
    }
}

void Grammar::setProductions(const Symbol& lhs, std::vector<Production> new_productions) {
    validateNonTerminal(lhs, "Production LHS");

    std::vector<Production> normalized;
    normalized.reserve(new_productions.size());
    for (auto& production : new_productions) {
        production = normalizeProduction(std::move(production));
        if (production.lhs != lhs) {
            throw std::invalid_argument("All productions in setProductions must match LHS");
        }
        if (!std::ranges::contains(normalized, production)) {
            normalized.push_back(std::move(production));
        }
    }

    if (normalized.empty()) {
        productions.erase(lhs);
        rebuildSymbolSets();
        return;
    }

    std::erase(reserved_non_terminals, lhs);
    if (!start_symbol.has_value()) {
        start_symbol = lhs;
    }

    productions[lhs] = std::move(normalized);
    rebuildSymbolSets();
}

void Grammar::removeNonTerminal(const Symbol& lhs) {
    validateNonTerminal(lhs, "Non-terminal to remove");
    if (start_symbol.has_value() && lhs == *start_symbol) {
        throw std::invalid_argument("Cannot remove the grammar's start symbol");
    }

    productions.erase(lhs);
    std::erase(reserved_non_terminals, lhs);
    rebuildSymbolSets();
}

Symbol Grammar::makeUniqueNonTerminal(const std::string& base_name) {
    if (base_name.empty()) {
        throw std::invalid_argument("Base name for unique non-terminal cannot be empty");
    }

    std::string candidate = base_name + "'";
    Symbol symbol = Symbol::nonTerminal(candidate);
    while (std::ranges::contains(non_terminals, symbol) ||
           std::ranges::contains(reserved_non_terminals, symbol)) {
        candidate.push_back('\'');
        symbol = Symbol::nonTerminal(candidate);
    }
    reserved_non_terminals.push_back(symbol);
    return symbol;
}

bool Grammar::hasStartSymbol() const {
    return start_symbol.has_value();
}

const Symbol& Grammar::getStartSymbol() const {
    if (!start_symbol.has_value()) {
        throw std::logic_error("Grammar has no start symbol");
    }
    return *start_symbol;
}

const std::vector<Symbol>& Grammar::getNonTerminals() const {
    return non_terminals;
}

const std::vector<Symbol>& Grammar::getTerminals() const {
    return terminals;
}

const std::vector<Production>& Grammar::getProductionsFor(const Symbol& lhs) const {
    static constexpr std::vector<Production> empty_productions;
    if (const auto it = productions.find(lhs); it != productions.end()) {
        return it->second;
    }
    return empty_productions;
}

std::vector<Production> Grammar::getAllProductions() const {
    std::vector<Production> result;
    for (const Symbol& non_terminal : non_terminals) {
        if (const auto it = productions.find(non_terminal); it != productions.end()) {
            result.append_range(it->second);
        }
    }
    return result;
}

bool Grammar::hasNonTerminal(const Symbol& symbol) const {
    return std::ranges::contains(non_terminals, symbol);
}

bool Grammar::hasTerminal(const Symbol& symbol) const {
    return std::ranges::contains(terminals, symbol);
}

std::vector<Symbol> Grammar::getUndefinedNonTerminals() const {
    std::vector<Symbol> undefined;
    for (const Symbol& non_terminal : non_terminals) {
        if (getProductionsFor(non_terminal).empty()) {
            undefined.push_back(non_terminal);
        }
    }
    return undefined;
}
