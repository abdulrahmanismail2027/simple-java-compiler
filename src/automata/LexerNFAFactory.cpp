#include "automata/LexerNFAFactory.h"

#include "automata/ThompsonConstructor.h"
#include "regex/RegexParser.h"
#include "regex/RegexPreprocessor.h"

#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

std::string decodeEscapes(const std::string& text) {
    std::string result;
    result.reserve(text.size());

    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\\' && i + 1 < text.size()) {
            // A backslash makes the next character literal.
            result.push_back(text[++i]);
            continue;
        }

        result.push_back(text[i]);
    }

    return result;
}

}

NFA LexerNFAFactory::build(const ParsedRules& rules) {
    const RegexPreprocessor preprocessor(rules);
    std::vector<NFA> tokenNFAs;

    int priority = 0;

    // 1. Keywords: always interpret as literal strings.
    for (const auto& keyword : rules.keywords) {
        auto ast = RegexParser::parseLiteral(decodeEscapes(keyword));

        tokenNFAs.push_back(
            ThompsonConstructor::construct(
                *ast, decodeEscapes(keyword), priority++
            )
        );
    }

    // 2. Punctuation: decode rule-file escapes, then interpret
    //    the result as a literal string.
    for (const auto& punctuation : rules.punctuations) {
        const std::string literal = decodeEscapes(punctuation);
        auto ast = RegexParser::parseLiteral(literal);

        tokenNFAs.push_back(
            ThompsonConstructor::construct(
                *ast, literal, priority++
            )
        );
    }

    // 3. Regular expressions: preserve regex escaping and syntax.
    for (const auto& [name, regex] : rules.regular_expressions) {
        const std::string expanded = preprocessor.expand(regex);

        RegexParser parser(expanded);
        auto ast = parser.parse();

        tokenNFAs.push_back(
            ThompsonConstructor::construct(
                *ast, name, priority++
            )
        );
    }

    if (tokenNFAs.empty()) {
        throw std::invalid_argument(
            "Cannot build a lexer NFA: no token rules provided"
        );
    }

    return NFA::combine(tokenNFAs);
}