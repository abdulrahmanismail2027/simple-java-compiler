#include "grammar/FirstFollow.h"
#include "grammar/Grammar.h"
#include "grammar/GrammarTransformer.h"
#include "grammar/ParseTable.h"
#include "grammar/ParseTableBuilder.h"
#include "io/CFGParser.h"
#include "lexer/Lexer.h"
#include "parser/PredictiveParser.h"

#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

void printUsage(const std::string_view program_name) {
    std::cout << "Usage: " << program_name
              << " [--transform] [--print-grammar] [--write-grammar <path>]\n"
                 "       [--input <source_file>] [--rules <lexical_rules_file>]\n"
                 "       [--output <derivation_file>] [<cfg_file>]\n";
}

void writeTextFile(const std::string& path, const std::string& content) {
    if (const std::filesystem::path output_path(path); output_path.has_parent_path()) {
        std::filesystem::create_directories(output_path.parent_path());
    }

    std::ofstream out(path, std::ios::binary);
    if (!out) {
        throw std::runtime_error("Could not open grammar output file at " + path);
    }

    out << content;
    out.close();
    if (!out) {
        throw std::runtime_error("Failed while writing grammar output file at " + path);
    }
}

}

int main(const int argc, char* argv[]) {
    bool apply_transform = false;
    bool print_grammar = false;
    std::optional<std::string> write_grammar_path;
    std::optional<std::string> input_path;
    std::string cfg_path = "examples/java_cfg.txt";
    std::string rules_path = "examples/lexical_rules.txt";
    std::string derivation_path = "output/derivation.txt";
    bool has_positional_cfg = false;

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            printUsage(argc > 0 ? argv[0] : "parser_main");
            return 0;
        }
        if (arg == "--transform") {
            apply_transform = true;
            continue;
        }
        if (arg == "--print-grammar") {
            print_grammar = true;
            continue;
        }
        if (arg == "--write-grammar") {
            if (i + 1 >= argc) {
                std::cerr << "Error: --write-grammar requires a file path argument.\n";
                return 1;
            }
            write_grammar_path = argv[++i];
            continue;
        }
        if (arg == "--rules") {
            if (i + 1 >= argc) {
                std::cerr << "Error: --rules requires a file path argument.\n";
                return 1;
            }
            rules_path = argv[++i];
            continue;
        }
        if (arg == "--input") {
            if (i + 1 >= argc) {
                std::cerr << "Error: --input requires a file path argument.\n";
                return 1;
            }
            input_path = argv[++i];
            continue;
        }
        if (arg == "--output") {
            if (i + 1 >= argc) {
                std::cerr << "Error: --output requires a file path argument.\n";
                return 1;
            }
            derivation_path = argv[++i];
            continue;
        }
        if (arg.starts_with('-')) {
            std::cerr << "Error: Unknown option '" << arg << "'.\n";
            printUsage(argc > 0 ? argv[0] : "parser_main");
            return 1;
        }
        if (has_positional_cfg) {
            std::cerr << "Error: Unexpected extra positional argument '" << arg << "'.\n";
            return 1;
        }
        cfg_path = std::string(arg);
        has_positional_cfg = true;
    }

    try {
        Grammar grammar = CFGParser(cfg_path).parse();

        if (apply_transform) {
            grammar = transformGrammar(grammar);
        }

        if (print_grammar) {
            std::cout << formatGrammar(grammar) << '\n';
        }

        if (write_grammar_path.has_value()) {
            writeTextFile(*write_grammar_path, formatGrammar(grammar));
        }

        const FirstFollow sets(grammar);
        std::cout << sets.toString() << '\n';

        const ParseTable table = buildParseTable(grammar, sets);
        if (table.hasConflicts()) {
            std::cerr << "Error: the grammar is not LL(1).\n";
            for (const TableConflict& conflict : table.getConflicts()) {
                std::cerr << "  " << conflict.toString() << '\n';
            }
            if (!apply_transform) {
                std::cerr << "Try --transform to eliminate left recursion and left factor it.\n";
            }
            return 1;
        }
        std::cout << table.toString();

        if (input_path.has_value()) {
            std::ifstream source_file(*input_path, std::ios::binary);
            if (!source_file) {
                std::cerr << "Error: Could not open source input file at " << *input_path << '\n';
                return 1;
            }

            if (const std::filesystem::path output_path(derivation_path);
                output_path.has_parent_path()) {
                std::filesystem::create_directories(output_path.parent_path());
            }
            std::ofstream derivation_file(derivation_path, std::ios::binary);
            if (!derivation_file) {
                std::cerr << "Error: Could not open derivation output file at "
                          << derivation_path << '\n';
                return 1;
            }

            const DFA minimized_dfa = Lexer::buildDFAFromRulesFile(rules_path);
            Lexer lexer(minimized_dfa, source_file, &std::cerr);

            const PredictiveParser parser(table);
            const ParseResult result = parser.drive(lexer, &std::cerr, &derivation_file);
            derivation_file.close();
            if (!derivation_file) {
                std::cerr << "Error: Failed while writing derivation output file at "
                          << derivation_path << '\n';
                return 1;
            }

            const std::size_t lexical_errors = lexer.getErrorCount();
            const std::size_t syntax_errors = result.errors.size();
            const bool succeeded = result.accepted && lexical_errors == 0;

            std::cout << '\n';
            if (succeeded) {
                std::cout << "Parsing succeeded with no errors.\n";
            } else {
                std::cout << "Parsing completed with " << lexical_errors
                          << " lexical error(s) and " << syntax_errors
                          << " syntax error(s).\n";
            }
            std::cout << "Leftmost derivation written to: " << derivation_path << '\n';

            if (!succeeded) {
                return 1;
            }
        }
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
 