#include "grammar/ParseTableBuilder.h"

#include "grammar/Production.h"
#include "grammar/Symbol.h"

ParseTable buildParseTable(const Grammar& grammar, const FirstFollow& sets) {
    ParseTable table(grammar);

    for (const Production& production : grammar.getAllProductions()) {
        SymbolSet lookaheads = sets.firstOf(production.rhs);
        const bool nullable = lookaheads.erase(Symbol::epsilon()) > 0;

        // setProduction records any LL(1) conflict inside the table.
        for (const Symbol& terminal : lookaheads) {
            table.setProduction(production.lhs, terminal, production);
        }
        if (nullable) {
            for (const Symbol& terminal : sets.follow(production.lhs)) {
                table.setProduction(production.lhs, terminal, production);
            }
        }
    }

    // setSynch only fills cells that are still empty.
    for (const Symbol& non_terminal : grammar.getNonTerminals()) {
        for (const Symbol& terminal : sets.follow(non_terminal)) {
            table.setSynch(non_terminal, terminal);
        }
    }

    return table;
}
