#include "io/CFGParser.h"

#include "grammar/Production.h"
#include "grammar/Symbol.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <fstream>
#include <spanstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

bool isWhitespace(const char c) {
    return std::isspace(static_cast<unsigned char>(c)) != 0;
}

bool isRhsDelimiter(const char c) {
    return isWhitespace(c) || c == '|' || c == '\'' || c == '=' || c == '#';
}

bool isForbiddenLhsChar(const char c) {
    return c == '\'' || c == '|' || c == '\\' || c == '#' || c == ':' || c == '$';
}

std::string linePrefix(const std::size_t line_number) {
    return "Syntax Error (line " + std::to_string(line_number) + "): ";
}

std::string_view trim(const std::string_view text) {
    std::size_t start = 0;
    while (start < text.size() && isWhitespace(text[start])) {
        ++start;
    }

    std::size_t end = text.size();
    while (end > start && isWhitespace(text[end - 1])) {
        --end;
    }

    return text.substr(start, end - start);
}

void skipWhitespace(const std::string_view text, std::size_t& pos) {
    while (pos < text.size() && isWhitespace(text[pos])) {
        ++pos;
    }
}

// Copying a grammar out of a PDF or word processor turns ' into U+2018/U+2019.
void normalizeQuotes(std::string& line) {
    for (const std::string_view curly : {"\xE2\x80\x98", "\xE2\x80\x99"}) {
        for (std::size_t at = line.find(curly); at != std::string::npos; at = line.find(curly, at)) {
            line.replace(at, curly.size(), "'");
        }
    }
}

// True for "LHS ::= ...", which starts a rule even without a leading '#'.
bool startsColonRule(const std::string_view line) {
    std::size_t pos = 0;
    while (pos < line.size() &&
           (std::isalnum(static_cast<unsigned char>(line[pos])) != 0 ||
            line[pos] == '_' || (pos > 0 && line[pos] == '\''))) {
        ++pos;
    }
    if (pos == 0) {
        return false;
    }
    skipWhitespace(line, pos);
    return line.substr(pos).starts_with("::=");
}

void commitAlternative(
    const Symbol& lhs,
    std::vector<Symbol>& alternative,
    const std::size_t line_number,
    Grammar& grammar
) {
    if (alternative.empty()) {
        throw std::runtime_error(
            linePrefix(line_number) + "Empty alternative in production for '" + lhs.name + "'.");
    }

    if (alternative.size() > 1 && std::ranges::any_of(alternative, &Symbol::isEpsilon)) {
        throw std::runtime_error(
            linePrefix(line_number) +
            "Epsilon '\\L' cannot be combined with other symbols in '" + lhs.name + "'.");
    }

    grammar.addProduction(Production(lhs, std::move(alternative)));
    alternative.clear();
}

Symbol parseQuotedTerminal(
    const Symbol& lhs,
    const std::string_view rhs_text,
    std::size_t& pos,
    const std::size_t line_number
) {
    ++pos;
    std::string terminal;

    while (pos < rhs_text.size()) {
        if (rhs_text[pos] == '\\') {
            ++pos;
            if (pos >= rhs_text.size()) {
                throw std::runtime_error(
                    linePrefix(line_number) +
                    "Incomplete escape inside terminal in '" + lhs.name + "'.");
            }
            terminal.push_back(rhs_text[pos++]);
            continue;
        }
        if (rhs_text[pos] == '\'') {
            ++pos;
            if (terminal.empty()) {
                throw std::runtime_error(
                    linePrefix(line_number) + "Empty terminal literal in '" + lhs.name + "'.");
            }
            if (terminal == "$") {
                throw std::runtime_error(
                    linePrefix(line_number) +
                    "Reserved end-of-input symbol '$' cannot be used as a terminal in '" +
                    lhs.name + "'.");
            }
            return Symbol::terminal(std::move(terminal));
        }
        terminal.push_back(rhs_text[pos++]);
    }

    throw std::runtime_error(
        linePrefix(line_number) + "Unterminated terminal literal in '" + lhs.name + "'.");
}

Symbol parseUnquotedSymbol(
    const Symbol& lhs,
    const std::string_view rhs_text,
    std::size_t& pos,
    const std::size_t line_number
) {
    if (rhs_text[pos] == '=') {
        throw std::runtime_error(
            linePrefix(line_number) + "Unexpected '=' in RHS of '" + lhs.name +
            "' (missing '#' before new rule?).");
    }
    if (rhs_text[pos] == '#') {
        throw std::runtime_error(
            linePrefix(line_number) + "Unexpected '#' in RHS of '" + lhs.name +
            "' (start each rule on its own line).");
    }

    if (rhs_text.substr(pos, 2) == "\\L") {
        if (pos + 2 >= rhs_text.size() || isRhsDelimiter(rhs_text[pos + 2])) {
            pos += 2;
            return Symbol::epsilon();
        }
        throw std::runtime_error(
            linePrefix(line_number) + "Epsilon '\\L' must appear as a standalone symbol in '" +
            lhs.name + "'.");
    }

    std::string token;
    while (pos < rhs_text.size() && !isRhsDelimiter(rhs_text[pos])) {
        if (rhs_text[pos] == '\\') {
            throw std::runtime_error(
                linePrefix(line_number) +
                "Unexpected '\\' in non-terminal name in '" + lhs.name +
                "' (quote escaped terminals in single quotes).");
        }
        if (rhs_text[pos] == '$') {
            throw std::runtime_error(
                linePrefix(line_number) +
                "Reserved end-of-input symbol '$' cannot appear in RHS of '" + lhs.name + "'.");
        }
        token.push_back(rhs_text[pos++]);
    }

    if (!token.empty() && pos < rhs_text.size() && rhs_text[pos] == '\'') {
        std::size_t prime_end = pos;
        while (prime_end < rhs_text.size() && rhs_text[prime_end] == '\'') {
            ++prime_end;
        }
        if (prime_end == rhs_text.size() || isWhitespace(rhs_text[prime_end]) ||
            rhs_text[prime_end] == '|') {
            token.append(rhs_text.substr(pos, prime_end - pos));
            pos = prime_end;
        }
    }

    return Symbol::nonTerminal(std::move(token));
}

void parseRhs(
    const Symbol& lhs,
    const std::string_view rhs_text,
    const std::size_t line_number,
    Grammar& grammar
) {
    std::vector<Symbol> current_alternative;
    std::size_t pos = 0;

    while (pos < rhs_text.size()) {
        skipWhitespace(rhs_text, pos);
        if (pos >= rhs_text.size()) {
            break;
        }

        if (const char c = rhs_text[pos]; c == '|') {
            commitAlternative(lhs, current_alternative, line_number, grammar);
            ++pos;
        } else if (c == '\'') {
            current_alternative.push_back(parseQuotedTerminal(lhs, rhs_text, pos, line_number));
        } else {
            current_alternative.push_back(parseUnquotedSymbol(lhs, rhs_text, pos, line_number));
        }
    }

    commitAlternative(lhs, current_alternative, line_number, grammar);
}

void parseRuleBlock(
    const std::string_view rule_text,
    const std::size_t line_number,
    Grammar& grammar
) {
    std::size_t pos = 0;
    skipWhitespace(rule_text, pos);

    const std::size_t lhs_start = pos;
    while (pos < rule_text.size() &&
           !isWhitespace(rule_text[pos]) &&
           rule_text[pos] != '=' &&
           rule_text[pos] != '\'' &&
           !rule_text.substr(pos).starts_with("::=")) {
        if (isForbiddenLhsChar(rule_text[pos])) {
            throw std::runtime_error(
                linePrefix(line_number) + "Invalid character '" +
                std::string(1, rule_text[pos]) + "' in production LHS.");
        }
        ++pos;
    }

    if (pos == lhs_start && pos < rule_text.size() && rule_text[pos] == '\'') {
        throw std::runtime_error(
            linePrefix(line_number) + "Invalid character ''' in production LHS.");
    }

    if (pos > lhs_start) {
        while (pos < rule_text.size() && rule_text[pos] == '\'') {
            ++pos;
        }
        if (pos < rule_text.size() &&
            !isWhitespace(rule_text[pos]) &&
            rule_text[pos] != '=' &&
            !rule_text.substr(pos).starts_with("::=")) {
            throw std::runtime_error(
                linePrefix(line_number) + "Invalid character ''' in production LHS.");
        }
    }

    const std::string_view lhs_name = rule_text.substr(lhs_start, pos - lhs_start);
    if (lhs_name.empty()) {
        throw std::runtime_error(
            linePrefix(line_number) + "Missing LHS in production rule.");
    }

    skipWhitespace(rule_text, pos);
    if (rule_text.substr(pos).starts_with("::=")) {
        pos += 2;
    }
    if (pos >= rule_text.size() || rule_text[pos] != '=') {
        throw std::runtime_error(
            linePrefix(line_number) + "Expected '=' after LHS '" + std::string(lhs_name) + "'.");
    }
    ++pos;

    const std::string_view rhs_text = trim(rule_text.substr(pos));
    if (rhs_text.empty()) {
        throw std::runtime_error(
            linePrefix(line_number) + "Missing RHS for production '" +
            std::string(lhs_name) + "'.");
    }

    parseRhs(Symbol::nonTerminal(std::string(lhs_name)), rhs_text, line_number, grammar);
}

}

CFGParser::CFGParser(std::string path) : file_path(std::move(path)) {}

Grammar CFGParser::parse() const {
    std::ifstream file(file_path);
    if (!file.is_open()) {
        throw std::runtime_error("Could not open CFG file at " + file_path);
    }

    return parseStream(file);
}

Grammar CFGParser::parseString(const std::string_view content) {
    std::ispanstream stream{content};
    return parseStream(stream);
}

Grammar CFGParser::parseStream(std::istream& input) {
    Grammar grammar;
    std::string current_rule;
    std::size_t current_rule_line = 0;

    std::string line;
    std::size_t line_number = 0;
    while (std::getline(input, line)) {
        ++line_number;
        if (line_number == 1 && line.starts_with("\xEF\xBB\xBF")) {
            line.erase(0, 3);
        }
        normalizeQuotes(line);
        const std::string_view trimmed = trim(line);
        if (trimmed.empty()) {
            continue;
        }

        const bool has_hash = trimmed.front() == '#';
        if (has_hash || startsColonRule(trimmed)) {
            if (current_rule_line != 0) {
                parseRuleBlock(current_rule, current_rule_line, grammar);
            }
            current_rule.assign(trimmed.substr(has_hash ? 1 : 0));
            current_rule_line = line_number;
        } else {
            if (current_rule_line == 0) {
                throw std::runtime_error(
                    linePrefix(line_number) + "Production rule must start with '#'.");
            }
            current_rule.push_back(' ');
            current_rule.append(trimmed);
        }
    }

    if (input.bad()) {
        throw std::runtime_error("Failed while reading CFG input stream");
    }

    if (current_rule_line != 0) {
        parseRuleBlock(current_rule, current_rule_line, grammar);
    }

    if (!grammar.hasStartSymbol()) {
        throw std::runtime_error("Syntax Error: CFG input contains no production rules.");
    }

    return grammar;
}
