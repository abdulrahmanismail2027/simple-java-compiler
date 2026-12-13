#include "grammar/FirstFollow.h"

#include "grammar/Production.h"

#include <cstddef>
#include <stdexcept>

namespace {

/// Adds @p source to @p target and returns true if @p target grew.
bool insertAll(SymbolSet& target, const SymbolSet& source) {
    const std::size_t old_size = target.size();
    target.insert(source.begin(), source.end());
    return target.size() != old_size;
}

const SymbolSet& findSet(const std::map<Symbol, SymbolSet>& sets, const Symbol& non_terminal) {
    const auto it = sets.find(non_terminal);
    if (it == sets.end()) {
        throw std::invalid_argument(
            "'" + non_terminal.name + "' is not a non-terminal of the analyzed grammar");
    }
    return it->second;
}

std::string formatSet(const SymbolSet& symbols) {
    std::string result = "{";
    for (const Symbol& symbol : symbols) {
        result += result.size() == 1 ? " " : ", ";
        result += symbol.name;
    }
    return result + " }";
}

}

FirstFollow::FirstFollow(const Grammar& grammar) : non_terminals(grammar.getNonTerminals()) {
    const Symbol& start = grammar.getStartSymbol();

    if (const auto undefined = grammar.getUndefinedNonTerminals(); !undefined.empty()) {
        std::string message = "Non-terminals used without any production:";
        for (const Symbol& symbol : undefined) {
            message += " '" + symbol.name + "'";
        }
        throw std::invalid_argument(message);
    }

    for (const Symbol& non_terminal : non_terminals) {
        first_sets[non_terminal];
        follow_sets[non_terminal];
    }

    computeFirst(grammar);
    follow_sets[start].insert(Symbol::endOfInput());
    computeFollow(grammar);
}

void FirstFollow::computeFirst(const Grammar& grammar) {
    const std::vector<Production> productions = grammar.getAllProductions();

    bool changed = true;
    while (changed) {
        changed = false;
        for (const Production& production : productions) {
            if (insertAll(first_sets[production.lhs], firstOf(production.rhs))) {
                changed = true;
            }
        }
    }
}

void FirstFollow::computeFollow(const Grammar& grammar) {
    const std::vector<Production> productions = grammar.getAllProductions();

    bool changed = true;
    while (changed) {
        changed = false;
        for (const Production& production : productions) {
            const std::span<const Symbol> rhs(production.rhs);
            for (std::size_t i = 0; i < rhs.size(); ++i) {
                if (!rhs[i].isNonTerminal()) {
                    continue;
                }

                // A -> alpha B beta: FIRST(beta) without epsilon goes into FOLLOW(B), and
                // FOLLOW(A) does too when beta is empty or nullable.
                SymbolSet additions = firstOf(rhs.subspan(i + 1));
                if (additions.erase(Symbol::epsilon()) > 0) {
                    insertAll(additions, follow_sets[production.lhs]);
                }
                if (insertAll(follow_sets[rhs[i]], additions)) {
                    changed = true;
                }
            }
        }
    }
}

const SymbolSet& FirstFollow::first(const Symbol& non_terminal) const {
    return findSet(first_sets, non_terminal);
}

const SymbolSet& FirstFollow::follow(const Symbol& non_terminal) const {
    return findSet(follow_sets, non_terminal);
}

SymbolSet FirstFollow::firstOf(const std::span<const Symbol> sequence) const {
    SymbolSet result;
    for (const Symbol& symbol : sequence) {
        if (symbol.isEpsilon()) {
            continue;
        }
        if (!symbol.isNonTerminal()) {
            result.insert(symbol);
            return result;
        }

        const SymbolSet& symbol_first = first(symbol);
        insertAll(result, symbol_first);
        result.erase(Symbol::epsilon());
        if (!symbol_first.contains(Symbol::epsilon())) {
            return result;
        }
    }

    result.insert(Symbol::epsilon());
    return result;
}

std::string FirstFollow::toString() const {
    std::string result;
    for (const Symbol& non_terminal : non_terminals) {
        result += "FIRST(" + non_terminal.name + ") = " + formatSet(first(non_terminal)) + '\n';
    }
    result += '\n';
    for (const Symbol& non_terminal : non_terminals) {
        result += "FOLLOW(" + non_terminal.name + ") = " + formatSet(follow(non_terminal)) + '\n';
    }
    return result;
}
