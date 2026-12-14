#pragma once

#include "core/Token.h"
#include "grammar/ParseTable.h"
#include "grammar/Symbol.h"
#include "lexer/Lexer.h"

#include <cstddef>
#include <functional>
#include <ostream>
#include <string>
#include <unordered_map>
#include <vector>

struct ParseError {
    std::string message;
    std::size_t line = 0;
    std::size_t column = 0;
    std::string expected;
    std::string found_token;
    std::string found_lexeme;
};

struct ParseResult {
    bool accepted = false;
    std::size_t derivation_steps = 0;
    std::vector<std::string> derivation;
    std::vector<std::string> trace;
    std::vector<ParseError> errors;

    void writeDerivation(std::ostream& out) const;
    void writeDerivationToFile(const std::string& path) const;
};

class PredictiveParser {
public:
    using TokenSupplier = std::function<std::optional<LexedToken>()>;
    using TokenAliasMap = std::unordered_map<std::string, std::string>;

private:
    const ParseTable& parse_table_;
    TokenAliasMap token_aliases_;

    [[nodiscard]] std::optional<Symbol> mapTokenToSymbol(const std::optional<LexedToken>& token) const;
    [[nodiscard]] static std::string formatSententialForm(const std::vector<Symbol>& sentential_form);
    [[nodiscard]] static std::string formatLocation(std::size_t line, std::size_t column);

public:
    explicit PredictiveParser(
        const ParseTable& parse_table,
        TokenAliasMap token_aliases = {}
    );
    PredictiveParser(const ParseTable&&, TokenAliasMap = {}) = delete;

    [[nodiscard]] ParseResult drive(
        const TokenSupplier& next_token,
        std::ostream* error_stream = nullptr,
        std::ostream* derivation_stream = nullptr
    ) const;

    [[nodiscard]] ParseResult drive(
        Lexer& lexer,
        std::ostream* error_stream = nullptr,
        std::ostream* derivation_stream = nullptr
    ) const;

    [[nodiscard]] ParseResult drive(
        const std::vector<Token>& tokens,
        std::ostream* error_stream = nullptr,
        std::ostream* derivation_stream = nullptr
    ) const;
};
