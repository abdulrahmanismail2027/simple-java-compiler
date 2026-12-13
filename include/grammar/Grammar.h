#pragma once

#include "grammar/Production.h"
#include "grammar/Symbol.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

class Grammar {
    std::optional<Symbol> start_symbol;
    std::vector<Symbol> non_terminals;
    std::vector<Symbol> terminals;
    std::vector<Symbol> reserved_non_terminals;
    std::map<Symbol, std::vector<Production>> productions;

    void rebuildSymbolSets();

public:
    Grammar() = default;
    explicit Grammar(const Symbol& start);

    [[nodiscard]] static Production normalizeProduction(Production production);

    void setStartSymbol(const Symbol& symbol);
    void addProduction(Production production);
    void setProductions(const Symbol& lhs, std::vector<Production> new_productions);
    void removeNonTerminal(const Symbol& lhs);

    [[nodiscard]] Symbol makeUniqueNonTerminal(const std::string& base_name);

    [[nodiscard]] bool hasStartSymbol() const;
    [[nodiscard]] const Symbol& getStartSymbol() const;
    [[nodiscard]] const std::vector<Symbol>& getNonTerminals() const;
    [[nodiscard]] const std::vector<Symbol>& getTerminals() const;
    [[nodiscard]] const std::vector<Production>& getProductionsFor(const Symbol& lhs) const;
    [[nodiscard]] std::vector<Production> getAllProductions() const;
    [[nodiscard]] bool hasNonTerminal(const Symbol& symbol) const;
    [[nodiscard]] bool hasTerminal(const Symbol& symbol) const;
    [[nodiscard]] std::vector<Symbol> getUndefinedNonTerminals() const;
};
