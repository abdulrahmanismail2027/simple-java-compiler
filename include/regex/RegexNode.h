#pragma once

#include <memory>

enum class RegexNodeType {
    Symbol,
    Epsilon,
    Concatenation,
    Alternation,
    KleeneStar,
    PositiveClosure
};

struct RegexNode {
    RegexNodeType type;

    // Used for Symbol nodes.
    char symbol = '\0';

    // Used by unary and binary operators.
    std::unique_ptr<RegexNode> left;
    std::unique_ptr<RegexNode> right;

    explicit RegexNode(const RegexNodeType type) : type(type) {}
};
