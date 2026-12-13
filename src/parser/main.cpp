#include "grammar/ParseTable.h"
#include "grammar/Production.h"
#include "grammar/Symbol.h"
#include "lexer/Lexer.h"
#include "parser/PredictiveParser.h"

#include <exception>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

// Temporary LL(1) parse table for examples/java_cfg.txt until the
// GrammarTransformer + FirstFollow + ParseTableBuilder stages are merged.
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

    const std::vector<Symbol> non_terminals{
        METHOD_BODY, STATEMENT_LIST, STATEMENT_LIST_P, STATEMENT, DECLARATION,
        PRIMITIVE_TYPE, IF, WHILE, ASSIGNMENT, EXPRESSION, EXPRESSION_P,
        SIMPLE_EXPRESSION, SIMPLE_EXPRESSION_P, TERM, TERM_P, FACTOR, SIGN};
    const std::vector<Symbol> terminals{
        t_int, t_float, t_if, t_else, t_while, t_id, t_num, t_assign,
        t_relop, t_addop, t_mulop, t_semi, t_lparen, t_rparen, t_lbrace, t_rbrace};

    ParseTable table(METHOD_BODY, non_terminals, terminals);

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

}  // namespace

int main(const int argc, char* argv[]) {
    const std::string source_path =
        argc > 1 ? argv[1] : "examples/test_program.java";
    const std::string rules_path =
        argc > 2 ? argv[2] : "examples/lexical_rules.txt";
    const std::string derivation_path =
        argc > 3 ? argv[3] : "output/derivation.txt";

    try {
        std::ifstream source_file(source_path, std::ios::binary);
        if (!source_file) {
            std::cerr << "Could not open source file: " << source_path << '\n';
            return 1;
        }

        const DFA minimized_dfa = Lexer::buildDFAFromRulesFile(rules_path);
        Lexer lexer(minimized_dfa, source_file, &std::cerr);

        const ParseTable table = buildJavaSubsetParseTable();
        const PredictiveParser parser(table);
        const ParseResult result = parser.drive(lexer, &std::cerr);

        result.writeDerivationToFile(derivation_path);

        if (result.accepted) {
            std::cout << "Parsing succeeded with no syntax errors.\n";
        } else {
            std::cout << "Parsing completed with " << result.errors.size()
                      << " syntax error(s).\n";
        }
        std::cout << "Leftmost derivation written to: " << derivation_path << '\n';
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
