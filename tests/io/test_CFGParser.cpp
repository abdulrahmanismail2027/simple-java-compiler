#include <gtest/gtest.h>

#include "grammar/Grammar.h"
#include "grammar/GrammarTransformer.h"
#include "grammar/Symbol.h"
#include "io/CFGParser.h"

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace {

struct ScopedTempFile {
    std::filesystem::path path;

    ScopedTempFile(const std::string& filename, const std::string& content)
        : path(std::filesystem::temp_directory_path() / filename) {
        std::ofstream out(path, std::ios::binary);
        out << content;
    }

    ~ScopedTempFile() {
        std::error_code ec;
        std::filesystem::remove(path, ec);
    }
};

}

TEST(CFGParserTest, ParsesPhase2AlignedJavaGrammarWithMultilineRules) {
    const std::string cfg_content =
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
        "# ASSIGNMENT = 'id' 'assign' EXPRESSION ';'\n"
        "# EXPRESSION = SIMPLE_EXPRESSION\n"
        "             | SIMPLE_EXPRESSION 'relop' SIMPLE_EXPRESSION\n"
        "# SIMPLE_EXPRESSION = TERM | SIGN TERM | SIMPLE_EXPRESSION 'addop' TERM\n"
        "# TERM = FACTOR | TERM 'mulop' FACTOR\n"
        "# FACTOR = 'id' | 'num' | '(' EXPRESSION ')'\n"
        "# SIGN = 'addop'\n";

    const Grammar grammar = CFGParser::parseString(cfg_content);

    EXPECT_EQ(grammar.getStartSymbol(), Symbol::nonTerminal("METHOD_BODY"));
    EXPECT_EQ(grammar.getNonTerminals().size(), 13u);
    EXPECT_TRUE(grammar.getUndefinedNonTerminals().empty());
    EXPECT_EQ(grammar.getProductionsFor(Symbol::nonTerminal("STATEMENT")).size(), 4u);
    EXPECT_EQ(grammar.getProductionsFor(Symbol::nonTerminal("SIMPLE_EXPRESSION")).size(), 3u);
    EXPECT_EQ(grammar.getProductionsFor(Symbol::nonTerminal("FACTOR")).size(), 3u);
    EXPECT_TRUE(grammar.hasTerminal(Symbol::terminal("assign")));
    EXPECT_TRUE(grammar.hasTerminal(Symbol::terminal("addop")));
    EXPECT_TRUE(grammar.hasTerminal(Symbol::terminal("while")));
    EXPECT_TRUE(grammar.hasTerminal(Symbol::terminal(";")));
}

TEST(CFGParserTest, ParsesEpsilonEscapesAdjacentTokensCrlfAndRepeatedLhs) {
    const ScopedTempFile temp(
        "test_cfg_edge_cases.txt",
        "# A = 'a' A | \\L\r\n"
        "# A = '('B')' | 'a''b'\r\n"
        "\r\n"
        "# B = '\\|' | '\\'' | '\\\\'\r\n");

    const Grammar grammar = CFGParser(temp.path.string()).parse();

    const auto& a_prods = grammar.getProductionsFor(Symbol::nonTerminal("A"));
    ASSERT_EQ(a_prods.size(), 4u);
    EXPECT_FALSE(a_prods[0].isEpsilon());
    EXPECT_TRUE(a_prods[1].isEpsilon());
    EXPECT_EQ(
        a_prods[2].rhs,
        (std::vector{Symbol::terminal("("), Symbol::nonTerminal("B"), Symbol::terminal(")")}));
    EXPECT_EQ(a_prods[3].rhs, (std::vector{Symbol::terminal("a"), Symbol::terminal("b")}));

    const auto& b_prods = grammar.getProductionsFor(Symbol::nonTerminal("B"));
    ASSERT_EQ(b_prods.size(), 3u);
    EXPECT_EQ(b_prods[0].rhs.front(), Symbol::terminal("|"));
    EXPECT_EQ(b_prods[1].rhs.front(), Symbol::terminal("'"));
    EXPECT_EQ(b_prods[2].rhs.front(), Symbol::terminal("\\"));
}

TEST(CFGParserTest, ParsesStandaloneEpsilonWithoutSpacesAroundBar) {
    const Grammar grammar = CFGParser::parseString("# A = \\L|'a'\n");

    const auto& prods = grammar.getProductionsFor(Symbol::nonTerminal("A"));
    ASSERT_EQ(prods.size(), 2u);
    EXPECT_TRUE(prods[0].isEpsilon());
    EXPECT_EQ(prods[1].rhs, std::vector{Symbol::terminal("a")});
}

TEST(CFGParserTest, RejectsMalformedInputsAndSyntaxBugs) {
    EXPECT_THROW((void)CFGParser("non_existent_cfg_12345.txt").parse(), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("   \n\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("A = 'a'\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# A = 'a'\nB = 'b'\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# A = 'a' # B = 'b'\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# A: = 'a'\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# $ = 'a'\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# A 'a'\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# = 'a'\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# 'A' = 'a'\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# A =\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# A = | 'a'\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# A = 'a' |\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# A = 'a' | | 'b'\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# A = 'unterminated\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# A = ''\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# A = '\\\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# A = \\\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# A = \\\\L\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# A = \\L 'a'\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# A = A\\L\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# A = \\LA\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# A = '$'\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# A = $\n"), std::runtime_error);
    EXPECT_THROW((void)CFGParser::parseString("# A'B = 'a'\n"), std::runtime_error);
}

TEST(CFGParserTest, ParsesPrimedNonTerminalsAndRoundTripsTransformedGrammar) {
    const Grammar grammar = CFGParser::parseString(
        "# E = T E'\n"
        "# E' = '+' T E' | \\L\n"
        "# T = 'id' T''\n"
        "# T'' = '*' 'id' T''|\\L\n"
        "# F = E' 'a'\n");

    EXPECT_TRUE(grammar.hasNonTerminal(Symbol::nonTerminal("E'")));
    EXPECT_TRUE(grammar.hasNonTerminal(Symbol::nonTerminal("T''")));
    EXPECT_TRUE(grammar.getUndefinedNonTerminals().empty());

    const auto& f_prods = grammar.getProductionsFor(Symbol::nonTerminal("F"));
    ASSERT_EQ(f_prods.size(), 1u);
    EXPECT_EQ(
        f_prods[0].rhs,
        (std::vector{Symbol::nonTerminal("E'"), Symbol::terminal("a")}));

    const std::filesystem::path java_cfg =
        std::filesystem::path(__FILE__).parent_path().parent_path().parent_path() /
        "examples" / "java_cfg.txt";
    const Grammar transformed = transformGrammar(CFGParser(java_cfg.string()).parse());
    const std::string formatted = formatGrammar(transformed);
    const Grammar reparsed = CFGParser::parseString(formatted);
    EXPECT_EQ(reparsed.getStartSymbol(), transformed.getStartSymbol());
    EXPECT_EQ(reparsed.getNonTerminals().size(), transformed.getNonTerminals().size());
    EXPECT_TRUE(reparsed.getUndefinedNonTerminals().empty());
    for (const Symbol& nt : transformed.getNonTerminals()) {
        EXPECT_EQ(reparsed.getProductionsFor(nt), transformed.getProductionsFor(nt));
    }
}

TEST(CFGParserTest, ParsesQuotedOperatorsAdjacentToNonTerminals) {
    const Symbol s = Symbol::nonTerminal("S");
    const Symbol t = Symbol::nonTerminal("T");
    for (const std::string op : {"=", "#", "+", "=="}) {
        const Grammar grammar = CFGParser::parseString(
            "# S = T'" + op + "'T\n"
            "# T = 'a'\n");
        EXPECT_EQ(
            grammar.getProductionsFor(s),
            (std::vector{Production(s, {t, Symbol::terminal(op), t})}));
    }
}

TEST(CFGParserTest, AcceptsColonEqualsRulesAndCurlyQuotes) {
    const std::string expected = "# S = A 'x' | A' '::='\n# A = 'a'\n# A' = 'b'\n";
    for (const std::string text : {
             "# S ::= A 'x'\n| A' '::='\n# A::='a'\n# A'::= 'b'\n",
             "S ::= A 'x'\n| A' '::='\nA::='a'\nA' ::= 'b'\n",
             "# S = A \xE2\x80\x98x\xE2\x80\x99\n| A' \xE2\x80\x98::=\xE2\x80\x98\n# A = 'a'\n# A' = 'b'\n"}) {
        EXPECT_EQ(formatGrammar(CFGParser::parseString(text)), expected);
    }
}

TEST(CFGParserTest, StripsUtf8BomOnFirstLine) {
    const Grammar grammar = CFGParser::parseString("\xEF\xBB\xBF# S = 'a'\n");
    EXPECT_EQ(grammar.getStartSymbol(), Symbol::nonTerminal("S"));
    EXPECT_EQ(
        grammar.getProductionsFor(Symbol::nonTerminal("S")),
        (std::vector{Production(Symbol::nonTerminal("S"), {Symbol::terminal("a")})}));
}
