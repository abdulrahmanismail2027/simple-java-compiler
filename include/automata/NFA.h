#pragma once
#include <set>
#include <vector>

#include "automata/FA.h"
#include "automata/NFATransitionTable.h"

class NFA : public FA {
    NFATransitionTable transition_table;

public:
    using FA::FA;

    void addTransition(int from_state, char input, int to_state) override;

    [[nodiscard]] bool accepts(std::string_view input) const override;

    [[nodiscard]] std::set<int> epsilonClosure(std::set<int> states) const;

    [[nodiscard]] const NFATransitionTable &getTable() const;

    static NFA combine(const std::vector<NFA>& nfas);
};
