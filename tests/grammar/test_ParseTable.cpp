#include <gtest/gtest.h>

#include "grammar/Grammar.h"
#include "grammar/ParseTable.h"
#include "grammar/Production.h"
#include "grammar/Symbol.h"

#include <stdexcept>
#include <string>
#include <vector>

TEST(ParseTableTest, InitializesFromGrammarAndAppendsEndOfInput) {
    Grammar grammar;
    const Symbol expr = Symbol::nonTerminal("E");
    const Symbol id = Symbol::terminal("id");
    grammar.addProduction(Production(expr, {id}));

    const ParseTable table(grammar);

    ASSERT_TRUE(table.hasStartSymbol());
    EXPECT_EQ(table.getStartSymbol(), expr);
    EXPECT_EQ(table.getNonTerminals(), std::vector{expr});
    EXPECT_EQ(table.getTerminals(), (std::vector{id, Symbol::endOfInput()}));
    EXPECT_TRUE(table.hasNonTerminal(expr));
    EXPECT_TRUE(table.hasTerminal(id));
    EXPECT_TRUE(table.hasTerminal(Symbol::endOfInput()));
    EXPECT_FALSE(table.hasTerminal(Symbol::terminal("num")));
    EXPECT_FALSE(table.hasConflicts());
    EXPECT_TRUE(table.getEntry(expr, id).isError());
}

TEST(ParseTableTest, HandlesSynchAndProductionOverwritePrecedence) {
    const Symbol expr = Symbol::nonTerminal("E");
    const Symbol id = Symbol::terminal("id");
    const Symbol rparen = Symbol::terminal(")");
    const Production prod(expr, {id});
    const Production eps_prod(expr, {Symbol::epsilon()});

    ParseTable table(expr, {expr}, {id, rparen});

    table.setSynch(expr, id);
    ASSERT_TRUE(table.getEntry(expr, id).isSynch());
    EXPECT_TRUE(table.setProduction(expr, id, prod));
    table.setSynch(expr, id);

    const TableEntry prod_entry = table.getEntry(expr, id);
    ASSERT_TRUE(prod_entry.isProduction());
    ASSERT_TRUE(prod_entry.production.has_value());
    EXPECT_EQ(*prod_entry.production, prod);

    table.setSynch(expr, rparen);
    EXPECT_TRUE(table.getEntry(expr, rparen).isSynch());
    EXPECT_EQ(table.getEntry(expr, rparen).toString(), "synch");

    EXPECT_TRUE(table.setProduction(expr, Symbol::endOfInput(), eps_prod));
    const TableEntry eof_entry = table.getEntry(expr, Symbol::endOfInput());
    ASSERT_TRUE(eof_entry.isProduction());
    ASSERT_TRUE(eof_entry.production.has_value());
    EXPECT_TRUE(eof_entry.production->isEpsilon());
}

TEST(ParseTableTest, DetectsAndDeduplicatesLL1ConflictsIncludingNormalizedEpsilon) {
    const Symbol stmt = Symbol::nonTerminal("S");
    const Symbol id = Symbol::terminal("id");
    const Production first(stmt, {id});
    const Production second(stmt, {});
    const Production third(stmt, {Symbol::terminal("num")});

    ParseTable table(stmt, {stmt}, {id});

    EXPECT_TRUE(table.setProduction(stmt, id, first));
    EXPECT_TRUE(table.setProduction(stmt, id, first));
    EXPECT_FALSE(table.hasConflicts());

    EXPECT_FALSE(table.setProduction(stmt, id, second));
    EXPECT_FALSE(table.setProduction(stmt, id, Production(stmt, {Symbol::epsilon()})));
    EXPECT_TRUE(table.hasConflicts());
    ASSERT_EQ(table.getConflicts().size(), 1u);

    EXPECT_FALSE(table.setProduction(stmt, id, third));
    ASSERT_EQ(table.getConflicts().size(), 2u);
    EXPECT_NE(table.getConflicts().front().toString().find("LL(1) conflict"), std::string::npos);

    const auto [type, production] = table.getEntry(stmt, id);
    ASSERT_TRUE(production.has_value());
    EXPECT_EQ(*production, first);
}

TEST(ParseTableTest, DefaultConstructedTableRequiresExplicitStartSymbolAndValidatesKeys) {
    ParseTable empty_table;
    EXPECT_FALSE(empty_table.hasStartSymbol());
    EXPECT_THROW((void)empty_table.getStartSymbol(), std::logic_error);

    const Symbol expr = Symbol::nonTerminal("E");
    const Symbol id = Symbol::terminal("id");
    empty_table.setSynch(expr, id);
    EXPECT_FALSE(empty_table.hasStartSymbol());

    empty_table.setStartSymbol(expr);
    EXPECT_TRUE(empty_table.hasStartSymbol());
    EXPECT_EQ(empty_table.getStartSymbol(), expr);

    const Grammar empty_grammar;
    EXPECT_THROW((void)ParseTable(empty_grammar), std::logic_error);
}

TEST(ParseTableTest, FormatsTableAndRejectsInvalidKeysOrProductions) {
    const Symbol expr = Symbol::nonTerminal("E");
    const Symbol other = Symbol::nonTerminal("T");
    const Symbol id = Symbol::terminal("id");
    ParseTable table(expr, {expr}, {id});

    table.setProduction(expr, id, Production(expr, {id}));
    table.setSynch(expr, Symbol::endOfInput());

    const std::string rendered = table.toString();
    EXPECT_NE(rendered.find("E -> 'id'"), std::string::npos);
    EXPECT_NE(rendered.find("synch"), std::string::npos);

    EXPECT_THROW(
        (void)table.setProduction(expr, Symbol::epsilon(), Production(expr, {})),
        std::invalid_argument);
    EXPECT_THROW(
        (void)table.setProduction(expr, Symbol::terminal("$"), Production(expr, {})),
        std::invalid_argument);
    EXPECT_THROW(
        (void)table.setProduction(expr, Symbol("EOF", SymbolType::EndOfInput), Production(expr, {})),
        std::invalid_argument);
    EXPECT_THROW(
        (void)table.setProduction(Symbol::nonTerminal("$"), id, Production(Symbol::nonTerminal("$"), {})),
        std::invalid_argument);
    EXPECT_THROW(
        (void)table.setProduction(expr, id, Production(other, {id})),
        std::invalid_argument);
    EXPECT_THROW(
        table.setSynch(id, id),
        std::invalid_argument);
    EXPECT_THROW(
        (void)table.getEntry(id, expr),
        std::invalid_argument);
    EXPECT_THROW(
        (void)ParseTable(id, {expr}, {id}),
        std::invalid_argument);
    EXPECT_THROW(
        (void)ParseTable(expr, {expr}, {Symbol::terminal("$")}),
        std::invalid_argument);
}
