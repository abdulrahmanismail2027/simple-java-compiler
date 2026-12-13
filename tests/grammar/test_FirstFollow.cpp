#include <gtest/gtest.h>

#include "grammar/FirstFollow.h"
#include "grammar/Grammar.h"
#include "grammar/Production.h"
#include "grammar/Symbol.h"
#include "io/CFGParser.h"

#include <initializer_list>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

Symbol nt(const std::string& name) {
    return Symbol::nonTerminal(name);
}

/// Builds a set from names, mapping "$" to end-of-input and "\\L" to epsilon.
SymbolSet setOf(const std::initializer_list<std::string> names) {
    SymbolSet result;
    for (const std::string& name : names) {
        if (name == "$") {
            result.insert(Symbol::endOfInput());
        } else if (name == "\\L") {
            result.insert(Symbol::epsilon());
        } else {
            result.insert(Symbol::terminal(name));
        }
    }
    return result;
}

// Lecture 7, slides 31 and 33.
Grammar expressionGrammar() {
    return CFGParser::parseString(R"(
# E = T E2
# E2 = '+' T E2 | \L
# T = F T2
# T2 = '*' F T2 | \L
# F = '(' E ')' | 'id'
)");
}

}

TEST(FirstFollowTest, ComputesFirstSetsOfLectureExpressionGrammar) {
    const FirstFollow sets(expressionGrammar());

    EXPECT_EQ(sets.first(nt("E")), setOf({"(", "id"}));
    EXPECT_EQ(sets.first(nt("E2")), setOf({"+", "\\L"}));
    EXPECT_EQ(sets.first(nt("T")), setOf({"(", "id"}));
    EXPECT_EQ(sets.first(nt("T2")), setOf({"*", "\\L"}));
    EXPECT_EQ(sets.first(nt("F")), setOf({"(", "id"}));
}

TEST(FirstFollowTest, ComputesFollowSetsOfLectureExpressionGrammar) {
    const FirstFollow sets(expressionGrammar());

    EXPECT_EQ(sets.follow(nt("E")), setOf({"$", ")"}));
    EXPECT_EQ(sets.follow(nt("E2")), setOf({"$", ")"}));
    EXPECT_EQ(sets.follow(nt("T")), setOf({"+", "$", ")"}));
    EXPECT_EQ(sets.follow(nt("T2")), setOf({"+", "$", ")"}));
    EXPECT_EQ(sets.follow(nt("F")), setOf({"+", "*", "$", ")"}));
}

TEST(FirstFollowTest, ComputesFirstOfSequencesThroughNullableSymbols) {
    const FirstFollow sets(CFGParser::parseString(R"(
# S = A B 'c'
# A = 'a' | \L
# B = 'b' | \L
)"));

    EXPECT_EQ(sets.first(nt("S")), setOf({"a", "b", "c"}));
    EXPECT_EQ(sets.follow(nt("A")), setOf({"b", "c"}));
    EXPECT_EQ(sets.follow(nt("B")), setOf({"c"}));

    EXPECT_EQ(sets.firstOf(std::vector<Symbol>{}), setOf({"\\L"}));
    EXPECT_EQ(sets.firstOf(std::vector{Symbol::epsilon()}), setOf({"\\L"}));
    EXPECT_EQ(sets.firstOf(std::vector{nt("A"), nt("B")}), setOf({"a", "b", "\\L"}));
    EXPECT_EQ(sets.firstOf(std::vector{Symbol::terminal("x"), nt("A")}), setOf({"x"}));
}

TEST(FirstFollowTest, TerminatesOnDirectAndIndirectLeftRecursion) {
    const FirstFollow direct(CFGParser::parseString("# L = L 'x' | \\L"));
    EXPECT_EQ(direct.first(nt("L")), setOf({"x", "\\L"}));
    EXPECT_EQ(direct.follow(nt("L")), setOf({"$", "x"}));

    // Lecture 6, slide 21.
    const FirstFollow indirect(CFGParser::parseString(R"(
# S = A 'a' | 'b'
# A = A 'c' | S 'd' | 'f'
)"));
    EXPECT_EQ(indirect.first(nt("S")), setOf({"b", "f"}));
    EXPECT_EQ(indirect.first(nt("A")), setOf({"b", "f"}));
    EXPECT_EQ(indirect.follow(nt("S")), setOf({"$", "d"}));
    EXPECT_EQ(indirect.follow(nt("A")), setOf({"a", "c"}));
}

TEST(FirstFollowTest, RejectsIncompleteGrammarsAndUnknownSymbols) {
    EXPECT_THROW((void)FirstFollow(Grammar{}), std::logic_error);

    try {
        (void)FirstFollow(CFGParser::parseString("# S = MISSING 'a'"));
        FAIL() << "Expected std::invalid_argument";
    } catch (const std::invalid_argument& error) {
        EXPECT_NE(std::string(error.what()).find("'MISSING'"), std::string::npos);
    }

    const FirstFollow sets(expressionGrammar());
    EXPECT_THROW((void)sets.first(nt("X")), std::invalid_argument);
    EXPECT_THROW((void)sets.follow(nt("X")), std::invalid_argument);
    EXPECT_THROW((void)sets.firstOf(std::vector{nt("X")}), std::invalid_argument);
}

TEST(FirstFollowTest, FormatsSets) {
    const FirstFollow sets(CFGParser::parseString("# S = 'a' | \\L"));
    EXPECT_EQ(sets.toString(), "FIRST(S) = { \\L, a }\n\nFOLLOW(S) = { $ }\n");
}
