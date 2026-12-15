#include "grammar/GrammarTransformer.h"

#include "grammar/Production.h"
#include "grammar/Symbol.h"

#include <algorithm>
#include <cstddef>
#include <span>
#include <sstream>
#include <unordered_set>
#include <utility>
#include <vector>

namespace {

template <typename T>
void pushUnique(std::vector<T>& items, T value) {
    if (!std::ranges::contains(items, value)) {
        items.push_back(std::move(value));
    }
}

/// Non-terminals reachable from the start symbol or from any of @p extra_roots.
std::unordered_set<Symbol> reachableNonTerminals(
    const Grammar& grammar, const std::vector<Symbol>& extra_roots = {}) {
    std::unordered_set<Symbol> reachable;
    std::vector<Symbol> queue;

    if (grammar.hasStartSymbol()) {
        reachable.insert(grammar.getStartSymbol());
        queue.push_back(grammar.getStartSymbol());
    }
    for (const Symbol& root : extra_roots) {
        if (grammar.hasNonTerminal(root) && reachable.insert(root).second) {
            queue.push_back(root);
        }
    }

    for (std::size_t idx = 0; idx < queue.size(); ++idx) {
        const Symbol current = queue[idx];
        for (const Production& prod : grammar.getProductionsFor(current)) {
            for (const Symbol& sym : prod.rhs) {
                if (sym.isNonTerminal() && reachable.insert(sym).second) {
                    queue.push_back(sym);
                }
            }
        }
    }
    return reachable;
}

/// Non-terminals of @p grammar that its start symbol cannot reach.
std::vector<Symbol> unreachableNonTerminals(const Grammar& grammar) {
    const std::unordered_set<Symbol> reachable = reachableNonTerminals(grammar);
    std::vector<Symbol> result;
    for (const Symbol& nt : grammar.getNonTerminals()) {
        if (!reachable.contains(nt)) {
            result.push_back(nt);
        }
    }
    return result;
}

/// Removes the non-terminals that substitution made unreachable. Rules the user wrote that
/// were already unreachable in the input (@p input_unreachable) are kept, together with
/// everything they reach, so their own left recursion is still eliminated and shown.
void removeUnreachableNonTerminals(Grammar& grammar, const std::vector<Symbol>& input_unreachable) {
    if (!grammar.hasStartSymbol()) {
        return;
    }

    const Symbol& start = grammar.getStartSymbol();
    const std::unordered_set<Symbol> reachable = reachableNonTerminals(grammar, input_unreachable);

    const std::vector<Symbol> all_non_terminals = grammar.getNonTerminals();
    for (const Symbol& nt : all_non_terminals) {
        if (nt != start && !reachable.contains(nt)) {
            grammar.removeNonTerminal(nt);
        }
    }
}

std::size_t longestCommonPrefixLength(const std::vector<Production>& group) {
    if (group.empty()) {
        return 0;
    }

    std::size_t prefix_len = group.front().rhs.size();
    const auto& first_rhs = group.front().rhs;
    for (std::size_t i = 1; i < group.size(); ++i) {
        const auto& other_rhs = group[i].rhs;
        const std::size_t limit = std::min(prefix_len, other_rhs.size());
        std::size_t matched = 0;
        while (matched < limit && first_rhs[matched] == other_rhs[matched]) {
            ++matched;
        }
        prefix_len = matched;
    }
    return prefix_len;
}

std::string formatTerminal(const std::string& name) {
    std::string out = "'";
    for (const char c : name) {
        if (c == '\'' || c == '\\') {
            out.push_back('\\');
        }
        out.push_back(c);
    }
    out.push_back('\'');
    return out;
}

std::string formatRhs(const Production& production) {
    if (production.isEpsilon()) {
        return "\\L";
    }

    std::string out;
    for (std::size_t i = 0; i < production.rhs.size(); ++i) {
        if (i > 0) {
            out.push_back(' ');
        }
        const Symbol& sym = production.rhs[i];
        if (sym.isTerminal()) {
            out += formatTerminal(sym.name);
        } else {
            out += sym.name;
        }
    }
    return out;
}

struct TrackedSymbol {
    Symbol symbol;
    std::vector<Symbol> ancestors;

    bool operator==(const TrackedSymbol&) const = default;
};

using TrackedRhs = std::vector<TrackedSymbol>;

std::unordered_set<Symbol> computeNullableNonTerminals(const Grammar& grammar) {
    std::unordered_set<Symbol> nullable;
    bool changed = true;
    while (changed) {
        changed = false;
        for (const Symbol& nt : grammar.getNonTerminals()) {
            if (nullable.contains(nt)) {
                continue;
            }
            for (const Production& prod : grammar.getProductionsFor(nt)) {
                const bool all_nullable = std::ranges::all_of(
                    prod.rhs,
                    [&](const Symbol& sym) {
                        return sym.isEpsilon() ||
                               (sym.isNonTerminal() && nullable.contains(sym));
                    });
                if (all_nullable) {
                    nullable.insert(nt);
                    changed = true;
                    break;
                }
            }
        }
    }
    return nullable;
}

bool hidesRecursionOrEarlier(
    const TrackedRhs& rhs,
    const Symbol& ai,
    const std::span<const Symbol> earlier_non_terminals,
    const std::unordered_set<Symbol>& nullable_non_terminals
) {
    if (rhs.size() < 2) {
        return false;
    }
    const Symbol& front = rhs.front().symbol;
    if (!front.isNonTerminal() ||
        front == ai ||
        !nullable_non_terminals.contains(front) ||
        std::ranges::contains(rhs.front().ancestors, front)) {
        return false;
    }

    for (std::size_t idx = 1; idx < rhs.size(); ++idx) {
        const Symbol& sym = rhs[idx].symbol;
        if (sym == ai || std::ranges::contains(earlier_non_terminals, sym)) {
            return true;
        }
        if (!sym.isNonTerminal() || !nullable_non_terminals.contains(sym)) {
            return false;
        }
    }
    return false;
}

std::vector<Production> expandEarlierNonTerminals(
    const Symbol& ai,
    const std::vector<Production>& initial_prods,
    const std::span<const Symbol> earlier_non_terminals,
    const std::unordered_set<Symbol>& nullable_non_terminals,
    const Grammar& grammar
) {
    std::vector<TrackedRhs> working;
    working.reserve(initial_prods.size());
    for (const Production& prod : initial_prods) {
        TrackedRhs tracked;
        tracked.reserve(prod.rhs.size());
        for (const Symbol& sym : prod.rhs) {
            tracked.push_back({sym, {}});
        }
        pushUnique(working, std::move(tracked));
    }

    const auto can_expand = [&](const TrackedRhs& rhs) {
        if (rhs.empty()) {
            return false;
        }
        const Symbol& front = rhs.front().symbol;
        if (!front.isNonTerminal() || std::ranges::contains(rhs.front().ancestors, front)) {
            return false;
        }
        return std::ranges::contains(earlier_non_terminals, front) ||
               hidesRecursionOrEarlier(rhs, ai, earlier_non_terminals, nullable_non_terminals);
    };

    while (std::ranges::any_of(working, can_expand)) {
        std::vector<TrackedRhs> next_working;
        for (const TrackedRhs& rhs : working) {
            if (!can_expand(rhs)) {
                pushUnique(next_working, rhs);
                continue;
            }

            const Symbol& aj = rhs.front().symbol;
            std::vector<Symbol> child_ancestors = rhs.front().ancestors;
            child_ancestors.push_back(aj);

            for (const Production& aj_prod : grammar.getProductionsFor(aj)) {
                TrackedRhs expanded_rhs;
                expanded_rhs.reserve(aj_prod.rhs.size() + rhs.size() - 1);
                for (const Symbol& sym : aj_prod.rhs) {
                    expanded_rhs.push_back({sym, child_ancestors});
                }
                expanded_rhs.insert(expanded_rhs.end(), rhs.begin() + 1, rhs.end());
                pushUnique(next_working, std::move(expanded_rhs));
            }
        }
        working = std::move(next_working);
    }

    std::vector<Production> result;
    result.reserve(working.size());
    for (const TrackedRhs& rhs : working) {
        std::vector<Symbol> plain_rhs;
        plain_rhs.reserve(rhs.size());
        for (const TrackedSymbol& tracked : rhs) {
            plain_rhs.push_back(tracked.symbol);
        }
        pushUnique(result, Production(ai, std::move(plain_rhs)));
    }
    return result;
}

}

Grammar eliminateLeftRecursion(const Grammar& grammar) {
    Grammar result = grammar;
    const std::vector<Symbol> input_unreachable = unreachableNonTerminals(grammar);
    if (!result.hasStartSymbol()) {
        return result;
    }

    std::vector<Symbol> ordered_non_terminals;
    for (const Symbol& nt : result.getNonTerminals()) {
        if (!result.getProductionsFor(nt).empty()) {
            ordered_non_terminals.push_back(nt);
        }
    }

    for (std::size_t i = 0; i < ordered_non_terminals.size(); ++i) {
        const Symbol& ai = ordered_non_terminals[i];
        const std::span<const Symbol> earlier(ordered_non_terminals.data(), i);
        const std::unordered_set<Symbol> nullable_non_terminals =
            computeNullableNonTerminals(result);
        const std::vector<Production> current_prods = expandEarlierNonTerminals(
            ai,
            result.getProductionsFor(ai),
            earlier,
            nullable_non_terminals,
            result);

        std::vector<std::vector<Symbol>> recursive_suffixes;
        std::vector<Production> non_recursive;
        for (const Production& prod : current_prods) {
            if (!prod.rhs.empty() && prod.rhs.front() == ai) {
                std::vector<Symbol> alpha(prod.rhs.begin() + 1, prod.rhs.end());
                if (!alpha.empty()) {
                    pushUnique(recursive_suffixes, std::move(alpha));
                }
            } else {
                pushUnique(non_recursive, prod);
            }
        }

        if (recursive_suffixes.empty()) {
            result.setProductions(ai, std::move(non_recursive));
        } else if (non_recursive.empty()) {
            result.setProductions(ai, {});
        } else {
            const Symbol ai_prime = result.makeUniqueNonTerminal(ai.name);

            std::vector<Production> new_ai_prods;
            new_ai_prods.reserve(non_recursive.size());
            for (const Production& prod : non_recursive) {
                std::vector<Symbol> rhs = prod.rhs;
                rhs.push_back(ai_prime);
                new_ai_prods.emplace_back(ai, std::move(rhs));
            }

            std::vector<Production> ai_prime_prods;
            ai_prime_prods.reserve(recursive_suffixes.size() + 1);
            for (const std::vector<Symbol>& alpha : recursive_suffixes) {
                std::vector<Symbol> rhs = alpha;
                rhs.push_back(ai_prime);
                ai_prime_prods.emplace_back(ai_prime, std::move(rhs));
            }
            ai_prime_prods.emplace_back(ai_prime, std::vector<Symbol>{});

            result.setProductions(ai, std::move(new_ai_prods));
            result.setProductions(ai_prime, std::move(ai_prime_prods));
        }
    }

    removeUnreachableNonTerminals(result, input_unreachable);
    return result;
}

Grammar leftFactor(const Grammar& grammar) {
    Grammar result = grammar;
    if (!result.hasStartSymbol()) {
        return result;
    }

    bool changed = true;
    while (changed) {
        changed = false;
        const std::vector<Symbol> non_terminals = result.getNonTerminals();

        for (const Symbol& nt : non_terminals) {
            const std::vector<Production> prods = result.getProductionsFor(nt);
            if (prods.size() < 2) {
                continue;
            }

            std::vector<Symbol> handled_firsts;
            std::vector<Production> new_nt_prods;
            std::vector<std::pair<Symbol, std::vector<Production>>> new_prime_rules;
            bool nt_changed = false;

            for (const Production& prod : prods) {
                if (prod.isEpsilon()) {
                    pushUnique(new_nt_prods, prod);
                    continue;
                }

                const Symbol& first = prod.rhs.front();
                if (std::ranges::contains(handled_firsts, first)) {
                    continue;
                }
                handled_firsts.push_back(first);

                std::vector<Production> group;
                for (const Production& candidate : prods) {
                    if (!candidate.isEpsilon() && candidate.rhs.front() == first) {
                        group.push_back(candidate);
                    }
                }

                if (group.size() == 1) {
                    pushUnique(new_nt_prods, group.front());
                    continue;
                }

                const std::size_t prefix_len = longestCommonPrefixLength(group);
                const Symbol nt_prime = result.makeUniqueNonTerminal(nt.name);

                std::vector<Symbol> factored_rhs(
                    group.front().rhs.begin(),
                    group.front().rhs.begin() + static_cast<std::ptrdiff_t>(prefix_len));
                factored_rhs.push_back(nt_prime);
                pushUnique(new_nt_prods, Production(nt, std::move(factored_rhs)));

                std::vector<Production> prime_prods;
                for (const Production& member : group) {
                    std::vector<Symbol> suffix(
                        member.rhs.begin() + static_cast<std::ptrdiff_t>(prefix_len),
                        member.rhs.end());
                    pushUnique(prime_prods, Production(nt_prime, std::move(suffix)));
                }

                new_prime_rules.emplace_back(nt_prime, std::move(prime_prods));
                nt_changed = true;
                changed = true;
            }

            if (nt_changed) {
                result.setProductions(nt, std::move(new_nt_prods));
                for (auto& [prime_sym, prime_prods] : new_prime_rules) {
                    result.setProductions(prime_sym, std::move(prime_prods));
                }
            }
        }
    }

    return result;
}

Grammar transformGrammar(const Grammar& grammar) {
    return leftFactor(eliminateLeftRecursion(grammar));
}

std::string formatGrammar(const Grammar& grammar) {
    std::ostringstream out;
    for (const Symbol& lhs : grammar.getNonTerminals()) {
        const std::vector<Production>& prods = grammar.getProductionsFor(lhs);
        if (prods.empty()) {
            continue;
        }
        out << "# " << lhs.name << " = ";
        for (std::size_t i = 0; i < prods.size(); ++i) {
            if (i > 0) {
                out << " | ";
            }
            out << formatRhs(prods[i]);
        }
        out << '\n';
    }
    return out.str();
}
