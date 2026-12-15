#include <gtest/gtest.h>

#include "io/RuleParser.h"
#include "automata/LexerNFAFactory.h"
#include "automata/DFA.h"
#include "automata/NFA.h"

#include <unordered_set>

TEST(DFAConstruction, ConvertsEpsilonTransitionsAndPreservesAcceptPriority) {
    NFA nfa(0);
    nfa.addTransition(0, EPSILON, 1);
    nfa.addTransition(0, EPSILON, 2);
    nfa.addTransition(1, 'a', 1);
    nfa.addTransition(2, 'a', 3);
    nfa.addTransition(3, 'a', 3);
    nfa.addTransition(1, 'b', 4);
    nfa.addAcceptState(AcceptState(1, 2, "first"));
    nfa.addAcceptState(AcceptState(3, 1, "second"));

    const DFA dfa = DFA::fromNFA(nfa);

    EXPECT_EQ(dfa.getStartState(), 0);
    EXPECT_EQ(
        dfa.getTable().getAlphabet(),
        (std::unordered_set{'a', 'b'}));
    EXPECT_EQ(dfa.getTable().getNextState(0, 'a'), 1);
    EXPECT_EQ(dfa.getTable().getNextState(0, 'b'), 2);

    ASSERT_TRUE(dfa.getAcceptStates().contains(0));
    EXPECT_EQ(dfa.getAcceptStates().at(0).token_class, "first");
    ASSERT_TRUE(dfa.getAcceptStates().contains(1));
    EXPECT_EQ(dfa.getAcceptStates().at(1).token_class, "second");
    EXPECT_EQ(dfa.getAcceptStates().at(1).priority, 1);
}

TEST(DFAConstruction, OmitsTransitionsToEmptySubsets) {
    NFA nfa(10);
    nfa.addTransition(10, 'a', 11);
    nfa.addTransition(99, 'b', 100);
    nfa.addAcceptState(AcceptState(11, 0, "letter"));

    const DFA dfa = DFA::fromNFA(nfa);

    const int accepting = dfa.getTable().getNextState(0, 'a');
    ASSERT_GE(accepting, 0);
    EXPECT_EQ(dfa.getTable().getNextState(0, 'b'), -1);
    EXPECT_EQ(dfa.getTable().getNextState(accepting, 'a'), -1);
    EXPECT_EQ(dfa.getTable().getNextState(accepting, 'b'), -1);
    EXPECT_EQ(
        dfa.getTable().getAlphabet(),
        std::unordered_set{'a'});
}

TEST(DFAConstruction, HandlesNFAWithoutTransitionsOrAcceptingStates) {
    const NFA nfa(42);

    const DFA dfa = DFA::fromNFA(nfa);

    EXPECT_EQ(dfa.getStartState(), 0);
    EXPECT_TRUE(dfa.getAcceptStates().empty());
    EXPECT_TRUE(dfa.getTable().getAlphabet().empty());
    EXPECT_EQ(dfa.getTable().getNextState(0, 'a'), -1);
    EXPECT_FALSE(dfa.accepts(""));
    EXPECT_FALSE(dfa.accepts("a"));
}

TEST(DFAConstruction, PreservesAnAcceptingStartStateAndEmptyStringAcceptance) {
    NFA nfa(17);
    nfa.addAcceptState(AcceptState(17, 4, "empty"));

    const DFA dfa = DFA::fromNFA(nfa);

    ASSERT_TRUE(dfa.getAcceptStates().contains(dfa.getStartState()));
    EXPECT_EQ(dfa.getAcceptStates().at(dfa.getStartState()).priority, 4);
    EXPECT_EQ(
        dfa.getAcceptStates().at(dfa.getStartState()).token_class,
        "empty");
    EXPECT_TRUE(dfa.accepts(""));
    EXPECT_FALSE(dfa.accepts("x"));
}

TEST(DFAConstruction, ComputesTransitiveEpsilonClosureWithCycles) {
    NFA nfa(5);
    nfa.addTransition(5, EPSILON, 6);
    nfa.addTransition(6, EPSILON, 7);
    nfa.addTransition(7, EPSILON, 6);
    nfa.addTransition(7, 'x', 8);
    nfa.addAcceptState(AcceptState(8, 0, "x"));

    const DFA dfa = DFA::fromNFA(nfa);

    EXPECT_TRUE(dfa.accepts("x"));
    EXPECT_FALSE(dfa.accepts(""));
    EXPECT_FALSE(dfa.accepts("xx"));
}

TEST(DFAConstruction, AppliesEpsilonClosureAfterEachInputTransition) {
    NFA nfa(0);
    nfa.addTransition(0, 'a', 1);
    nfa.addTransition(1, EPSILON, 2);
    nfa.addTransition(2, 'b', 3);
    nfa.addAcceptState(AcceptState(3, 0, "ab"));

    const DFA dfa = DFA::fromNFA(nfa);

    EXPECT_TRUE(dfa.accepts("ab"));
    EXPECT_FALSE(dfa.accepts("a"));
    EXPECT_FALSE(dfa.accepts("b"));
}

TEST(DFAConstruction, ConvertsSimpleLinearNFAAndRejectsOtherStrings) {
    NFA nfa(0);
    nfa.addTransition(0, 'a', 1);
    nfa.addTransition(1, 'b', 2);
    nfa.addAcceptState(AcceptState(2, 0, "ab"));

    const DFA dfa = DFA::fromNFA(nfa);

    EXPECT_TRUE(dfa.accepts("ab"));
    EXPECT_FALSE(dfa.accepts(""));
    EXPECT_FALSE(dfa.accepts("a"));
    EXPECT_FALSE(dfa.accepts("ba"));
    EXPECT_FALSE(dfa.accepts("abb"));
}

TEST(DFAConstruction, ReusesDFAStateForEquivalentNFAStateSubsets) {
    NFA nfa(0);
    nfa.addTransition(0, 'a', 1);
    nfa.addTransition(0, 'b', 2);
    nfa.addTransition(1, 'c', 3);
    nfa.addTransition(2, 'c', 3);
    nfa.addAcceptState(AcceptState(3, 0, "c"));

    const DFA dfa = DFA::fromNFA(nfa);
    const int after_a = dfa.getTable().getNextState(dfa.getStartState(), 'a');
    const int after_b = dfa.getTable().getNextState(dfa.getStartState(), 'b');

    ASSERT_NE(after_a, after_b);
    const int after_ac = dfa.getTable().getNextState(after_a, 'c');
    const int after_bc = dfa.getTable().getNextState(after_b, 'c');
    EXPECT_EQ(after_ac, after_bc);
    EXPECT_TRUE(dfa.accepts("ac"));
    EXPECT_TRUE(dfa.accepts("bc"));
    EXPECT_FALSE(dfa.accepts("a"));
    EXPECT_FALSE(dfa.accepts("b"));
}

TEST(DFAConstruction, BreaksEqualPriorityTiesByNFAAcceptStateId) {
    NFA nfa(0);
    nfa.addTransition(0, EPSILON, 8);
    nfa.addTransition(0, EPSILON, 3);
    nfa.addAcceptState(AcceptState(8, 2, "higher-id"));
    nfa.addAcceptState(AcceptState(3, 2, "lower-id"));

    const DFA dfa = DFA::fromNFA(nfa);

    ASSERT_TRUE(dfa.getAcceptStates().contains(dfa.getStartState()));
    EXPECT_EQ(
        dfa.getAcceptStates().at(dfa.getStartState()).token_class,
        "lower-id");
    EXPECT_EQ(dfa.getAcceptStates().at(dfa.getStartState()).priority, 2);
}

TEST(DFAConstruction, KeepsUnreachableAcceptStatesOutOfDFA) {
    NFA nfa(0);
    nfa.addTransition(0, 'a', 1);
    nfa.addTransition(50, 'b', 51);
    nfa.addAcceptState(AcceptState(51, 0, "unreachable"));

    const DFA dfa = DFA::fromNFA(nfa);

    EXPECT_FALSE(dfa.accepts("b"));
    EXPECT_TRUE(dfa.getAcceptStates().empty());
}

TEST(DFAConstruction, ReturnsMissingTransitionForEmptySubset) {
    NFA nfa(0);
    nfa.addTransition(0, 'a', 1);
    nfa.addTransition(1, 'b', 2);
    nfa.addAcceptState(AcceptState(2, 0, "ab"));

    const DFA dfa = DFA::fromNFA(nfa);
    const int after_a = dfa.getTable().getNextState(dfa.getStartState(), 'a');

    EXPECT_EQ(dfa.getTable().getNextState(dfa.getStartState(), 'b'), -1);
    EXPECT_EQ(dfa.getTable().getNextState(after_a, 'a'), -1);
    EXPECT_FALSE(dfa.accepts("b"));
    EXPECT_TRUE(dfa.accepts("ab"));
}

TEST(LexerRulesTest, EscapedPunctuationAndRangesOverReservedCharacters) {
    ParsedRules rules;
    rules.keywords = {"a\\}"};
    rules.punctuations = {"\\[", "\\]", "\\("};
    rules.regular_expressions = {{"op", "#-/"}};
    const DFA dfa = DFA::fromNFA(LexerNFAFactory::build(rules)).minimize();

    for (const char* accepted : {"a}", "[", "]", "(", ")", "*", "+", "#", "/"}) {
        EXPECT_TRUE(dfa.accepts(accepted)) << accepted;
    }
    for (const char* rejected : {"\\[", "\\]", "a\\}", "\\", "|"}) {
        EXPECT_FALSE(dfa.accepts(rejected)) << rejected;
    }
}
