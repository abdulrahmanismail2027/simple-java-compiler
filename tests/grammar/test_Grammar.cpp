#include <gtest/gtest.h>

#include "grammar/Grammar.h"
#include "grammar/Production.h"
#include "grammar/Symbol.h"

#include <stdexcept>
#include <unordered_set>
#include <vector>

TEST(GrammarTest, SymbolEqualityOrderingAndHashing) {
    const Symbol term_id = Symbol::terminal("id");
    const Symbol nt_id = Symbol::nonTerminal("id");
    const Symbol eps = Symbol::epsilon();
    const Symbol eof = Symbol::endOfInput();

    EXPECT_NE(term_id, nt_id);
    EXPECT_TRUE(term_id.isTerminal());
    EXPECT_TRUE(nt_id.isNonTerminal());
    EXPECT_TRUE(eps.isEpsilon());
    EXPECT_TRUE(eof.isEndOfInput());

    const std::unordered_set symbols{term_id, nt_id, eps, eof, Symbol::terminal("id")};
    EXPECT_EQ(symbols.size(), 4u);
}

TEST(GrammarTest, ProductionNormalizesEpsilonAndFormatsEscapedTerminals) {
    const Symbol a = Symbol::nonTerminal("A");
    const Production eps_prod(a, {Symbol::epsilon()});
    EXPECT_TRUE(eps_prod.isEpsilon());
    EXPECT_EQ(eps_prod.toString(), "A -> \\L");

    const Production mixed(a, {
        Symbol::terminal("'"),
        Symbol::nonTerminal("B"),
        Symbol::terminal("\\"),
    });
    EXPECT_FALSE(mixed.isEpsilon());
    EXPECT_EQ(mixed.toString(), "A -> '\\'' B '\\\\'");
}

TEST(GrammarTest, PreservesSymbolInsertionOrderAndDeduplicatesProductions) {
    Grammar grammar;
    const Symbol expr = Symbol::nonTerminal("E");
    const Symbol term = Symbol::nonTerminal("T");
    const Symbol plus = Symbol::terminal("+");
    const Symbol id = Symbol::terminal("id");

    grammar.addProduction(Production(expr, {expr, plus, term}));
    grammar.addProduction(Production(expr, {term}));
    grammar.addProduction(Production(expr, {term}));
    grammar.addProduction(Production(term, {id}));

    ASSERT_TRUE(grammar.hasStartSymbol());
    EXPECT_EQ(grammar.getStartSymbol(), expr);
    EXPECT_EQ(grammar.getNonTerminals(), (std::vector{expr, term}));
    EXPECT_EQ(grammar.getTerminals(), (std::vector{plus, id}));
    EXPECT_TRUE(grammar.hasNonTerminal(expr));
    EXPECT_FALSE(grammar.hasNonTerminal(Symbol::nonTerminal("Z")));
    EXPECT_TRUE(grammar.hasTerminal(id));
    EXPECT_FALSE(grammar.hasTerminal(Symbol::terminal("num")));
    EXPECT_EQ(grammar.getProductionsFor(expr).size(), 2u);
    EXPECT_EQ(grammar.getProductionsFor(term).size(), 1u);
    EXPECT_TRUE(grammar.getProductionsFor(Symbol::nonTerminal("UNKNOWN")).empty());
    EXPECT_EQ(grammar.getAllProductions().size(), 3u);
}

TEST(GrammarTest, SetProductionsRebuildsSymbolSetsAndRemovesStaleSymbols) {
    Grammar grammar;
    const Symbol expr = Symbol::nonTerminal("E");
    const Symbol dead_nt = Symbol::nonTerminal("DEAD");
    const Symbol old_term = Symbol::terminal("old");
    const Symbol new_term = Symbol::terminal("new");

    grammar.addProduction(Production(expr, {old_term, dead_nt}));
    grammar.addProduction(Production(dead_nt, {old_term}));

    grammar.setProductions(expr, {Production(expr, {new_term}), Production(expr, {new_term})});
    grammar.removeNonTerminal(dead_nt);

    EXPECT_EQ(grammar.getProductionsFor(expr).size(), 1u);
    EXPECT_TRUE(grammar.hasTerminal(new_term));
    EXPECT_FALSE(grammar.hasTerminal(old_term));
    EXPECT_FALSE(grammar.hasNonTerminal(dead_nt));
    EXPECT_EQ(grammar.getNonTerminals(), std::vector{expr});
    EXPECT_EQ(grammar.getTerminals(), std::vector{new_term});

    grammar.setProductions(expr, {});
    EXPECT_TRUE(grammar.getProductionsFor(expr).empty());
    EXPECT_TRUE(grammar.getTerminals().empty());
    EXPECT_EQ(grammar.getNonTerminals(), std::vector{expr});
}

TEST(GrammarTest, MakeUniqueNonTerminalReservesNamesAndStartSymbolUpdatesCleanly) {
    Grammar grammar(Symbol::nonTerminal("OLD"));
    const Symbol s = Symbol::nonTerminal("S");
    const Symbol a = Symbol::nonTerminal("A");

    grammar.setStartSymbol(s);
    EXPECT_EQ(grammar.getNonTerminals(), std::vector{s});

    grammar.addProduction(Production(s, {a}));
    grammar.addProduction(Production(a, {Symbol::terminal("x")}));

    const Symbol first = grammar.makeUniqueNonTerminal("A");
    const Symbol second = grammar.makeUniqueNonTerminal("A");
    EXPECT_EQ(first, Symbol::nonTerminal("A'"));
    EXPECT_EQ(second, Symbol::nonTerminal("A''"));
    EXPECT_FALSE(grammar.hasNonTerminal(first));

    grammar.setStartSymbol(a);
    EXPECT_EQ(grammar.getStartSymbol(), a);
    EXPECT_EQ(grammar.getNonTerminals().front(), a);
}

TEST(GrammarTest, TracksUndefinedNonTerminals) {
    Grammar grammar;
    const Symbol s = Symbol::nonTerminal("S");
    const Symbol defined = Symbol::nonTerminal("DEF");
    const Symbol missing = Symbol::nonTerminal("MISSING");

    grammar.addProduction(Production(s, {defined, missing}));
    grammar.addProduction(Production(defined, {Symbol::terminal("ok")}));

    EXPECT_FALSE(grammar.getProductionsFor(s).empty());
    EXPECT_FALSE(grammar.getProductionsFor(defined).empty());
    EXPECT_TRUE(grammar.getProductionsFor(missing).empty());
    EXPECT_EQ(grammar.getUndefinedNonTerminals(), std::vector{missing});
}

TEST(GrammarTest, RejectsInvalidProductionsAndMutations) {
    Grammar empty;
    EXPECT_FALSE(empty.hasStartSymbol());
    EXPECT_THROW((void)empty.getStartSymbol(), std::logic_error);

    const Symbol a = Symbol::nonTerminal("A");
    const Symbol b = Symbol::nonTerminal("B");

    EXPECT_THROW(empty.setStartSymbol(Symbol::terminal("t")), std::invalid_argument);
    EXPECT_THROW(empty.setStartSymbol(Symbol::nonTerminal("")), std::invalid_argument);
    EXPECT_THROW(empty.setStartSymbol(Symbol::nonTerminal("$")), std::invalid_argument);
    EXPECT_THROW((void)empty.makeUniqueNonTerminal(""), std::invalid_argument);
    EXPECT_THROW(
        empty.addProduction(Production(Symbol::terminal("a"), {a})),
        std::invalid_argument);
    EXPECT_THROW(
        empty.addProduction(Production(a, {Symbol::epsilon(), a})),
        std::invalid_argument);
    EXPECT_THROW(
        empty.addProduction(Production(a, {Symbol::endOfInput()})),
        std::invalid_argument);
    EXPECT_THROW(
        empty.addProduction(Production(a, {Symbol::terminal("$")})),
        std::invalid_argument);
    EXPECT_THROW(
        empty.addProduction(Production(a, {Symbol::nonTerminal("$")})),
        std::invalid_argument);
    EXPECT_THROW(
        empty.addProduction(Production(a, {Symbol::terminal("")})),
        std::invalid_argument);
    EXPECT_THROW(
        empty.setProductions(a, {Production(b, {})}),
        std::invalid_argument);

    empty.setStartSymbol(a);
    EXPECT_THROW(empty.removeNonTerminal(a), std::invalid_argument);
}
