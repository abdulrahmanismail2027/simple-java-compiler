#include <gtest/gtest.h>
#include "io/RuleParser.h"
#include <fstream>
#include <string>
#include <stdexcept>
#include <filesystem>

#include "automata/DFA.h"
#include "automata/LexerNFAFactory.h"
#include "regex/RegexPreprocessor.h"

static std::string createTempFile(const std::string& filename, const std::string& content) {
    const auto path = std::filesystem::temp_directory_path() / filename;
    std::ofstream out(path);
    out << content;
    return path.string();
}

TEST(RuleParserTest, ParseKeywords) {
    const std::string file = createTempFile("test_keywords.txt", "{ boolean int float }\n");
    RuleParser parser(file);
    const ParsedRules rules = parser.parse();

    ASSERT_EQ(rules.keywords.size(), 3u);
    EXPECT_EQ(rules.keywords[0], "boolean");
    EXPECT_EQ(rules.keywords[1], "int");
    EXPECT_EQ(rules.keywords[2], "float");

    std::filesystem::remove(file);
}

TEST(RuleParserTest, ParsePunctuations) {
    const std::string file = createTempFile("test_punc.txt", "[ ; , \\( \\) { } ]\n");
    RuleParser parser(file);
    const ParsedRules rules = parser.parse();

    ASSERT_GE(rules.punctuations.size(), 6u);
    EXPECT_EQ(rules.punctuations[0], ";");
    EXPECT_EQ(rules.punctuations[2], "\\(");
    EXPECT_EQ(rules.punctuations[3], "\\)");

    std::filesystem::remove(file);
}

TEST(RuleParserTest, ParseRegularDefinitions) {
    const std::string file = createTempFile("test_defs.txt", "digit = 0-9\nletter = a-z\n");
    RuleParser parser(file);
    const ParsedRules rules = parser.parse();

    EXPECT_EQ(rules.regular_definitions.at("digit"), "0-9");
    EXPECT_EQ(rules.regular_definitions.at("letter"), "a-z");

    std::filesystem::remove(file);
}

TEST(RuleParserTest, ParseRegularExpressions) {
    const std::string file = createTempFile("test_expr.txt", "assign: =\nrelop: <=\n");
    RuleParser parser(file);
    const ParsedRules rules = parser.parse();

    ASSERT_EQ(rules.regular_expressions.size(), 2u);
    EXPECT_EQ(rules.regular_expressions[0].first, "assign");
    EXPECT_EQ(rules.regular_expressions[0].second, "=");
    EXPECT_EQ(rules.regular_expressions[1].first, "relop");
    EXPECT_EQ(rules.regular_expressions[1].second, "<=");

    std::filesystem::remove(file);
}

TEST(RuleParserTest, ExpandsDefinitionAfterLiteralInNumberExponent) {
    const std::string file = createTempFile(
        "test_num_exponent_boundary.txt",
        "digit = 0-9\n"
        "digits = digit+\n"
        "num: digit+ | digit+ . digits ( \\L | E digits)\n");
    const ParsedRules rules = RuleParser(file).parse();
    std::filesystem::remove(file);

    ASSERT_EQ(rules.regular_expressions.size(), 1u);
    const std::string expanded = RegexPreprocessor(rules).expand(
        rules.regular_expressions.front().second);
    EXPECT_EQ(expanded.find("Edigits"), std::string::npos);
    EXPECT_NE(expanded.find("E("), std::string::npos);

    const DFA dfa = DFA::fromNFA(LexerNFAFactory::build(rules));
    int state = dfa.getStartState();
    for (const char symbol : std::string("12.34E5")) {
        state = dfa.getTable().getNextState(state, symbol);
        ASSERT_NE(state, -1);
    }

    const auto accept = dfa.getAcceptStates().find(state);
    ASSERT_NE(accept, dfa.getAcceptStates().end());
    EXPECT_EQ(accept->second.token_class, "num");
}

TEST(RuleParserTest, ThrowsOnTrailingBackslash) {
    const std::string file = createTempFile("test_trailing_backslash.txt", "relop: \\\n");
    RuleParser parser(file);

    EXPECT_THROW((void)parser.parse(), std::runtime_error);

    std::filesystem::remove(file);
}

TEST(RuleParserTest, ExpandsSpacedRangesAndDefinitionBoundaries) {
    const std::string file = createTempFile(
        "test_spaced_range_and_def.txt",
        "digit = 0 - 9\n"
        "exp = E digit+\n"
        "num: 0 - 9+ | digit+ exp\n");
    const ParsedRules rules = RuleParser(file).parse();
    std::filesystem::remove(file);

    const DFA dfa = DFA::fromNFA(LexerNFAFactory::build(rules));
    EXPECT_TRUE(dfa.accepts("42"));
    EXPECT_TRUE(dfa.accepts("7E12"));
    EXPECT_FALSE(dfa.accepts("7E"));
}

TEST(RuleParserTest, ThrowsOnMissingFile) {
    RuleParser parser("non_existent_file_12345.txt");
    EXPECT_THROW((void)parser.parse(), std::runtime_error);
}

TEST(RuleParserTest, ThrowsOnMissingOperator) {
    const std::string file = createTempFile("test_missing_op.txt", "digit 0-9\n");
    RuleParser parser(file);

    EXPECT_THROW((void)parser.parse(), std::runtime_error);

    std::filesystem::remove(file);
}

TEST(RuleParserTest, ThrowsOnMissingLHS) {
    const std::string file = createTempFile("test_missing_lhs.txt", "= 0-9\n");
    RuleParser parser(file);

    EXPECT_THROW((void)parser.parse(), std::runtime_error);

    std::filesystem::remove(file);
}

TEST(RuleParserTest, ThrowsOnMissingRHS) {
    const std::string file = createTempFile("test_missing_rhs.txt", "empty_def =\n");
    RuleParser parser(file);

    EXPECT_THROW((void)parser.parse(), std::runtime_error);

    std::filesystem::remove(file);
}

TEST(RuleParserTest, ThrowsOnMalformedPunctuation) {
    const std::string file = createTempFile("test_bad_punc.txt", "[ ; , \\( \n");
    RuleParser parser(file);

    EXPECT_THROW((void)parser.parse(), std::runtime_error);

    std::filesystem::remove(file);
}

TEST(RuleParserTest, ThrowsOnMissingClosingBracket) {
    const std::string file = createTempFile("test_missing_bracket.txt", "{ boolean int float \n");
    RuleParser parser(file);

    EXPECT_THROW((void)parser.parse(), std::runtime_error);

    std::filesystem::remove(file);
}
