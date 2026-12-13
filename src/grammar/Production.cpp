#include "grammar/Production.h"

#include <cstddef>
#include <utility>

Production::Production(Symbol left, std::vector<Symbol> right)
    : lhs(std::move(left)), rhs(std::move(right)) {
    if (rhs.size() == 1 && rhs.front().isEpsilon()) {
        rhs.clear();
    }
}

std::string Production::toString() const {
    std::string result = lhs.name + " -> ";
    if (rhs.empty()) {
        result += "\\L";
        return result;
    }

    for (std::size_t i = 0; i < rhs.size(); ++i) {
        if (i > 0) {
            result += ' ';
        }
        if (rhs[i].isTerminal()) {
            result += '\'';
            for (const char c : rhs[i].name) {
                if (c == '\'' || c == '\\') {
                    result += '\\';
                }
                result += c;
            }
            result += '\'';
        } else {
            result += rhs[i].name;
        }
    }

    return result;
}
