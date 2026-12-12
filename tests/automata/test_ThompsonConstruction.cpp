
#include <gtest/gtest.h>

#include "automata/AcceptState.h"
#include "automata/NFA.h"
#include "automata/NFATransitionTable.h"
#include "automata/ThompsonConstructor.h"
#include "regex/RegexNode.h"
#include "regex/RegexParser.h"

#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_set>

namespace {

// ============================================================
// Helpers
// ============================================================

using StateSet = std::unordered_set<int>;

// Parse a regular expression and construct its NFA.
NFA buildNFA(const std::string& regex) {
    RegexParser parser(regex);
    const auto ast = parser.parse();

    return ThompsonConstructor::construct(ast.get());
}

// Verify that a transition exists.
void expectTransition(
    const NFA& nfa,
    int from,
    char symbol,
    int to
) {
    const StateSet destinations =
        nfa.getTable().getTransitions(from, symbol);

    EXPECT_TRUE(destinations.contains(to))
        << "Expected transition from state " << from
        << " to state " << to
        << " with symbol value "
        << static_cast<int>(symbol);
}

// Verify that an exact set of destinations exists.
void expectDestinations(
    const NFA& nfa,
    int from,
    char symbol,
    const StateSet& expected
) {
    EXPECT_EQ(
        nfa.getTable().getTransitions(from, symbol),
        expected
    ) << "Unexpected destinations from state " << from;
}

// Verify the NFA has exactly one accepting state.
void expectSingleAcceptState(const NFA& nfa, int expected) {
    const auto& acceptStates = nfa.getAcceptStates();

    ASSERT_EQ(acceptStates.size(), 1);
    EXPECT_TRUE(acceptStates.contains(expected));
}

} // namespace

// ============================================================
// 1. Symbol construction
// ============================================================

TEST(ThompsonConstructorTest, ConstructsSingleSymbol) {
    const NFA nfa = buildNFA("a");

    EXPECT_EQ(nfa.getStartState(), 0);
    expectSingleAcceptState(nfa, 1);

    expectDestinations(nfa, 0, 'a', StateSet{1});

    EXPECT_TRUE(
        nfa.getTable().getTransitions(0, EPSILON).empty()
    );

    EXPECT_TRUE(nfa.accepts("a"));
    EXPECT_FALSE(nfa.accepts(""));
    EXPECT_FALSE(nfa.accepts("b"));
    EXPECT_FALSE(nfa.accepts("aa"));
}

// ============================================================
// 2. Epsilon construction
// ============================================================

TEST(ThompsonConstructorTest, ConstructsEpsilon) {
    const NFA nfa = buildNFA("\\L");

    EXPECT_EQ(nfa.getStartState(), 0);
    expectSingleAcceptState(nfa, 1);

    expectDestinations(nfa, 0, EPSILON, StateSet{1});

    EXPECT_TRUE(nfa.accepts(""));
    EXPECT_FALSE(nfa.accepts("a"));
    EXPECT_FALSE(nfa.accepts("b"));
}

// ============================================================
// 3. Concatenation construction
// ============================================================

TEST(ThompsonConstructorTest, ConstructsConcatenation) {
    const NFA nfa = buildNFA("ab");

    EXPECT_EQ(nfa.getStartState(), 0);
    expectSingleAcceptState(nfa, 3);

    // Fragment for a.
    expectDestinations(nfa, 0, 'a', StateSet{1});

    // Connect the fragments.
    expectDestinations(nfa, 1, EPSILON, StateSet{2});

    // Fragment for b.
    expectDestinations(nfa, 2, 'b', StateSet{3});

    EXPECT_TRUE(nfa.accepts("ab"));
    EXPECT_FALSE(nfa.accepts(""));
    EXPECT_FALSE(nfa.accepts("a"));
    EXPECT_FALSE(nfa.accepts("b"));
    EXPECT_FALSE(nfa.accepts("ba"));
    EXPECT_FALSE(nfa.accepts("abb"));
}

// ============================================================
// 4. Alternation construction
// ============================================================

TEST(ThompsonConstructorTest, ConstructsAlternation) {
    const NFA nfa = buildNFA("a|b");

    // State allocation:
    // 0 = new start
    // 1 = new accept
    // 2,3 = a fragment
    // 4,5 = b fragment

    EXPECT_EQ(nfa.getStartState(), 0);
    expectSingleAcceptState(nfa, 1);

    expectDestinations(nfa, 0, EPSILON, StateSet{2, 4});

    expectDestinations(nfa, 2, 'a', StateSet{3});
    expectDestinations(nfa, 4, 'b', StateSet{5});

    expectDestinations(nfa, 3, EPSILON, StateSet{1});
    expectDestinations(nfa, 5, EPSILON, StateSet{1});

    EXPECT_TRUE(nfa.accepts("a"));
    EXPECT_TRUE(nfa.accepts("b"));

    EXPECT_FALSE(nfa.accepts(""));
    EXPECT_FALSE(nfa.accepts("ab"));
    EXPECT_FALSE(nfa.accepts("ba"));
    EXPECT_FALSE(nfa.accepts("c"));
}

// ============================================================
// 5. Kleene star construction
// ============================================================

TEST(ThompsonConstructorTest, ConstructsKleeneStar) {
    const NFA nfa = buildNFA("a*");

    // State allocation:
    // 0 = new start
    // 1 = new accept
    // 2,3 = a fragment

    EXPECT_EQ(nfa.getStartState(), 0);
    expectSingleAcceptState(nfa, 1);

    expectDestinations(nfa, 0, EPSILON, StateSet{1, 2});
    expectDestinations(nfa, 2, 'a', StateSet{3});
    expectDestinations(nfa, 3, EPSILON, StateSet{1, 2});

    // Zero or more occurrences.
    EXPECT_TRUE(nfa.accepts(""));
    EXPECT_TRUE(nfa.accepts("a"));
    EXPECT_TRUE(nfa.accepts("aa"));
    EXPECT_TRUE(nfa.accepts("aaa"));
    EXPECT_TRUE(nfa.accepts("aaaaaa"));

    EXPECT_FALSE(nfa.accepts("b"));
    EXPECT_FALSE(nfa.accepts("ab"));
    EXPECT_FALSE(nfa.accepts("ba"));
}

// ============================================================
// 6. Positive closure construction
// ============================================================

TEST(ThompsonConstructorTest, ConstructsPositiveClosure) {
    const NFA nfa = buildNFA("a+");

    EXPECT_EQ(nfa.getStartState(), 0);
    expectSingleAcceptState(nfa, 1);

    expectDestinations(nfa, 0, EPSILON, StateSet{2});
    expectDestinations(nfa, 2, 'a', StateSet{3});
    expectDestinations(nfa, 3, EPSILON, StateSet{1, 2});

    // At least one occurrence is required.
    EXPECT_FALSE(nfa.accepts(""));
    EXPECT_TRUE(nfa.accepts("a"));
    EXPECT_TRUE(nfa.accepts("aa"));
    EXPECT_TRUE(nfa.accepts("aaa"));

    EXPECT_FALSE(nfa.accepts("b"));
    EXPECT_FALSE(nfa.accepts("ab"));
}

// ============================================================
// 7. Nested alternation and repetition
// ============================================================

TEST(ThompsonConstructorTest, ConstructsAlternationInsideStar) {
    const NFA nfa = buildNFA("(a|b)*");

    EXPECT_TRUE(nfa.accepts(""));
    EXPECT_TRUE(nfa.accepts("a"));
    EXPECT_TRUE(nfa.accepts("b"));
    EXPECT_TRUE(nfa.accepts("ab"));
    EXPECT_TRUE(nfa.accepts("ba"));
    EXPECT_TRUE(nfa.accepts("abba"));
    EXPECT_TRUE(nfa.accepts("bbbaab"));

    EXPECT_FALSE(nfa.accepts("c"));
    EXPECT_FALSE(nfa.accepts("abc"));
    EXPECT_FALSE(nfa.accepts("bacd"));
}

TEST(ThompsonConstructorTest, ConstructsAlternationInsidePlus) {
    const NFA nfa = buildNFA("(a|b)+");

    EXPECT_FALSE(nfa.accepts(""));
    EXPECT_TRUE(nfa.accepts("a"));
    EXPECT_TRUE(nfa.accepts("b"));
    EXPECT_TRUE(nfa.accepts("ab"));
    EXPECT_TRUE(nfa.accepts("ba"));
    EXPECT_TRUE(nfa.accepts("abba"));

    EXPECT_FALSE(nfa.accepts("c"));
    EXPECT_FALSE(nfa.accepts("abc"));
}

// ============================================================
// 8. Operator precedence
// ============================================================

TEST(ThompsonConstructorTest, RespectsConcatenationAndAlternation) {
    const NFA nfa = buildNFA("ab|c");

    EXPECT_TRUE(nfa.accepts("ab"));
    EXPECT_TRUE(nfa.accepts("c"));

    EXPECT_FALSE(nfa.accepts(""));
    EXPECT_FALSE(nfa.accepts("a"));
    EXPECT_FALSE(nfa.accepts("b"));
    EXPECT_FALSE(nfa.accepts("ac"));
    EXPECT_FALSE(nfa.accepts("abc"));
}

TEST(ThompsonConstructorTest, RespectsRepetitionPrecedence) {
    const NFA nfa = buildNFA("ab*");

    EXPECT_TRUE(nfa.accepts("a"));
    EXPECT_TRUE(nfa.accepts("ab"));
    EXPECT_TRUE(nfa.accepts("abb"));
    EXPECT_TRUE(nfa.accepts("abbb"));

    EXPECT_FALSE(nfa.accepts(""));
    EXPECT_FALSE(nfa.accepts("b"));
    EXPECT_FALSE(nfa.accepts("ba"));
    EXPECT_FALSE(nfa.accepts("aba"));
}

// ============================================================
// 9. Nested concatenation
// ============================================================

TEST(ThompsonConstructorTest, ConstructsConcatenationWithGroup) {
    const NFA nfa = buildNFA("a(b|c)");

    EXPECT_TRUE(nfa.accepts("ab"));
    EXPECT_TRUE(nfa.accepts("ac"));

    EXPECT_FALSE(nfa.accepts(""));
    EXPECT_FALSE(nfa.accepts("a"));
    EXPECT_FALSE(nfa.accepts("b"));
    EXPECT_FALSE(nfa.accepts("c"));
    EXPECT_FALSE(nfa.accepts("abc"));
}

TEST(ThompsonConstructorTest, ConstructsConcatenationWithRepeatedGroup) {
    const NFA nfa = buildNFA("a(b|c)*");

    EXPECT_TRUE(nfa.accepts("a"));
    EXPECT_TRUE(nfa.accepts("ab"));
    EXPECT_TRUE(nfa.accepts("ac"));
    EXPECT_TRUE(nfa.accepts("abb"));
    EXPECT_TRUE(nfa.accepts("abc"));
    EXPECT_TRUE(nfa.accepts("acbc"));

    EXPECT_FALSE(nfa.accepts(""));
    EXPECT_FALSE(nfa.accepts("b"));
    EXPECT_FALSE(nfa.accepts("ba"));
    EXPECT_FALSE(nfa.accepts("ad"));
}

// ============================================================
// 10. Epsilon within a concatenation
// ============================================================

TEST(ThompsonConstructorTest, HandlesEpsilonInsideConcatenation) {
    const NFA nfa = buildNFA("a\\Lb");

    // a followed by epsilon followed by b is equivalent
    // to the language containing only "ab".
    EXPECT_TRUE(nfa.accepts("ab"));

    EXPECT_FALSE(nfa.accepts(""));
    EXPECT_FALSE(nfa.accepts("a"));
    EXPECT_FALSE(nfa.accepts("b"));
    EXPECT_FALSE(nfa.accepts("aab"));
}

// ============================================================
// 11. Comprehensive complex expression
// ============================================================

TEST(ThompsonConstructorTest, HandlesComplexExpression) {
    const NFA nfa = buildNFA("(a|b)*(c|d)+");

    // Any sequence of a/b, followed by at least one c/d.
    EXPECT_TRUE(nfa.accepts("c"));
    EXPECT_TRUE(nfa.accepts("d"));
    EXPECT_TRUE(nfa.accepts("ac"));
    EXPECT_TRUE(nfa.accepts("bd"));
    EXPECT_TRUE(nfa.accepts("abc"));
    EXPECT_TRUE(nfa.accepts("abbdc"));
    EXPECT_TRUE(nfa.accepts("bbccdd"));

    EXPECT_FALSE(nfa.accepts(""));
    EXPECT_FALSE(nfa.accepts("a"));
    EXPECT_FALSE(nfa.accepts("ab"));
    EXPECT_FALSE(nfa.accepts("ca"));
    EXPECT_FALSE(nfa.accepts("cba"));
    EXPECT_FALSE(nfa.accepts("abcx"));
}

// ============================================================
// 12. Independent constructions
// ============================================================

TEST(ThompsonConstructorTest, EachConstructionStartsFromStateZero) {
    const NFA first = buildNFA("a");
    const NFA second = buildNFA("b");

    EXPECT_EQ(first.getStartState(), 0);
    EXPECT_EQ(second.getStartState(), 0);

    expectDestinations(first, 0, 'a', StateSet{1});
    expectDestinations(second, 0, 'b', StateSet{1});

    EXPECT_TRUE(first.accepts("a"));
    EXPECT_FALSE(first.accepts("b"));

    EXPECT_TRUE(second.accepts("b"));
    EXPECT_FALSE(second.accepts("a"));
}

// ============================================================
// 13. Invalid ASTs
// ============================================================

TEST(ThompsonConstructorTest, RejectsNullAst) {
    EXPECT_THROW(
        ThompsonConstructor::construct(
            static_cast<const RegexNode*>(nullptr)
        ),
        std::invalid_argument
    );
}

TEST(ThompsonConstructorTest, RejectsConcatenationWithoutChildren) {
    const RegexNode root(RegexNodeType::Concatenation);

    EXPECT_THROW(
        ThompsonConstructor::construct(root),
        std::invalid_argument
    );
}

TEST(ThompsonConstructorTest, RejectsAlternationWithoutChildren) {
    const RegexNode root(RegexNodeType::Alternation);

    EXPECT_THROW(
        ThompsonConstructor::construct(root),
        std::invalid_argument
    );
}

TEST(ThompsonConstructorTest, RejectsKleeneStarWithoutChild) {
    const RegexNode root(RegexNodeType::KleeneStar);

    EXPECT_THROW(
        ThompsonConstructor::construct(root),
        std::invalid_argument
    );
}

TEST(ThompsonConstructorTest, RejectsPositiveClosureWithoutChild) {
    const RegexNode root(RegexNodeType::PositiveClosure);

    EXPECT_THROW(
        ThompsonConstructor::construct(root),
        std::invalid_argument
    );
}

TEST(ThompsonConstructorTest, RejectsUnaryNodeWithTwoChildren) {
    RegexNode root(RegexNodeType::KleeneStar);

    root.left = std::make_unique<RegexNode>(
        RegexNodeType::Symbol
    );
    root.left->symbol = 'a';

    root.right = std::make_unique<RegexNode>(
        RegexNodeType::Symbol
    );
    root.right->symbol = 'b';

    EXPECT_THROW(
        ThompsonConstructor::construct(root),
        std::invalid_argument
    );
}
