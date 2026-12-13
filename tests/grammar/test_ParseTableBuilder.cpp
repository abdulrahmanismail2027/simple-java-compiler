#include <gtest/gtest.h>

#include "grammar/FirstFollow.h"
#include "grammar/Grammar.h"
#include "grammar/GrammarTransformer.h"
#include "grammar/ParseTable.h"
#include "grammar/ParseTableBuilder.h"
#include "grammar/Production.h"
#include "grammar/Symbol.h"
#include "io/CFGParser.h"

#include <cstddef>
#include <string>
#include <string_view>

namespace {

// Same grammar as examples/java_cfg.txt.
constexpr std::string_view kJavaGrammar = R"(
# METHOD_BODY = STATEMENT_LIST
# STATEMENT_LIST = STATEMENT | STATEMENT_LIST STATEMENT
# STATEMENT = DECLARATION | IF | WHILE | ASSIGNMENT
# DECLARATION = PRIMITIVE_TYPE 'id' ';'
# PRIMITIVE_TYPE = 'int' | 'float'
# IF = 'if' '(' EXPRESSION ')' '{' STATEMENT '}' 'else' '{' STATEMENT '}'
# WHILE = 'while' '(' EXPRESSION ')' '{' STATEMENT '}'
# ASSIGNMENT = 'id' 'assign' EXPRESSION ';'
# EXPRESSION = SIMPLE_EXPRESSION | SIMPLE_EXPRESSION 'relop' SIMPLE_EXPRESSION
# SIMPLE_EXPRESSION = TERM | SIGN TERM | SIMPLE_EXPRESSION 'addop' TERM
# TERM = FACTOR | TERM 'mulop' FACTOR
# FACTOR = 'id' | 'num' | '(' EXPRESSION ')'
# SIGN = 'addop'
)";

ParseTable buildFrom(const std::string_view cfg) {
    const Grammar grammar = CFGParser::parseString(cfg);
    return buildParseTable(grammar, FirstFollow(grammar));
}

/// Returns the text of M[row, column]; "$" selects the end-of-input column.
std::string cell(const ParseTable& table, const std::string& row, const std::string& column) {
    const Symbol terminal = column == "$" ? Symbol::endOfInput() : Symbol::terminal(column);
    return table.getEntry(Symbol::nonTerminal(row), terminal).toString();
}

struct CellCounts {
    std::size_t productions = 0;
    std::size_t synchs = 0;
};

CellCounts countCells(const ParseTable& table) {
    CellCounts counts;
    for (const Symbol& row : table.getNonTerminals()) {
        for (const Symbol& column : table.getTerminals()) {
            const TableEntry entry = table.getEntry(row, column);
            counts.productions += entry.isProduction() ? 1 : 0;
            counts.synchs += entry.isSynch() ? 1 : 0;
        }
    }
    return counts;
}

}

// Lecture 7, slide 26.
TEST(ParseTableBuilderTest, BuildsLectureExpressionTable) {
    const ParseTable table = buildFrom(R"(
# E = T E2
# E2 = '+' T E2 | \L
# T = F T2
# T2 = '*' F T2 | \L
# F = '(' E ')' | 'id'
)");

    EXPECT_FALSE(table.hasConflicts());
    EXPECT_EQ(cell(table, "E", "id"), "E -> T E2");
    EXPECT_EQ(cell(table, "E", "("), "E -> T E2");
    EXPECT_EQ(cell(table, "E2", "+"), "E2 -> '+' T E2");
    EXPECT_EQ(cell(table, "E2", ")"), "E2 -> \\L");
    EXPECT_EQ(cell(table, "E2", "$"), "E2 -> \\L");
    EXPECT_EQ(cell(table, "T2", "+"), "T2 -> \\L");
    EXPECT_EQ(cell(table, "T2", "*"), "T2 -> '*' F T2");
    EXPECT_EQ(cell(table, "F", "("), "F -> '(' E ')'");
    EXPECT_EQ(cell(table, "F", "*"), "synch");
    EXPECT_EQ(cell(table, "E", "+"), "");
    EXPECT_EQ(countCells(table).productions, 13u);
}

// Lecture 7, slide 45.
TEST(ParseTableBuilderTest, MarksSynchEntriesFromFollowSets) {
    const ParseTable table = buildFrom(R"(
# S = A 'b' S | 'e' | \L
# A = 'a' | 'c' A 'd'
)");

    EXPECT_FALSE(table.hasConflicts());
    EXPECT_EQ(cell(table, "S", "a"), "S -> A 'b' S");
    EXPECT_EQ(cell(table, "S", "c"), "S -> A 'b' S");
    EXPECT_EQ(cell(table, "S", "e"), "S -> 'e'");
    EXPECT_EQ(cell(table, "S", "$"), "S -> \\L");
    EXPECT_EQ(cell(table, "S", "b"), "");
    EXPECT_EQ(cell(table, "S", "d"), "");
    EXPECT_EQ(cell(table, "A", "a"), "A -> 'a'");
    EXPECT_EQ(cell(table, "A", "c"), "A -> 'c' A 'd'");
    EXPECT_EQ(cell(table, "A", "b"), "synch");
    EXPECT_EQ(cell(table, "A", "d"), "synch");
    EXPECT_EQ(cell(table, "A", "e"), "");
    EXPECT_EQ(cell(table, "A", "$"), "");
}

// Lecture 7, slide 38.
TEST(ParseTableBuilderTest, ReportsDanglingElseConflict) {
    const ParseTable table = buildFrom(R"(
# S = 'i' C 't' S E | 'a'
# E = 'e' S | \L
# C = 'b'
)");

    ASSERT_EQ(table.getConflicts().size(), 1u);
    const TableConflict& conflict = table.getConflicts().front();
    EXPECT_EQ(conflict.non_terminal, Symbol::nonTerminal("E"));
    EXPECT_EQ(conflict.terminal, Symbol::terminal("e"));
}

TEST(ParseTableBuilderTest, ReportsAllConflictsOfUntransformedJavaGrammar) {
    const ParseTable table = buildFrom(kJavaGrammar);

    EXPECT_EQ(table.getConflicts().size(), 16u);
}

TEST(ParseTableBuilderTest, BuildsConflictFreeTableForLL1JavaGrammar) {
    const ParseTable table = buildFrom(R"(
# METHOD_BODY = STATEMENT_LIST
# STATEMENT_LIST = STATEMENT STATEMENT_LIST2
# STATEMENT_LIST2 = STATEMENT STATEMENT_LIST2 | \L
# STATEMENT = DECLARATION | IF | WHILE | ASSIGNMENT
# DECLARATION = PRIMITIVE_TYPE 'id' ';'
# PRIMITIVE_TYPE = 'int' | 'float'
# IF = 'if' '(' EXPRESSION ')' '{' STATEMENT '}' 'else' '{' STATEMENT '}'
# WHILE = 'while' '(' EXPRESSION ')' '{' STATEMENT '}'
# ASSIGNMENT = 'id' 'assign' EXPRESSION ';'
# EXPRESSION = SIMPLE_EXPRESSION EXPRESSION2
# EXPRESSION2 = \L | 'relop' SIMPLE_EXPRESSION
# SIMPLE_EXPRESSION = TERM SIMPLE_EXPRESSION2 | SIGN TERM SIMPLE_EXPRESSION2
# SIMPLE_EXPRESSION2 = 'addop' TERM SIMPLE_EXPRESSION2 | \L
# TERM = FACTOR TERM2
# TERM2 = 'mulop' FACTOR TERM2 | \L
# FACTOR = 'id' | 'num' | '(' EXPRESSION ')'
# SIGN = 'addop'
)");

    EXPECT_FALSE(table.hasConflicts());
    EXPECT_EQ(table.getNonTerminals().size(), 17u);

    const auto [productions, synchs] = countCells(table);
    EXPECT_EQ(productions, 55u);
    EXPECT_EQ(synchs, 45u);

    EXPECT_EQ(cell(table, "STATEMENT_LIST2", "$"), "STATEMENT_LIST2 -> \\L");
    EXPECT_EQ(cell(table, "STATEMENT", "}"), "synch");
    EXPECT_EQ(cell(table, "EXPRESSION", ";"), "synch");
    EXPECT_EQ(cell(table, "TERM2", "addop"), "TERM2 -> \\L");
    EXPECT_EQ(cell(table, "TERM2", "id"), "");
}

TEST(ParseTableBuilderTest, TransformedJavaGrammarIsLL1) {
    const Grammar grammar = transformGrammar(CFGParser::parseString(kJavaGrammar));
    const ParseTable table = buildParseTable(grammar, FirstFollow(grammar));

    EXPECT_FALSE(table.hasConflicts());
    EXPECT_EQ(table.getNonTerminals().size(), 17u);

    const auto [productions, synchs] = countCells(table);
    EXPECT_EQ(productions, 55u);
    EXPECT_EQ(synchs, 45u);

    EXPECT_EQ(cell(table, "STATEMENT_LIST'", "$"), "STATEMENT_LIST' -> \\L");
    EXPECT_EQ(cell(table, "EXPRESSION'", "relop"), "EXPRESSION' -> 'relop' SIMPLE_EXPRESSION");
    EXPECT_EQ(cell(table, "STATEMENT", "}"), "synch");
}
