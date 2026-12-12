#include "automata/ThompsonConstructor.h"
#include "automata/AcceptState.h"
#include "automata/NFATransitionTable.h"
#include <stdexcept>
#include <utility>


NFA ThompsonConstructor::construct(
    const RegexNode* root,
    const std::string& tokenClass,
    const int priority
) {
    if (root == nullptr) {
        throw std::invalid_argument(
            "Cannot construct an NFA from a null AST"
        );
    }

    ThompsonConstructor constructor;

    const auto [start, end] =
        constructor.buildNode(root);

    constructor.nfa.setStartState(start);

    // Preserve the token name and rule priority.
    constructor.nfa.addAcceptState(
        AcceptState(end, priority, tokenClass)
    );

    return std::move(constructor.nfa);
}

int ThompsonConstructor::createState() {
    return nextState++;
}

void ThompsonConstructor::addEpsilonTransition(const int from, const int to) {
    nfa.addTransition(from, EPSILON, to);
}

ThompsonConstructor::NFAFragment ThompsonConstructor::buildNode(const RegexNode* node) {
    if (node == nullptr) {
        throw std::invalid_argument("Cannot construct an NFA from a null AST node");
    }

    switch (node->type) {
        case RegexNodeType::Symbol:
            return buildSymbol(node->symbol);

        case RegexNodeType::Epsilon:
            return buildSymbol(EPSILON);

        case RegexNodeType::Concatenation:
            return buildConcatenation(node);

        case RegexNodeType::Alternation:
            return buildAlternation(node);

        case RegexNodeType::KleeneStar:
            return buildKleeneStar(node);

        case RegexNodeType::PositiveClosure:
            return buildPositiveClosure(node);
    }

    throw std::invalid_argument("Unknown regular expression node type");
}

ThompsonConstructor::NFAFragment ThompsonConstructor::buildSymbol(const char symbol) {
    const int start = createState();
    const int end = createState();

    nfa.addTransition(start, symbol, end);

    return {.start = start, .end = end};
}

ThompsonConstructor::NFAFragment ThompsonConstructor::buildConcatenation(const RegexNode* node) {
    requireBinaryChildren(node);

    const auto [left_start, left_end] = buildNode(node->left.get());
    const auto [right_start, right_end] = buildNode(node->right.get());

    addEpsilonTransition(left_end, right_start);

    return {.start = left_start, .end = right_end};
}

ThompsonConstructor::NFAFragment ThompsonConstructor::buildAlternation(const RegexNode* node) {
    requireBinaryChildren(node);

    const int start = createState();
    const int end = createState();

    const auto [left_start, left_end] = buildNode(node->left.get());
    const auto [right_start, right_end] = buildNode(node->right.get());

    // Split into either branch.
    addEpsilonTransition(start, left_start);
    addEpsilonTransition(start, right_start);

    // Join both branches at the common accept state.
    addEpsilonTransition(left_end, end);
    addEpsilonTransition(right_end, end);

    return {.start = start, .end = end};
}

ThompsonConstructor::NFAFragment ThompsonConstructor::buildKleeneStar(const RegexNode* node) {
    // Same as positive closure plus a skip transition for zero repetitions.
    const auto [start, end] = buildPositiveClosure(node);
    addEpsilonTransition(start, end);

    return {.start = start, .end = end};
}

ThompsonConstructor::NFAFragment ThompsonConstructor::buildPositiveClosure(const RegexNode* node) {
    requireUnaryChild(node);

    const int start = createState();
    const int end = createState();

    const auto [child_start, child_end] = buildNode(node->left.get());

    // A must be entered at least once.
    addEpsilonTransition(start, child_start);

    // After the first traversal, repeat A or exit.
    addEpsilonTransition(child_end, child_start);
    addEpsilonTransition(child_end, end);

    return {.start = start, .end = end};
}

void ThompsonConstructor::requireBinaryChildren(const RegexNode* node) {
    if (node == nullptr || !node->left || !node->right)
        throw std::invalid_argument("Binary operator requires two children");
}

void ThompsonConstructor::requireUnaryChild(const RegexNode* node) {
    if (node == nullptr || !node->left || node->right)
        throw std::invalid_argument("Unary operator requires exactly one child");
}
