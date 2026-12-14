#pragma once

#include "automata/DFA.h"
#include "core/SymbolTable.h"
#include "core/Token.h"

#include <cstddef>
#include <deque>
#include <istream>
#include <optional>
#include <ostream>
#include <string>

struct LexedToken {
    Token token;
    std::size_t line = 1;
    std::size_t column = 1;
};

class Lexer {
    DFA dfa_;
    std::istream& input_;
    std::ostream* error_stream_;
    std::deque<char> lookahead_;
    SymbolTable symbol_table_;
    std::size_t position_ = 0;
    std::size_t line_ = 1;
    std::size_t column_ = 1;
    std::size_t error_count_ = 0;
    bool end_of_input_ = false;

    bool ensureAvailable(std::size_t offset);
    void consumeFront();

public:
    explicit Lexer(DFA minimized_dfa, std::istream& input, std::ostream* error_stream = nullptr);

    [[nodiscard]] static DFA buildDFAFromRulesFile(const std::string& rules_path);

    [[nodiscard]] std::optional<LexedToken> nextLexedToken();
    [[nodiscard]] std::optional<Token> nextToken();

    [[nodiscard]] const SymbolTable& getSymbolTable() const;
    [[nodiscard]] std::size_t getErrorCount() const;
    [[nodiscard]] bool hasErrors() const;
};
