#include <gtest/gtest.h>

#include "grammar/Grammar.h"
#include "grammar/GrammarTransformer.h"
#include "grammar/ParseTable.h"
#include "grammar/Production.h"
#include "grammar/Symbol.h"
#include "io/CFGParser.h"

#include <cstddef>
#include <filesystem>
#include <iostream>
#include <map>
#include <set>
#include <span>
#include <string>
#include <vector>

namespace {

using SymbolSetMap = std::map<Symbol, std::set<Symbol>>;

std::set<Symbol> firstOfSequence(
    const std::span<const Symbol> sequence,
    const SymbolSetMap& first_sets
) {
    std::set<Symbol> result;
    if (sequence.empty()) {
        result.insert(Symbol::epsilon());
        return result;
    }

    bool all_nullable = true;
    for (const Symbol& sym : sequence) {
        if (sym.isTerminal()) {
            result.insert(sym);
            all_nullable = false;
            break;
        }
        if (sym.isEpsilon()) {
            continue;
        }

        bool sym_nullable = false;
        if (const auto it = first_sets.find(sym); it != first_sets.end()) {
            for (const Symbol& f : it->second) {
                if (f.isEpsilon()) {
                    sym_nullable = true;
                } else {
                    result.insert(f);
                }
            }
        }
        if (!sym_nullable) {
            all_nullable = false;
            break;
        }
    }

    if (all_nullable) {
        result.insert(Symbol::epsilon());
    }
    return result;
}

SymbolSetMap computeFirstSets(const Grammar& grammar) {
    SymbolSetMap first_sets;
    for (const Symbol& nt : grammar.getNonTerminals()) {
        first_sets[nt];
    }

    bool changed = true;
    while (changed) {
        changed = false;
        for (const Production& prod : grammar.getAllProductions()) {
            const std::set<Symbol> rhs_first = firstOfSequence(prod.rhs, first_sets);
            auto& target = first_sets[prod.lhs];
            for (const Symbol& sym : rhs_first) {
                if (target.insert(sym).second) {
                    changed = true;
                }
            }
        }
    }
    return first_sets;
}

SymbolSetMap computeFollowSets(const Grammar& grammar, const SymbolSetMap& first_sets) {
    SymbolSetMap follow_sets;
    for (const Symbol& nt : grammar.getNonTerminals()) {
        follow_sets[nt];
    }
    if (grammar.hasStartSymbol()) {
        follow_sets[grammar.getStartSymbol()].insert(Symbol::endOfInput());
    }

    bool changed = true;
    while (changed) {
        changed = false;
        for (const Production& prod : grammar.getAllProductions()) {
            const auto& rhs = prod.rhs;
            for (std::size_t i = 0; i < rhs.size(); ++i) {
                if (!rhs[i].isNonTerminal()) {
                    continue;
                }

                const std::span<const Symbol> suffix(rhs.data() + i + 1, rhs.size() - (i + 1));
                const std::set<Symbol> suffix_first = firstOfSequence(suffix, first_sets);
                auto& target = follow_sets[rhs[i]];

                bool suffix_nullable = false;
                for (const Symbol& sym : suffix_first) {
                    if (sym.isEpsilon()) {
                        suffix_nullable = true;
                    } else if (target.insert(sym).second) {
                        changed = true;
                    }
                }

                if (suffix_nullable) {
                    for (const Symbol& lhs_follow : follow_sets[prod.lhs]) {
                        if (target.insert(lhs_follow).second) {
                            changed = true;
                        }
                    }
                }
            }
        }
    }
    return follow_sets;
}

ParseTable buildLL1ParseTable(const Grammar& grammar) {
    ParseTable table(grammar);
    const SymbolSetMap first_sets = computeFirstSets(grammar);
    const SymbolSetMap follow_sets = computeFollowSets(grammar, first_sets);

    for (const Production& prod : grammar.getAllProductions()) {
        const std::set<Symbol> rhs_first = firstOfSequence(prod.rhs, first_sets);
        bool has_epsilon = false;
        for (const Symbol& sym : rhs_first) {
            if (sym.isEpsilon()) {
                has_epsilon = true;
            } else {
                (void)table.setProduction(prod.lhs, sym, prod);
            }
        }

        if (has_epsilon) {
            if (const auto follow_it = follow_sets.find(prod.lhs); follow_it != follow_sets.end()) {
                for (const Symbol& follow_sym : follow_it->second) {
                    (void)table.setProduction(prod.lhs, follow_sym, prod);
                }
            }
        }
    }

    return table;
}

std::filesystem::path exampleGrammarPath() {
    return std::filesystem::path(__FILE__)
        .parent_path()
        .parent_path()
        .parent_path() / "examples" / "java_cfg.txt";
}

void logTransformedCase(
    const std::string& label,
    const Grammar& input,
    const Grammar& output
) {
    std::cout << "=== " << label << " ===\n"
              << "-- Input --\n" << formatGrammar(input)
              << "-- Transformed --\n" << formatGrammar(output) << '\n';
}

}

TEST(GrammarTransformerTest, EliminatesImmediateLeftRecursionInTerm) {
    const Grammar input = CFGParser::parseString(
        "# TERM = TERM 'mulop' FACTOR | FACTOR\n");
    const Grammar transformed = transformGrammar(input);
    logTransformedCase("TERM", input, transformed);

    const std::string expected =
        "# TERM = FACTOR TERM'\n"
        "# TERM' = 'mulop' FACTOR TERM' | \\L\n";
    EXPECT_EQ(formatGrammar(transformed), expected);
    EXPECT_EQ(transformed.getStartSymbol(), Symbol::nonTerminal("TERM"));
    EXPECT_EQ(
        transformed.getProductionsFor(Symbol::nonTerminal("TERM")),
        (std::vector{Production(
            Symbol::nonTerminal("TERM"),
            {Symbol::nonTerminal("FACTOR"), Symbol::nonTerminal("TERM'")})}));
    EXPECT_EQ(
        transformed.getProductionsFor(Symbol::nonTerminal("TERM'")),
        (std::vector{
            Production(
                Symbol::nonTerminal("TERM'"),
                {Symbol::terminal("mulop"),
                 Symbol::nonTerminal("FACTOR"),
                 Symbol::nonTerminal("TERM'")}),
            Production(Symbol::nonTerminal("TERM'"), {})}));
}

TEST(GrammarTransformerTest, EliminatesLeftRecursionInSimpleExpression) {
    const Grammar input = CFGParser::parseString(
        "# SIMPLE_EXPRESSION = TERM | SIGN TERM | SIMPLE_EXPRESSION 'addop' TERM\n");
    const Grammar transformed = transformGrammar(input);
    logTransformedCase("SIMPLE_EXPRESSION", input, transformed);

    const std::string expected =
        "# SIMPLE_EXPRESSION = TERM SIMPLE_EXPRESSION' | SIGN TERM SIMPLE_EXPRESSION'\n"
        "# SIMPLE_EXPRESSION' = 'addop' TERM SIMPLE_EXPRESSION' | \\L\n";
    EXPECT_EQ(formatGrammar(transformed), expected);
    EXPECT_EQ(transformed.getStartSymbol(), Symbol::nonTerminal("SIMPLE_EXPRESSION"));
}

TEST(GrammarTransformerTest, EliminatesLeftRecursionInStatementList) {
    const Grammar input = CFGParser::parseString(
        "# STATEMENT_LIST = STATEMENT_LIST STATEMENT | STATEMENT\n");
    const Grammar transformed = transformGrammar(input);
    logTransformedCase("STATEMENT_LIST", input, transformed);

    const std::string expected =
        "# STATEMENT_LIST = STATEMENT STATEMENT_LIST'\n"
        "# STATEMENT_LIST' = STATEMENT STATEMENT_LIST' | \\L\n";
    EXPECT_EQ(formatGrammar(transformed), expected);
    EXPECT_EQ(transformed.getStartSymbol(), Symbol::nonTerminal("STATEMENT_LIST"));
}

TEST(GrammarTransformerTest, EliminatesIndirectLeftRecursion) {
    const Grammar input = CFGParser::parseString(
        "# A = B 'a' | 'b'\n"
        "# B = A 'c' | 'd'\n");
    const Grammar transformed = transformGrammar(input);
    logTransformedCase("Indirect Left Recursion", input, transformed);

    const std::string expected =
        "# A = B 'a' | 'b'\n"
        "# B = 'b' 'c' B' | 'd' B'\n"
        "# B' = 'a' 'c' B' | \\L\n";
    EXPECT_EQ(formatGrammar(transformed), expected);
    EXPECT_EQ(transformed.getStartSymbol(), Symbol::nonTerminal("A"));
}

TEST(GrammarTransformerTest, LeftFactorsLongestCommonPrefix) {
    const Grammar input = CFGParser::parseString(
        "# S = 'a' 'b' 'c' | 'a' 'b' 'd' | 'e'\n");
    const Grammar transformed = transformGrammar(input);
    logTransformedCase("Left Factoring", input, transformed);

    const std::string expected =
        "# S = 'a' 'b' S' | 'e'\n"
        "# S' = 'c' | 'd'\n";
    EXPECT_EQ(formatGrammar(transformed), expected);
    EXPECT_EQ(transformed.getStartSymbol(), Symbol::nonTerminal("S"));
    EXPECT_FALSE(buildLL1ParseTable(transformed).hasConflicts());
}

TEST(GrammarTransformerTest, LeftFactorsExpression) {
    const Grammar input = CFGParser::parseString(
        "# EXPRESSION = SIMPLE_EXPRESSION | SIMPLE_EXPRESSION 'relop' SIMPLE_EXPRESSION\n");
    const Grammar transformed = transformGrammar(input);
    logTransformedCase("EXPRESSION", input, transformed);

    const std::string expected =
        "# EXPRESSION = SIMPLE_EXPRESSION EXPRESSION'\n"
        "# EXPRESSION' = \\L | 'relop' SIMPLE_EXPRESSION\n";
    EXPECT_EQ(formatGrammar(transformed), expected);
    EXPECT_EQ(transformed.getStartSymbol(), Symbol::nonTerminal("EXPRESSION"));
}

TEST(GrammarTransformerTest, FullRepoJavaGrammarBecomesLL1WithoutConflicts) {
    const Grammar raw = CFGParser(exampleGrammarPath().string()).parse();
    const ParseTable raw_table = buildLL1ParseTable(raw);
    EXPECT_TRUE(raw_table.hasConflicts());

    const Grammar transformed = transformGrammar(raw);
    logTransformedCase("Full Java Grammar (examples/java_cfg.txt)", raw, transformed);

    const std::string expected =
        "# METHOD_BODY = STATEMENT_LIST\n"
        "# STATEMENT_LIST = STATEMENT STATEMENT_LIST'\n"
        "# STATEMENT = DECLARATION | IF | WHILE | ASSIGNMENT\n"
        "# DECLARATION = PRIMITIVE_TYPE 'id' ';'\n"
        "# IF = 'if' '(' EXPRESSION ')' '{' STATEMENT '}' 'else' '{' STATEMENT '}'\n"
        "# WHILE = 'while' '(' EXPRESSION ')' '{' STATEMENT '}'\n"
        "# ASSIGNMENT = 'id' 'assign' EXPRESSION ';'\n"
        "# PRIMITIVE_TYPE = 'int' | 'float'\n"
        "# EXPRESSION = SIMPLE_EXPRESSION EXPRESSION'\n"
        "# SIMPLE_EXPRESSION = TERM SIMPLE_EXPRESSION' | SIGN TERM SIMPLE_EXPRESSION'\n"
        "# TERM = FACTOR TERM'\n"
        "# SIGN = 'addop'\n"
        "# FACTOR = 'id' | 'num' | '(' EXPRESSION ')'\n"
        "# STATEMENT_LIST' = STATEMENT STATEMENT_LIST' | \\L\n"
        "# SIMPLE_EXPRESSION' = 'addop' TERM SIMPLE_EXPRESSION' | \\L\n"
        "# TERM' = 'mulop' FACTOR TERM' | \\L\n"
        "# EXPRESSION' = \\L | 'relop' SIMPLE_EXPRESSION\n";

    EXPECT_EQ(formatGrammar(transformed), expected);
    EXPECT_EQ(transformed.getStartSymbol(), Symbol::nonTerminal("METHOD_BODY"));
    EXPECT_TRUE(transformed.getUndefinedNonTerminals().empty());

    const ParseTable transformed_table = buildLL1ParseTable(transformed);
    EXPECT_FALSE(transformed_table.hasConflicts())
        << "Unexpected conflicts:\n"
        << (transformed_table.hasConflicts() ? transformed_table.getConflicts().front().toString() : "");
    std::cout << "Full Java Grammar LL(1) conflicts after transform: "
              << transformed_table.getConflicts().size() << "\n\n";
}

TEST(GrammarTransformerTest, FullPdfPage3JavaGrammarBecomesLL1WithoutConflicts) {
    const Grammar raw = CFGParser::parseString(
        "# METHOD_BODY = STATEMENT_LIST\n"
        "# STATEMENT_LIST = STATEMENT | STATEMENT_LIST STATEMENT\n"
        "# STATEMENT = DECLARATION\n"
        "            | IF\n"
        "            | WHILE\n"
        "            | ASSIGNMENT\n"
        "# DECLARATION = PRIMITIVE_TYPE 'id' ';'\n"
        "# PRIMITIVE_TYPE = 'int' | 'float'\n"
        "# IF = 'if' '(' EXPRESSION ')' '{' STATEMENT '}' 'else' '{' STATEMENT '}'\n"
        "# WHILE = 'while' '(' EXPRESSION ')' '{' STATEMENT '}'\n"
        "# ASSIGNMENT = 'id' '=' EXPRESSION ';'\n"
        "# EXPRESSION = SIMPLE_EXPRESSION\n"
        "             | SIMPLE_EXPRESSION 'relop' SIMPLE_EXPRESSION\n"
        "# SIMPLE_EXPRESSION = TERM | SIGN TERM | SIMPLE_EXPRESSION 'addop' TERM\n"
        "# TERM = FACTOR | TERM 'mulop' FACTOR\n"
        "# FACTOR = 'id' | 'num' | '(' EXPRESSION ')'\n"
        "# SIGN = '+' | '-'\n");

    const ParseTable raw_table = buildLL1ParseTable(raw);
    EXPECT_TRUE(raw_table.hasConflicts());

    const Grammar transformed = transformGrammar(raw);
    logTransformedCase("PDF Page 3 Java Grammar", raw, transformed);

    EXPECT_EQ(transformed.getStartSymbol(), Symbol::nonTerminal("METHOD_BODY"));
    EXPECT_TRUE(transformed.getUndefinedNonTerminals().empty());

    const ParseTable transformed_table = buildLL1ParseTable(transformed);
    EXPECT_FALSE(transformed_table.hasConflicts());
    std::cout << "PDF Page 3 Java Grammar LL(1) conflicts after transform: "
              << transformed_table.getConflicts().size() << "\n\n";
}

TEST(GrammarTransformerTest, HandlesMultipleRecursiveAndNonRecursiveAlternatives) {
    const Grammar input = CFGParser::parseString(
        "# E = E '+' T | E '-' T | T | '0'\n"
        "# T = 'num'\n");
    const Grammar transformed = transformGrammar(input);

    const std::string expected =
        "# E = T E' | '0' E'\n"
        "# T = 'num'\n"
        "# E' = '+' T E' | '-' T E' | \\L\n";
    EXPECT_EQ(formatGrammar(transformed), expected);
    EXPECT_FALSE(buildLL1ParseTable(transformed).hasConflicts());
}

TEST(GrammarTransformerTest, HandlesNonTerminalWithNoNonRecursiveAlternative) {
    const Grammar only_recursive = CFGParser::parseString(
        "# A = A 'a' | A 'b'\n");
    const Grammar transformed_only = transformGrammar(only_recursive);
    EXPECT_EQ(transformed_only.getStartSymbol(), Symbol::nonTerminal("A"));
    EXPECT_TRUE(transformed_only.getProductionsFor(Symbol::nonTerminal("A")).empty());
    EXPECT_EQ(formatGrammar(transformed_only), "");

    const Grammar mixed = CFGParser::parseString(
        "# S = 'x' | A\n"
        "# A = A 'a'\n");
    const Grammar transformed_mixed = transformGrammar(mixed);
    EXPECT_TRUE(transformed_mixed.getProductionsFor(Symbol::nonTerminal("A")).empty());
    EXPECT_EQ(formatGrammar(transformed_mixed), "# S = 'x' | A\n");
}

TEST(GrammarTransformerTest, AvoidsPrimeNameCollisions) {
    Grammar input;
    const Symbol a = Symbol::nonTerminal("A");
    const Symbol a_prime = Symbol::nonTerminal("A'");
    const Symbol a_double_prime = Symbol::nonTerminal("A''");
    const Symbol x = Symbol::terminal("x");
    const Symbol y = Symbol::terminal("y");
    const Symbol z = Symbol::terminal("z");

    input.addProduction(Production(a, {a, x}));
    input.addProduction(Production(a, {a_prime}));
    input.addProduction(Production(a, {a_double_prime}));
    input.addProduction(Production(a, {y}));
    input.addProduction(Production(a_prime, {z}));
    input.addProduction(Production(a_double_prime, {y}));

    const Grammar transformed = transformGrammar(input);
    EXPECT_TRUE(transformed.hasNonTerminal(Symbol::nonTerminal("A'''")));
    EXPECT_EQ(
        transformed.getProductionsFor(a_prime),
        std::vector{Production(a_prime, {z})});
    EXPECT_EQ(
        transformed.getProductionsFor(a_double_prime),
        std::vector{Production(a_double_prime, {y})});
    EXPECT_EQ(
        transformed.getProductionsFor(a),
        (std::vector{
            Production(a, {a_prime, Symbol::nonTerminal("A'''")}),
            Production(a, {a_double_prime, Symbol::nonTerminal("A'''")}),
            Production(a, {y, Symbol::nonTerminal("A'''")})}));
}

TEST(GrammarTransformerTest, RemovesUnreachableNonTerminalsCreatedBySubstitution) {
    Grammar input;
    const Symbol s = Symbol::nonTerminal("S");
    const Symbol a = Symbol::nonTerminal("A");
    const Symbol b = Symbol::nonTerminal("B");
    const Symbol x = Symbol::terminal("x");
    const Symbol y = Symbol::terminal("y");

    input.setStartSymbol(s);
    input.addProduction(Production(a, {x}));
    input.addProduction(Production(b, {a, y}));
    input.addProduction(Production(s, {b}));
    const Grammar transformed = transformGrammar(input);

    const std::string expected =
        "# S = B\n"
        "# B = 'x' 'y'\n";
    EXPECT_EQ(formatGrammar(transformed), expected);
    EXPECT_FALSE(transformed.hasNonTerminal(a));
}

TEST(GrammarTransformerTest, KeepsAndTransformsRulesUnreachableInTheInput) {
    // Y is never used from S, but it is part of the grammar the user wrote, so its left
    // recursion must still be eliminated rather than the rule being dropped.
    const Grammar input = CFGParser::parseString(
        "# S = 'a' S | 'b' X\n"
        "# X = Z 'c' | Z 'd'\n"
        "# Y = Y 'e' | 'f'\n"
        "# Z = 'q'\n");
    const Grammar transformed = transformGrammar(input);

    const std::string expected =
        "# S = 'a' S | 'b' X\n"
        "# X = Z X'\n"
        "# Z = 'q'\n"
        "# Y = 'f' Y'\n"
        "# Y' = 'e' Y' | \\L\n"
        "# X' = 'c' | 'd'\n";
    EXPECT_EQ(formatGrammar(transformed), expected);
}

TEST(GrammarTransformerTest, RunsLeftRecursionEliminationBeforeLeftFactoring) {
    const Grammar input = CFGParser::parseString(
        "# A = A 'c' | 'a' 'b' | 'a' 'd'\n");
    const Grammar transformed = transformGrammar(input);

    const std::string expected =
        "# A = 'a' A''\n"
        "# A' = 'c' A' | \\L\n"
        "# A'' = 'b' A' | 'd' A'\n";
    EXPECT_EQ(formatGrammar(transformed), expected);
    EXPECT_FALSE(buildLL1ParseTable(transformed).hasConflicts());
}

TEST(GrammarTransformerTest, PerformsMultiLevelIterativeLeftFactoring) {
    const Grammar input = CFGParser::parseString(
        "# S = 'a' 'b' 'c' | 'a' 'b' 'd' | 'a' 'e'\n");
    const Grammar transformed = transformGrammar(input);

    const std::string expected =
        "# S = 'a' S'\n"
        "# S' = 'b' S'' | 'e'\n"
        "# S'' = 'c' | 'd'\n";
    EXPECT_EQ(formatGrammar(transformed), expected);
    EXPECT_FALSE(buildLL1ParseTable(transformed).hasConflicts());
}

TEST(GrammarTransformerTest, HandlesNullableLeadingNonTerminalAndEpsilonAndSelfCycles) {
    const Grammar nullable_indirect = CFGParser::parseString(
        "# S = B | A\n"
        "# B = \\L | 'b'\n"
        "# A = B B A 'a' | 'c'\n");
    const Grammar transformed_nullable = transformGrammar(nullable_indirect);
    EXPECT_EQ(
        formatGrammar(transformed_nullable),
        "# S = B | A\n"
        "# B = \\L | 'b'\n"
        "# A = 'b' A'' | 'c' A'\n"
        "# A' = 'a' A' | \\L\n"
        "# A'' = A 'a' A' | B A 'a' A'\n");

    const Grammar eps_and_cycle = CFGParser::parseString(
        "# A = A | A 'a' | \\L | \\L\n");
    const Grammar transformed_eps = transformGrammar(eps_and_cycle);
    EXPECT_EQ(
        formatGrammar(transformed_eps),
        "# A = A'\n"
        "# A' = 'a' A' | \\L\n");
    EXPECT_FALSE(buildLL1ParseTable(transformed_eps).hasConflicts());
}

TEST(GrammarTransformerTest, IsDeterministicAndHandlesEmptyGrammar) {
    const Grammar empty;
    const Grammar empty_transformed = transformGrammar(empty);
    EXPECT_FALSE(empty_transformed.hasStartSymbol());
    EXPECT_EQ(formatGrammar(empty_transformed), "");

    const Grammar raw = CFGParser(exampleGrammarPath().string()).parse();
    const std::string first_run = formatGrammar(transformGrammar(raw));
    const std::string second_run = formatGrammar(transformGrammar(raw));
    EXPECT_EQ(first_run, second_run);
}

TEST(GrammarTransformerTest, EliminatesIndirectLeftRecursionWhenNullableAjExposesEarlierAk) {
    const Grammar input = CFGParser::parseString(
        "# S = K | J | I\n"
        "# K = I 'a' | 'k'\n"
        "# J = \\L | 'j'\n"
        "# I = J K 'b' | 'i'\n");
    const Grammar transformed = transformGrammar(input);

    const std::string expected =
        "# S = K | J | I\n"
        "# K = I 'a' | 'k'\n"
        "# J = \\L | 'j'\n"
        "# I = 'k' 'b' I' | 'j' K 'b' I' | 'i' I'\n"
        "# I' = 'a' 'b' I' | \\L\n";
    EXPECT_EQ(formatGrammar(transformed), expected);

    for (const Production& prod : transformed.getProductionsFor(Symbol::nonTerminal("I"))) {
        ASSERT_FALSE(prod.rhs.empty());
        EXPECT_NE(prod.rhs.front(), Symbol::nonTerminal("K"));
        EXPECT_NE(prod.rhs.front(), Symbol::nonTerminal("J"));
        EXPECT_NE(prod.rhs.front(), Symbol::nonTerminal("I"));
    }
}

TEST(GrammarTransformerTest, TerminatesOnGrowingHiddenLeftRecursionCycle) {
    const Grammar input = CFGParser::parseString(
        "# S = A | B | C\n"
        "# A = B A 'x' | 'a'\n"
        "# B = \\L | 'b'\n"
        "# C = A 'c'\n");
    const Grammar transformed = transformGrammar(input);

    const std::string expected =
        "# S = A | B | C\n"
        "# A = 'b' A 'x' A' | 'a' A'\n"
        "# B = \\L | 'b'\n"
        "# C = 'b' A 'x' A' 'c' | 'a' A' 'c'\n"
        "# A' = 'x' A' | \\L\n";
    EXPECT_EQ(formatGrammar(transformed), expected);
}

TEST(GrammarTransformerTest, EliminatesHiddenLeftRecursionWhenNullableNonTerminalAppearsAfterRecursiveRule) {
    const Grammar single_nullable = CFGParser::parseString(
        "# A = B A 'a' | 'c'\n"
        "# B = \\L\n");
    const Grammar transformed_single = transformGrammar(single_nullable);

    const std::string expected_single =
        "# A = 'c' A'\n"
        "# A' = 'a' A' | \\L\n";
    EXPECT_EQ(formatGrammar(transformed_single), expected_single);
    EXPECT_FALSE(buildLL1ParseTable(transformed_single).hasConflicts());

    const Grammar multi_nullable = CFGParser::parseString(
        "# A = B C A 'a' | 'x'\n"
        "# B = \\L | 'b'\n"
        "# C = \\L | 'c'\n");
    const Grammar transformed_multi = transformGrammar(multi_nullable);

    const Symbol a = Symbol::nonTerminal("A");
    const Symbol b = Symbol::nonTerminal("B");
    const Symbol c = Symbol::nonTerminal("C");
    for (const Production& prod : transformed_multi.getProductionsFor(a)) {
        ASSERT_FALSE(prod.rhs.empty());
        EXPECT_NE(prod.rhs.front(), a);
        EXPECT_NE(prod.rhs.front(), b);
        EXPECT_NE(prod.rhs.front(), c);
    }
}
