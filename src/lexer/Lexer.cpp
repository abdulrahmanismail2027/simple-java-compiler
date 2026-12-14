#include "lexer/Lexer.h"

#include "automata/LexerNFAFactory.h"
#include "io/RuleParser.h"

#include <cctype>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <utility>

Lexer::Lexer(DFA minimized_dfa, std::istream& input, std::ostream* error_stream)
    : dfa_(std::move(minimized_dfa)),
      input_(input),
      error_stream_(error_stream != nullptr ? error_stream : &std::cerr) {}

DFA Lexer::buildDFAFromRulesFile(const std::string& rules_path) {
    const ParsedRules rules = RuleParser(rules_path).parse();
    const NFA nfa = LexerNFAFactory::build(rules);
    return DFA::fromNFA(nfa).minimize();
}

bool Lexer::ensureAvailable(const std::size_t offset) {
    while (lookahead_.size() <= offset && !end_of_input_) {
        char next = '\0';
        if (input_.get(next)) {
            lookahead_.push_back(next);
        } else if (input_.bad() || !input_.eof()) {
            throw std::runtime_error("Failed to read source input");
        } else {
            end_of_input_ = true;
        }
    }
    return lookahead_.size() > offset;
}

void Lexer::consumeFront() {
    const char ch = lookahead_.front();
    lookahead_.pop_front();
    ++position_;
    if (ch == '\n') {
        ++line_;
        column_ = 1;
    } else if (ch != '\r') {
        ++column_;
    }
}

std::optional<LexedToken> Lexer::nextLexedToken() {
    const auto& transition_table = dfa_.getTable();
    const auto& accepting_states = dfa_.getAcceptStates();
    const int start_state = dfa_.getStartState();

    while (ensureAvailable(0)) {
        if (std::isspace(static_cast<unsigned char>(lookahead_.front())) != 0) {
            consumeFront();
            continue;
        }

        const std::size_t token_line = line_;
        const std::size_t token_column = column_;

        int state = start_state;
        std::size_t last_accepting_length = 0;
        AcceptState last_accepting_info;
        std::size_t cursor = 0;

        while (ensureAvailable(cursor)) {
            const int next = transition_table.getNextState(state, lookahead_[cursor]);
            if (next == -1) {
                break;
            }

            state = next;
            ++cursor;

            if (const auto accepting = accepting_states.find(state);
                accepting != accepting_states.end() &&
                (cursor > last_accepting_length ||
                 (cursor == last_accepting_length &&
                  accepting->second.priority < last_accepting_info.priority))) {
                last_accepting_length = cursor;
                last_accepting_info = accepting->second;
            }
        }

        if (last_accepting_length == 0) {
            ++error_count_;
            if (error_stream_ != nullptr) {
                *error_stream_ << "Lexical error at line " << token_line
                               << ", column " << token_column
                               << " (position " << position_ << "): unrecognized character '"
                               << lookahead_.front() << "'\n";
            }
            consumeFront();
            continue;
        }

        std::string lexeme;
        lexeme.reserve(last_accepting_length);
        for (std::size_t i = 0; i < last_accepting_length; ++i) {
            lexeme.push_back(lookahead_[i]);
        }
        for (std::size_t i = 0; i < last_accepting_length; ++i) {
            consumeFront();
        }

        if (last_accepting_info.token_class == "id") {
            symbol_table_.insert(lexeme);
        }

        return LexedToken{
            .token = Token(last_accepting_info.token_class, lexeme),
            .line = token_line,
            .column = token_column,
        };
    }

    return std::nullopt;
}

std::optional<Token> Lexer::nextToken() {
    auto lexed = nextLexedToken();
    if (!lexed.has_value()) {
        return std::nullopt;
    }
    return std::move(lexed->token);
}

const SymbolTable& Lexer::getSymbolTable() const {
    return symbol_table_;
}

std::size_t Lexer::getErrorCount() const {
    return error_count_;
}

bool Lexer::hasErrors() const {
    return error_count_ > 0;
}
