#pragma once

#include "grammar/Symbol.h"

#include <compare>
#include <string>
#include <vector>

struct Production {
    Symbol lhs;
    std::vector<Symbol> rhs;

    Production() = default;
    Production(Symbol left, std::vector<Symbol> right);

    [[nodiscard]] bool isEpsilon() const { return rhs.empty(); }
    [[nodiscard]] std::string toString() const;

    auto operator<=>(const Production&) const = default;
};
