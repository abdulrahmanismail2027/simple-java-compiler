#include <gtest/gtest.h>

#include "core/Token.h"
#include "grammar/FirstFollow.h"
#include "grammar/Grammar.h"
#include "grammar/GrammarTransformer.h"
#include "grammar/ParseTable.h"
#include "grammar/ParseTableBuilder.h"
#include "grammar/Production.h"
#include "grammar/Symbol.h"
#include "io/CFGParser.h"
#include "lexer/Lexer.h"
#include "parser/PredictiveParser.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

// Standard LL(1) expression grammar:
//   E  -> T E'
//   E' -> '+' T E' | \L
//   T  -> F T'
//   T' -> '*' F T' | \L
//   F  -> '(' E ')' | 'id'
ParseTable buildExpressionParseTable() {
    const Symbol E = Symbol::nonTerminal("E");
    const Symbol Ep = Symbol::nonTerminal("E'");
    const Symbol T = Symbol::nonTerminal("T");
    const Symbol Tp = Symbol::nonTerminal("T'");
    const Symbol F = Symbol::nonTerminal("F");

    const Symbol id = Symbol::terminal("id");
    const Symbol plus = Symbol::terminal("+");
    const Symbol star = Symbol::terminal("*");
    const Symbol lparen = Symbol::terminal("(");
    const Symbol rparen = Symbol::terminal(")");
    const Symbol eof = Symbol::endOfInput();

    ParseTable table(E, {E, Ep, T, Tp, F}, {id, plus, star, lparen, rparen});

    // E -> T E'
    table.setProduction(E, id, Production(E, {T, Ep}));
    table.setProduction(E, lparen, Production(E, {T, Ep}));
    table.setSynch(E, rparen);
    table.setSynch(E, eof);

    // E' -> + T E' | \L
    table.setProduction(Ep, plus, Production(Ep, {plus, T, Ep}));
    table.setProduction(Ep, rparen, Production(Ep, {Symbol::epsilon()}));
    table.setProduction(Ep, eof, Production(Ep, {Symbol::epsilon()}));

    // T -> F T'
    table.setProduction(T, id, Production(T, {F, Tp}));
    table.setProduction(T, lparen, Production(T, {F, Tp}));
    table.setSynch(T, plus);
    table.setSynch(T, rparen);
    table.setSynch(T, eof);

    // T' -> * F T' | \L
    table.setProduction(Tp, star, Production(Tp, {star, F, Tp}));
    table.setProduction(Tp, plus, Production(Tp, {Symbol::epsilon()}));
    table.setProduction(Tp, rparen, Production(Tp, {Symbol::epsilon()}));
    table.setProduction(Tp, eof, Production(Tp, {Symbol::epsilon()}));

    // F -> ( E ) | id
    table.setProduction(F, id, Production(F, {id}));
    table.setProduction(F, lparen, Production(F, {lparen, E, rparen}));
    table.setSynch(F, plus);
    table.setSynch(F, star);
    table.setSynch(F, rparen);
    table.setSynch(F, eof);

    return table;
}

// LL(1)-transformed parse table for examples/java_cfg.txt.
ParseTable buildJavaSubsetParseTable() {
    const Symbol METHOD_BODY = Symbol::nonTerminal("METHOD_BODY");
    const Symbol STATEMENT_LIST = Symbol::nonTerminal("STATEMENT_LIST");
    const Symbol STATEMENT_LIST_P = Symbol::nonTerminal("STATEMENT_LIST'");
    const Symbol STATEMENT = Symbol::nonTerminal("STATEMENT");
    const Symbol DECLARATION = Symbol::nonTerminal("DECLARATION");
    const Symbol PRIMITIVE_TYPE = Symbol::nonTerminal("PRIMITIVE_TYPE");
    const Symbol IF = Symbol::nonTerminal("IF");
    const Symbol WHILE = Symbol::nonTerminal("WHILE");
    const Symbol ASSIGNMENT = Symbol::nonTerminal("ASSIGNMENT");
    const Symbol EXPRESSION = Symbol::nonTerminal("EXPRESSION");
    const Symbol EXPRESSION_P = Symbol::nonTerminal("EXPRESSION'");
    const Symbol SIMPLE_EXPRESSION = Symbol::nonTerminal("SIMPLE_EXPRESSION");
    const Symbol SIMPLE_EXPRESSION_P = Symbol::nonTerminal("SIMPLE_EXPRESSION'");
    const Symbol TERM = Symbol::nonTerminal("TERM");
    const Symbol TERM_P = Symbol::nonTerminal("TERM'");
    const Symbol FACTOR = Symbol::nonTerminal("FACTOR");
    const Symbol SIGN = Symbol::nonTerminal("SIGN");

    const Symbol t_id = Symbol::terminal("id");
    const Symbol t_num = Symbol::terminal("num");
    const Symbol t_int = Symbol::terminal("int");
    const Symbol t_float = Symbol::terminal("float");
    const Symbol t_if = Symbol::terminal("if");
    const Symbol t_else = Symbol::terminal("else");
    const Symbol t_while = Symbol::terminal("while");
    const Symbol t_assign = Symbol::terminal("assign");
    const Symbol t_relop = Symbol::terminal("relop");
    const Symbol t_addop = Symbol::terminal("addop");
    const Symbol t_mulop = Symbol::terminal("mulop");
    const Symbol t_semi = Symbol::terminal(";");
    const Symbol t_lparen = Symbol::terminal("(");
    const Symbol t_rparen = Symbol::terminal(")");
    const Symbol t_lbrace = Symbol::terminal("{");
    const Symbol t_rbrace = Symbol::terminal("}");
    const Symbol t_eof = Symbol::endOfInput();

    ParseTable table(
        METHOD_BODY,
        {METHOD_BODY, STATEMENT_LIST, STATEMENT_LIST_P, STATEMENT, DECLARATION,
         PRIMITIVE_TYPE, IF, WHILE, ASSIGNMENT, EXPRESSION, EXPRESSION_P,
         SIMPLE_EXPRESSION, SIMPLE_EXPRESSION_P, TERM, TERM_P, FACTOR, SIGN},
        {t_int, t_float, t_if, t_else, t_while, t_id, t_num, t_assign,
         t_relop, t_addop, t_mulop, t_semi, t_lparen, t_rparen, t_lbrace, t_rbrace});

    const std::vector<Symbol> first_stmt{t_int, t_float, t_if, t_while, t_id};
    const std::vector<Symbol> follow_stmt{t_int, t_float, t_if, t_while, t_id, t_rbrace, t_eof};
    const std::vector<Symbol> first_expr{t_id, t_num, t_lparen, t_addop};
    const std::vector<Symbol> first_term{t_id, t_num, t_lparen};

    for (const Symbol& s : first_stmt) {
        table.setProduction(METHOD_BODY, s, Production(METHOD_BODY, {STATEMENT_LIST}));
        table.setProduction(STATEMENT_LIST, s, Production(STATEMENT_LIST, {STATEMENT, STATEMENT_LIST_P}));
        table.setProduction(STATEMENT_LIST_P, s, Production(STATEMENT_LIST_P, {STATEMENT, STATEMENT_LIST_P}));
    }
    table.setProduction(STATEMENT_LIST_P, t_eof, Production(STATEMENT_LIST_P, {Symbol::epsilon()}));
    table.setSynch(METHOD_BODY, t_eof);
    table.setSynch(STATEMENT_LIST, t_eof);

    table.setProduction(STATEMENT, t_int, Production(STATEMENT, {DECLARATION}));
    table.setProduction(STATEMENT, t_float, Production(STATEMENT, {DECLARATION}));
    table.setProduction(STATEMENT, t_if, Production(STATEMENT, {IF}));
    table.setProduction(STATEMENT, t_while, Production(STATEMENT, {WHILE}));
    table.setProduction(STATEMENT, t_id, Production(STATEMENT, {ASSIGNMENT}));
    for (const Symbol& s : follow_stmt) {
        table.setSynch(STATEMENT, s);
        table.setSynch(DECLARATION, s);
        table.setSynch(IF, s);
        table.setSynch(WHILE, s);
        table.setSynch(ASSIGNMENT, s);
    }

    table.setProduction(DECLARATION, t_int, Production(DECLARATION, {PRIMITIVE_TYPE, t_id, t_semi}));
    table.setProduction(DECLARATION, t_float, Production(DECLARATION, {PRIMITIVE_TYPE, t_id, t_semi}));

    table.setProduction(PRIMITIVE_TYPE, t_int, Production(PRIMITIVE_TYPE, {t_int}));
    table.setProduction(PRIMITIVE_TYPE, t_float, Production(PRIMITIVE_TYPE, {t_float}));
    table.setSynch(PRIMITIVE_TYPE, t_id);

    table.setProduction(
        IF, t_if,
        Production(IF, {t_if, t_lparen, EXPRESSION, t_rparen, t_lbrace, STATEMENT, t_rbrace, t_else, t_lbrace, STATEMENT, t_rbrace}));
    table.setProduction(
        WHILE, t_while,
        Production(WHILE, {t_while, t_lparen, EXPRESSION, t_rparen, t_lbrace, STATEMENT, t_rbrace}));
    table.setProduction(
        ASSIGNMENT, t_id,
        Production(ASSIGNMENT, {t_id, t_assign, EXPRESSION, t_semi}));

    for (const Symbol& s : first_expr) {
        table.setProduction(EXPRESSION, s, Production(EXPRESSION, {SIMPLE_EXPRESSION, EXPRESSION_P}));
    }
    table.setSynch(EXPRESSION, t_rparen);
    table.setSynch(EXPRESSION, t_semi);

    table.setProduction(EXPRESSION_P, t_relop, Production(EXPRESSION_P, {t_relop, SIMPLE_EXPRESSION}));
    table.setProduction(EXPRESSION_P, t_rparen, Production(EXPRESSION_P, {Symbol::epsilon()}));
    table.setProduction(EXPRESSION_P, t_semi, Production(EXPRESSION_P, {Symbol::epsilon()}));

    for (const Symbol& s : first_term) {
        table.setProduction(SIMPLE_EXPRESSION, s, Production(SIMPLE_EXPRESSION, {TERM, SIMPLE_EXPRESSION_P}));
    }
    table.setProduction(SIMPLE_EXPRESSION, t_addop, Production(SIMPLE_EXPRESSION, {SIGN, TERM, SIMPLE_EXPRESSION_P}));
    table.setSynch(SIMPLE_EXPRESSION, t_relop);
    table.setSynch(SIMPLE_EXPRESSION, t_rparen);
    table.setSynch(SIMPLE_EXPRESSION, t_semi);

    table.setProduction(SIMPLE_EXPRESSION_P, t_addop, Production(SIMPLE_EXPRESSION_P, {t_addop, TERM, SIMPLE_EXPRESSION_P}));
    table.setProduction(SIMPLE_EXPRESSION_P, t_relop, Production(SIMPLE_EXPRESSION_P, {Symbol::epsilon()}));
    table.setProduction(SIMPLE_EXPRESSION_P, t_rparen, Production(SIMPLE_EXPRESSION_P, {Symbol::epsilon()}));
    table.setProduction(SIMPLE_EXPRESSION_P, t_semi, Production(SIMPLE_EXPRESSION_P, {Symbol::epsilon()}));

    for (const Symbol& s : first_term) {
        table.setProduction(TERM, s, Production(TERM, {FACTOR, TERM_P}));
    }
    table.setSynch(TERM, t_addop);
    table.setSynch(TERM, t_relop);
    table.setSynch(TERM, t_rparen);
    table.setSynch(TERM, t_semi);

    table.setProduction(TERM_P, t_mulop, Production(TERM_P, {t_mulop, FACTOR, TERM_P}));
    table.setProduction(TERM_P, t_addop, Production(TERM_P, {Symbol::epsilon()}));
    table.setProduction(TERM_P, t_relop, Production(TERM_P, {Symbol::epsilon()}));
    table.setProduction(TERM_P, t_rparen, Production(TERM_P, {Symbol::epsilon()}));
    table.setProduction(TERM_P, t_semi, Production(TERM_P, {Symbol::epsilon()}));

    table.setProduction(FACTOR, t_id, Production(FACTOR, {t_id}));
    table.setProduction(FACTOR, t_num, Production(FACTOR, {t_num}));
    table.setProduction(FACTOR, t_lparen, Production(FACTOR, {t_lparen, EXPRESSION, t_rparen}));
    table.setSynch(FACTOR, t_mulop);
    table.setSynch(FACTOR, t_addop);
    table.setSynch(FACTOR, t_relop);
    table.setSynch(FACTOR, t_rparen);
    table.setSynch(FACTOR, t_semi);

    table.setProduction(SIGN, t_addop, Production(SIGN, {t_addop}));
    for (const Symbol& s : first_term) {
        table.setSynch(SIGN, s);
    }

    return table;
}

std::string findExampleFile(const std::string& relative_path) {
    for (const std::string& prefix : {"", "../", "../../"}) {
        const std::string candidate = prefix + relative_path;
        if (std::filesystem::exists(candidate)) {
            return candidate;
        }
    }
    return relative_path;
}

}  // namespace

TEST(PredictiveParserTest, ProducesExactLeftmostDerivationForValidExpression) {
    const ParseTable table = buildExpressionParseTable();
    const PredictiveParser parser(table);

    const std::vector<Token> tokens{
        Token("id", "x"),
        Token("+", "+"),
        Token("id", "y"),
        Token("*", "*"),
        Token("id", "z"),
    };

    const ParseResult result = parser.drive(tokens);

    EXPECT_TRUE(result.accepted);
    EXPECT_TRUE(result.errors.empty());

    const std::vector<std::string> expected_derivation{
        "E",
        "T E'",
        "F T' E'",
        "id T' E'",
        "id E'",
        "id + T E'",
        "id + F T' E'",
        "id + id T' E'",
        "id + id * F T' E'",
        "id + id * id T' E'",
        "id + id * id E'",
        "id + id * id",
    };
    EXPECT_EQ(result.derivation, expected_derivation);
}

TEST(PredictiveParserTest, HandlesStartSymbolDerivingEpsilon) {
    const Symbol S = Symbol::nonTerminal("S");
    ParseTable table(S, {S}, {Symbol::terminal("a")});
    table.setProduction(S, Symbol::endOfInput(), Production(S, {Symbol::epsilon()}));

    const PredictiveParser parser(table);
    const ParseResult result = parser.drive(std::vector<Token>{});

    EXPECT_TRUE(result.accepted);
    EXPECT_TRUE(result.errors.empty());
    EXPECT_EQ(result.derivation, (std::vector<std::string>{"S", "\\L"}));
}

TEST(PredictiveParserTest, RecoversFromTerminalMismatchByInsertingMissingTerminal) {
    const ParseTable table = buildExpressionParseTable();
    const PredictiveParser parser(table);

    // Missing closing ')' in "( id"
    const std::vector<Token> tokens{
        Token("(", "("),
        Token("id", "a"),
    };

    std::ostringstream err_stream;
    const ParseResult result = parser.drive(tokens, &err_stream);

    EXPECT_FALSE(result.accepted);
    ASSERT_EQ(result.errors.size(), 1u);
    EXPECT_NE(result.errors.front().message.find("missing ')'"), std::string::npos);
    EXPECT_NE(err_stream.str().find("missing ')'"), std::string::npos);
    EXPECT_EQ(result.derivation.back(), "( id )");
}

TEST(PredictiveParserTest, RecoversFromEmptyTableEntryByDiscardingIllegalToken) {
    const ParseTable table = buildExpressionParseTable();
    const PredictiveParser parser(table);

    // Leading illegal '+' before "id": Table[E, '+'] is empty -> discard '+' and parse "id".
    const std::vector<Token> tokens{
        Token("+", "+"),
        Token("id", "x"),
    };

    const ParseResult result = parser.drive(tokens);

    EXPECT_FALSE(result.accepted);
    ASSERT_EQ(result.errors.size(), 1u);
    EXPECT_NE(result.errors.front().message.find("illegal '+'"), std::string::npos);
    EXPECT_NE(result.errors.front().message.find("discarded"), std::string::npos);
    EXPECT_EQ(result.derivation.back(), "id");
}

TEST(PredictiveParserTest, RecoversFromSynchEntryByPoppingNonTerminal) {
    const ParseTable table = buildExpressionParseTable();
    const PredictiveParser parser(table);

    // "id + )": after matching '+', top is T and lookahead is ')'.
    // Table[T, ')'] is synch -> pop T without consuming ')'.
    const std::vector<Token> tokens{
        Token("id", "x"),
        Token("+", "+"),
        Token(")", ")"),
    };

    const ParseResult result = parser.drive(tokens);

    EXPECT_FALSE(result.accepted);
    ASSERT_GE(result.errors.size(), 1u);
    EXPECT_NE(result.errors.front().message.find("synch"), std::string::npos);
    EXPECT_NE(result.errors.front().message.find("popping T"), std::string::npos);
}

TEST(PredictiveParserTest, TerminatesWithoutInfiniteLoopAtUnexpectedEOF) {
    const Symbol S = Symbol::nonTerminal("S");
    const Symbol a = Symbol::terminal("a");
    // Table[S, $] is intentionally left empty (Error) to test the EOF infinite-loop guard.
    ParseTable table(S, {S}, {a});
    table.setProduction(S, a, Production(S, {a}));

    const PredictiveParser parser(table);
    const ParseResult result = parser.drive(std::vector<Token>{});

    EXPECT_FALSE(result.accepted);
    ASSERT_EQ(result.errors.size(), 1u);
    EXPECT_NE(result.errors.front().message.find("unexpected end of input '$'"), std::string::npos);
}

TEST(PredictiveParserTest, RejectsNonLL1TableWithConflicts) {
    const Symbol S = Symbol::nonTerminal("S");
    const Symbol a = Symbol::terminal("a");
    ParseTable table(S, {S}, {a});
    EXPECT_TRUE(table.setProduction(S, a, Production(S, {a})));
    EXPECT_FALSE(table.setProduction(S, a, Production(S, {Symbol::epsilon()})));

    const PredictiveParser parser(table);
    std::ostringstream err_stream;
    const ParseResult result = parser.drive(std::vector<Token>{Token("a", "a")}, &err_stream);

    EXPECT_FALSE(result.accepted);
    ASSERT_EQ(result.errors.size(), 1u);
    EXPECT_NE(result.errors.front().message.find("not LL(1)"), std::string::npos);
    EXPECT_NE(err_stream.str().find("not LL(1)"), std::string::npos);
}

TEST(PredictiveParserTest, ThrowsWhenParseTableHasNoStartSymbol) {
    const ParseTable empty_table;
    const PredictiveParser parser(empty_table);
    EXPECT_THROW((void)parser.drive(std::vector<Token>{}), std::logic_error);
}

TEST(PredictiveParserTest, IntegratesWithPhase1LexerOnValidJavaSubsetProgram) {
    const std::string rules_path = findExampleFile("examples/lexical_rules.txt");
    ASSERT_TRUE(std::filesystem::exists(rules_path)) << "Missing rules file: " << rules_path;

    const DFA dfa = Lexer::buildDFAFromRulesFile(rules_path);
    const ParseTable table = buildJavaSubsetParseTable();
    const PredictiveParser parser(table);

    std::istringstream source(R"(
        int x;
        x = 5;
        if (x > 2)
        {
            x = 0;
        }
        else
        {
            x = x + 1;
        }
        while (x != 10)
        {
            x = x * 2;
        }
    )");

    Lexer lexer(dfa, source);
    const ParseResult result = parser.drive(lexer);

    EXPECT_TRUE(result.accepted) << (result.errors.empty() ? "" : result.errors.front().message);
    EXPECT_TRUE(result.errors.empty());
    ASSERT_FALSE(result.derivation.empty());
    EXPECT_EQ(result.derivation.front(), "METHOD_BODY");
    EXPECT_EQ(
        result.derivation.back(),
        "int id ; id assign num ; if ( id relop num ) { id assign num ; } else { id assign id addop num ; } while ( id relop num ) { id assign id mulop num ; }");
    EXPECT_TRUE(lexer.getSymbolTable().lookup("x"));
}

TEST(PredictiveParserTest, IntegratesWithPhase1LexerAndRecoversOnSyntaxErrors) {
    const std::string rules_path = findExampleFile("examples/lexical_rules.txt");
    ASSERT_TRUE(std::filesystem::exists(rules_path)) << "Missing rules file: " << rules_path;

    const DFA dfa = Lexer::buildDFAFromRulesFile(rules_path);
    const ParseTable table = buildJavaSubsetParseTable();
    const PredictiveParser parser(table);

    // Contains missing semicolon on line 1, plus valid while statement on lines 2-5.
    std::istringstream source(
        "int pass\n"
        "while (pass != 10)\n"
        "{\n"
        "    pass = pass + 1;\n"
        "}\n");

    Lexer lexer(dfa, source);
    const ParseResult result = parser.drive(lexer);

    EXPECT_FALSE(result.accepted);
    ASSERT_EQ(result.errors.size(), 1u);
    EXPECT_EQ(result.errors.front().line, 2u);
    EXPECT_NE(result.errors.front().message.find("missing ';'"), std::string::npos);
    EXPECT_EQ(
        result.derivation.back(),
        "int id ; while ( id relop num ) { id assign id addop num ; }");
}

TEST(PredictiveParserTest, WritesLeftmostDerivationToFile) {
    const ParseTable table = buildExpressionParseTable();
    const PredictiveParser parser(table);

    const ParseResult result = parser.drive(std::vector<Token>{Token("id", "x")});
    ASSERT_TRUE(result.accepted);

    const std::filesystem::path temp_file =
        std::filesystem::temp_directory_path() / "predictive_parser_test_derivation.txt";
    result.writeDerivationToFile(temp_file.string());

    std::ifstream in(temp_file);
    ASSERT_TRUE(in.is_open());
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) {
        lines.push_back(line);
    }
    in.close();
    std::filesystem::remove(temp_file);

    EXPECT_EQ(lines, result.derivation);
}

TEST(PredictiveParserTest, EndToEndPipelineFromCFGFileAndLexicalRules) {
    const std::string cfg_path = findExampleFile("examples/java_cfg.txt");
    const std::string rules_path = findExampleFile("examples/lexical_rules.txt");
    ASSERT_TRUE(std::filesystem::exists(cfg_path)) << "Missing CFG file: " << cfg_path;
    ASSERT_TRUE(std::filesystem::exists(rules_path)) << "Missing rules file: " << rules_path;

    const Grammar raw_grammar = CFGParser(cfg_path).parse();
    const Grammar ll1_grammar = transformGrammar(raw_grammar);
    const FirstFollow sets(ll1_grammar);
    const ParseTable table = buildParseTable(ll1_grammar, sets);
    ASSERT_FALSE(table.hasConflicts());

    const DFA dfa = Lexer::buildDFAFromRulesFile(rules_path);
    const PredictiveParser parser(table);

    std::istringstream valid_source(R"(
        int pass;
        pass = 0;
        while (pass != 10)
        {
            pass = pass + 1;
        }
    )");
    Lexer valid_lexer(dfa, valid_source);
    const ParseResult valid_result = parser.drive(valid_lexer);

    EXPECT_TRUE(valid_result.accepted);
    EXPECT_TRUE(valid_result.errors.empty());
    ASSERT_FALSE(valid_result.derivation.empty());
    EXPECT_EQ(valid_result.derivation.front(), "METHOD_BODY");
    EXPECT_EQ(
        valid_result.derivation.back(),
        "int id ; id assign num ; while ( id relop num ) { id assign id addop num ; }");
}

TEST(PredictiveParserTest, TracksLexicalErrorsInLexer) {
    const std::string rules_path = findExampleFile("examples/lexical_rules.txt");
    ASSERT_TRUE(std::filesystem::exists(rules_path)) << "Missing rules file: " << rules_path;

    const DFA dfa = Lexer::buildDFAFromRulesFile(rules_path);
    const ParseTable table = buildJavaSubsetParseTable();
    const PredictiveParser parser(table);

    std::istringstream source("int x@;\n");
    std::ostringstream lex_errors;
    Lexer lexer(dfa, source, &lex_errors);
    const ParseResult result = parser.drive(lexer);

    EXPECT_TRUE(result.accepted);
    EXPECT_TRUE(lexer.hasErrors());
    EXPECT_EQ(lexer.getErrorCount(), 1u);
    EXPECT_NE(lex_errors.str().find("unrecognized character '@'"), std::string::npos);
}

TEST(PredictiveParserTest, ReportsLastTokenLocationForErrorsAtEOF) {
    const std::string rules_path = findExampleFile("examples/lexical_rules.txt");
    ASSERT_TRUE(std::filesystem::exists(rules_path)) << "Missing rules file: " << rules_path;

    const DFA dfa = Lexer::buildDFAFromRulesFile(rules_path);
    const ParseTable table = buildJavaSubsetParseTable();
    const PredictiveParser parser(table);

    // Missing final ';' on line 2.
    std::istringstream source("int x;\nint y\n");
    Lexer lexer(dfa, source);
    const ParseResult result = parser.drive(lexer);

    EXPECT_FALSE(result.accepted);
    ASSERT_EQ(result.errors.size(), 1u);
    EXPECT_EQ(result.errors.front().line, 2u);
    EXPECT_EQ(result.errors.front().column, 6u);
    EXPECT_NE(result.errors.front().message.find("line 2, col 6"), std::string::npos);
    EXPECT_NE(result.errors.front().message.find("missing ';'"), std::string::npos);
}

TEST(PredictiveParserTest, StreamsDerivationDirectlyWithoutBufferingInMemory) {
    const ParseTable table = buildExpressionParseTable();
    const PredictiveParser parser(table);

    const std::vector<Token> tokens{
        Token("id", "a"),
        Token("+", "+"),
        Token("id", "b"),
    };

    std::ostringstream streamed;
    const ParseResult result = parser.drive(tokens, nullptr, &streamed);

    EXPECT_TRUE(result.accepted);
    EXPECT_TRUE(result.derivation.empty());
    EXPECT_GT(result.derivation_steps, 0u);

    std::istringstream lines_in(streamed.str());
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(lines_in, line)) {
        lines.push_back(line);
    }
    ASSERT_EQ(lines.size(), result.derivation_steps);
    EXPECT_EQ(lines.front(), "E");
    EXPECT_EQ(lines.back(), "id + id");
}

TEST(PredictiveParserTest, MarksEachRecoveryInTheStreamedDerivation) {
    const ParseTable table = buildExpressionParseTable();
    const PredictiveParser parser(table);

    // '(' 'id' with the closing ')' missing: the parser inserts it at end of input.
    std::ostringstream streamed;
    const ParseResult result =
        parser.drive(std::vector{Token("(", "("), Token("id", "x")}, nullptr, &streamed);
    ASSERT_EQ(result.errors.size(), 1u);

    std::istringstream lines_in(streamed.str());
    std::vector<std::string> lines;
    for (std::string line; std::getline(lines_in, line);) {
        lines.push_back(line);
    }
    ASSERT_EQ(lines.size(), result.derivation_steps + 1);
    const auto marker = std::ranges::find_if(
        lines, [](const std::string& line) { return line.starts_with("*** "); });
    ASSERT_NE(marker, lines.end());
    EXPECT_EQ(*marker, "*** " + result.errors.front().message);
    EXPECT_EQ(*(marker - 1), "( id ) T' E'");
    EXPECT_EQ(lines.back(), "( id )");
}

TEST(PredictiveParserTest, DoesNotTreatLiteralDollarTokenAsEndOfInput) {
    const ParseTable table = buildExpressionParseTable();
    const PredictiveParser parser(table);

    // A literal '$' token followed by trailing garbage must NOT be accepted as EOF.
    const std::vector<Token> tokens{
        Token("id", "x"),
        Token("$", "$"),
        Token(")", ")"),
    };

    const ParseResult result = parser.drive(tokens);

    EXPECT_FALSE(result.accepted);
    EXPECT_GE(result.errors.size(), 2u);
    EXPECT_NE(result.errors.front().message.find("illegal token '$'"), std::string::npos);
}

TEST(PredictiveParserTest, MatchesOperatorTerminalsNamedByLexeme) {
    const Grammar grammar = CFGParser::parseString(
        "# S = 'id' '=' E\n"
        "# E = SIGN 'num' | 'num' 'addop' 'num'\n"
        "# SIGN = '+' | '-'\n");
    const ParseTable table = buildParseTable(grammar, FirstFollow(grammar));
    const PredictiveParser parser(table);

    EXPECT_TRUE(parser.drive(std::vector{Token("id", "x"), Token("assign", "="), Token("addop", "-"), Token("num", "5")}).accepted);
    EXPECT_TRUE(parser.drive(
        std::vector{Token("id", "x"), Token("assign", "="), Token("num", "1"), Token("addop", "+"), Token("num", "5")}).accepted);
    // An identifier spelled like a token class must not match that class.
    EXPECT_FALSE(parser.drive(std::vector{Token("id", "x"), Token("assign", "="), Token("id", "num")}).accepted);
}
