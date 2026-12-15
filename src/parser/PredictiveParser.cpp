#include "parser/PredictiveParser.h"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <ranges>
#include <sstream>
#include <stack>
#include <stdexcept>
#include <utility>

void ParseResult::writeDerivation(std::ostream& out) const {
    for (const std::string& line : derivation) {
        out << line << '\n';
    }
}

void ParseResult::writeDerivationToFile(const std::string& path) const {
    if (const std::filesystem::path output_path(path); output_path.has_parent_path()) {
        std::filesystem::create_directories(output_path.parent_path());
    }

    std::ofstream file(path);
    if (!file) {
        throw std::runtime_error("Could not open derivation output file: " + path);
    }

    writeDerivation(file);
    file.close();
    if (!file) {
        throw std::runtime_error("Failed while writing derivation output file: " + path);
    }
}

PredictiveParser::PredictiveParser(
    const ParseTable& parse_table,
    TokenAliasMap token_aliases
)
    : parse_table_(parse_table), token_aliases_(std::move(token_aliases)) {}

std::optional<Symbol> PredictiveParser::mapTokenToSymbol(const std::optional<LexedToken>& token) const {
    if (!token.has_value()) {
        return Symbol::endOfInput();
    }

    std::string name = token->token.token_class;
    if (const auto alias = token_aliases_.find(name); alias != token_aliases_.end()) {
        name = alias->second;
    }

    if (name.empty() || name == "$") {
        return std::nullopt;
    }
    return Symbol::terminal(std::move(name));
}

std::string PredictiveParser::formatSententialForm(const std::vector<Symbol>& sentential_form) {
    if (sentential_form.empty()) {
        return "\\L";
    }

    std::ostringstream out;
    for (std::size_t i = 0; i < sentential_form.size(); ++i) {
        if (i > 0) {
            out << ' ';
        }
        out << sentential_form[i].name;
    }
    return out.str();
}

std::string PredictiveParser::formatLocation(const std::size_t line, const std::size_t column) {
    if (line == 0) {
        return "";
    }
    std::ostringstream out;
    out << " (line " << line;
    if (column > 0) {
        out << ", col " << column;
    }
    out << ')';
    return out.str();
}

ParseResult PredictiveParser::drive(
    const TokenSupplier& next_token,
    std::ostream* error_stream,
    std::ostream* derivation_stream
) const {
    if (!parse_table_.hasStartSymbol()) {
        throw std::logic_error("Cannot drive parser: ParseTable has no start symbol");
    }

    ParseResult result;

    if (parse_table_.hasConflicts()) {
        for (const TableConflict& conflict : parse_table_.getConflicts()) {
            const std::string msg = "Grammar is not LL(1): " + conflict.toString();
            result.errors.push_back(ParseError{
                .message = msg,
                .expected = conflict.non_terminal.name,
                .found_token = conflict.terminal.name,
            });
            if (error_stream != nullptr) {
                *error_stream << msg << '\n';
            }
        }
        result.accepted = false;
        return result;
    }

    const Symbol& start_symbol = parse_table_.getStartSymbol();

    std::stack<Symbol> parse_stack;
    parse_stack.push(Symbol::endOfInput());
    parse_stack.push(start_symbol);

    // Maintains the current leftmost derivation sentential form.
    // Invariant: sentential_form[cursor] always matches parse_stack.top()
    // whenever parse_stack.top() is not EndOfInput ('$').
    std::vector<Symbol> sentential_form{start_symbol};
    std::size_t cursor = 0;

    auto emit_derivation = [&]() {
        ++result.derivation_steps;
        if (derivation_stream != nullptr) {
            if (sentential_form.empty()) {
                *derivation_stream << "\\L\n";
            } else {
                for (std::size_t i = 0; i < sentential_form.size(); ++i) {
                    if (i > 0) {
                        *derivation_stream << ' ';
                    }
                    *derivation_stream << sentential_form[i].name;
                }
                *derivation_stream << '\n';
            }
        } else {
            result.derivation.push_back(formatSententialForm(sentential_form));
        }
    };

    emit_derivation();

    auto record_error = [&](ParseError err) {
        if (error_stream != nullptr) {
            *error_stream << err.message << '\n';
        }
        // Mark the recovery at the point in the derivation where it happened.
        if (derivation_stream != nullptr) {
            *derivation_stream << "*** " << err.message << '\n';
        }
        result.trace.push_back(err.message);
        result.errors.push_back(std::move(err));
    };

    std::size_t last_line = 0;
    std::size_t last_column = 0;

    std::optional<LexedToken> current_token = next_token();
    std::optional<Symbol> lookahead_opt = mapTokenToSymbol(current_token);
    if (current_token.has_value() && current_token->line > 0) {
        last_line = current_token->line;
        last_column = current_token->column + current_token->token.attribute_value.size();
    }

    auto advance_input = [&]() {
        current_token = next_token();
        lookahead_opt = mapTokenToSymbol(current_token);
        if (current_token.has_value() && current_token->line > 0) {
            last_line = current_token->line;
            last_column = current_token->column + current_token->token.attribute_value.size();
        }
    };

    auto current_line = [&]() -> std::size_t {
        return current_token.has_value() ? current_token->line : last_line;
    };
    auto current_column = [&]() -> std::size_t {
        return current_token.has_value() ? current_token->column : last_column;
    };
    auto current_lexeme = [&]() -> std::string {
        return current_token.has_value() ? current_token->token.attribute_value : "$";
    };

    // The grammar may name an operator by its lexeme ('=') where the lexer reports a class
    // (assign). Word lexemes are excluded so that an identifier called "num" is not a 'num'.
    auto lexeme_symbol = [&]() -> std::optional<Symbol> {
        if (!current_token.has_value()) {
            return std::nullopt;
        }
        const std::string& lexeme = current_token->token.attribute_value;
        if (lexeme.empty() || lexeme == "$" ||
            std::isalnum(static_cast<unsigned char>(lexeme.front())) != 0) {
            return std::nullopt;
        }
        return Symbol::terminal(lexeme);
    };

    while (!parse_stack.empty()) {
        const Symbol top = parse_stack.top();

        // Guard: an actual lexer token with reserved '$' or empty class is illegal, not EOF.
        if (!lookahead_opt.has_value()) {
            const std::size_t line = current_line();
            const std::size_t col = current_column();
            const std::string lexeme = current_lexeme();
            const std::string raw_class =
                current_token.has_value() ? current_token->token.token_class : "";
            record_error(ParseError{
                .message = "Syntax error" + formatLocation(line, col) +
                           ": illegal token '" + raw_class + "' (lexeme '" + lexeme +
                           "') - discarded",
                .line = line,
                .column = col,
                .expected = top.name,
                .found_token = raw_class,
                .found_lexeme = lexeme,
            });
            advance_input();
            continue;
        }

        const Symbol& lookahead = *lookahead_opt;

        // Case 1: End-of-input marker '$' on top of stack.
        if (top.isEndOfInput()) {
            if (lookahead.isEndOfInput()) {
                parse_stack.pop();
                result.trace.emplace_back("Accept: matched end of input '$'");
                break;
            }

            const std::size_t line = current_line();
            const std::size_t col = current_column();
            const std::string lexeme = current_lexeme();
            record_error(ParseError{
                .message = "Syntax error" + formatLocation(line, col) +
                           ": unexpected trailing token '" + lookahead.name +
                           "' (lexeme '" + lexeme + "') - discarded",
                .line = line,
                .column = col,
                .expected = "$",
                .found_token = lookahead.name,
                .found_lexeme = lexeme,
            });
            advance_input();
            continue;
        }

        // Case 2: Terminal on top of stack.
        if (top.isTerminal()) {
            if (top == lookahead || top == lexeme_symbol()) {
                parse_stack.pop();
                ++cursor;
                result.trace.push_back(
                    "Match '" + top.name + "' (lexeme '" + current_lexeme() + "')");
                advance_input();
            } else {
                const std::size_t line = current_line();
                const std::size_t col = current_column();
                const std::string lexeme = current_lexeme();
                record_error(ParseError{
                    .message = "Syntax error" + formatLocation(line, col) +
                               ": missing '" + top.name + "', inserted (found '" +
                               lookahead.name + "')",
                    .line = line,
                    .column = col,
                    .expected = top.name,
                    .found_token = lookahead.name,
                    .found_lexeme = lexeme,
                });
                parse_stack.pop();
                ++cursor;
            }
            continue;
        }

        // Case 3: Non-terminal on top of stack.
        TableEntry entry = parse_table_.getEntry(top, lookahead);
        if (!entry.isProduction()) {
            if (const auto by_lexeme = lexeme_symbol(); by_lexeme.has_value()) {
                if (TableEntry other = parse_table_.getEntry(top, *by_lexeme); other.isProduction()) {
                    entry = std::move(other);
                }
            }
        }

        if (entry.isProduction() && entry.production.has_value()) {
            const Production& prod = *entry.production;
            parse_stack.pop();

            // Replace leftmost non-terminal at sentential_form[cursor] with prod.rhs.
            const auto pos = sentential_form.begin() + static_cast<std::ptrdiff_t>(cursor);
            if (prod.isEpsilon()) {
                sentential_form.erase(pos);
            } else {
                const auto after = sentential_form.erase(pos);
                sentential_form.insert(after, prod.rhs.begin(), prod.rhs.end());
                for (const Symbol& sym : std::views::reverse(prod.rhs)) {
                    if (!sym.isEpsilon()) {
                        parse_stack.push(sym);
                    }
                }
            }

            result.trace.push_back("Expand " + prod.toString());
            emit_derivation();
            continue;
        }

        if (entry.isSynch()) {
            const std::size_t line = current_line();
            const std::size_t col = current_column();
            const std::string lexeme = current_lexeme();
            record_error(ParseError{
                .message = "Syntax error" + formatLocation(line, col) +
                           ": unexpected '" + lookahead.name + "' while expanding " +
                           top.name + " (synch) - popping " + top.name,
                .line = line,
                .column = col,
                .expected = top.name,
                .found_token = lookahead.name,
                .found_lexeme = lexeme,
            });
            parse_stack.pop();
            sentential_form.erase(
                sentential_form.begin() + static_cast<std::ptrdiff_t>(cursor));
            emit_derivation();
            continue;
        }

        // Empty (Error) table entry.
        const std::size_t line = current_line();
        const std::size_t col = current_column();
        const std::string lexeme = current_lexeme();
        if (lookahead.isEndOfInput()) {
            // Guard against infinite loop at EOF: cannot discard '$', so pop top non-terminal.
            record_error(ParseError{
                .message = "Syntax error" + formatLocation(line, col) +
                           ": unexpected end of input '$' while expanding " +
                           top.name + " - popping " + top.name,
                .line = line,
                .column = col,
                .expected = top.name,
                .found_token = "$",
                .found_lexeme = "$",
            });
            parse_stack.pop();
            sentential_form.erase(
                sentential_form.begin() + static_cast<std::ptrdiff_t>(cursor));
            emit_derivation();
        } else {
            record_error(ParseError{
                .message = "Syntax error" + formatLocation(line, col) +
                           ": illegal '" + lookahead.name + "' (lexeme '" + lexeme +
                           "') while expanding " + top.name + " - discarded",
                .line = line,
                .column = col,
                .expected = top.name,
                .found_token = lookahead.name,
                .found_lexeme = lexeme,
            });
            advance_input();
        }
    }

    result.accepted = result.errors.empty();
    return result;
}

ParseResult PredictiveParser::drive(
    Lexer& lexer,
    std::ostream* error_stream,
    std::ostream* derivation_stream
) const {
    return drive([&lexer]() { return lexer.nextLexedToken(); }, error_stream, derivation_stream);
}

ParseResult PredictiveParser::drive(
    const std::vector<Token>& tokens,
    std::ostream* error_stream,
    std::ostream* derivation_stream
) const {
    std::size_t index = 0;
    return drive(
        [&tokens, index]() mutable -> std::optional<LexedToken> {
            if (index >= tokens.size()) {
                return std::nullopt;
            }
            const Token& tok = tokens[index++];
            return LexedToken{.token = tok, .line = 0, .column = index};
        },
        error_stream,
        derivation_stream);
}
