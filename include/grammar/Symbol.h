#pragma once

#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>

/// Kind of symbol appearing in a context-free grammar or parsing table.
enum class SymbolType : std::uint8_t {
    Terminal,    ///< Token class emitted by the lexer (e.g., "id", "int", ";").
    NonTerminal, ///< Grammar variable (e.g., "STATEMENT", "EXPRESSION").
    Epsilon,     ///< Empty string symbol (\L).
    EndOfInput,  ///< End-of-input marker ($).
};

/// A grammar symbol identified by its name and SymbolType.
struct Symbol {
    std::string name;
    SymbolType type = SymbolType::Terminal;

    Symbol() = default;
    Symbol(std::string symbol_name, const SymbolType symbol_type)
        : name(std::move(symbol_name)), type(symbol_type) {}

    [[nodiscard]] bool isTerminal() const { return type == SymbolType::Terminal; }
    [[nodiscard]] bool isNonTerminal() const { return type == SymbolType::NonTerminal; }
    [[nodiscard]] bool isEpsilon() const { return type == SymbolType::Epsilon; }
    [[nodiscard]] bool isEndOfInput() const { return type == SymbolType::EndOfInput; }

    /// Creates a terminal symbol matching a lexer token class.
    [[nodiscard]] static Symbol terminal(std::string name) {
        return {std::move(name), SymbolType::Terminal};
    }

    /// Creates a non-terminal grammar symbol.
    [[nodiscard]] static Symbol nonTerminal(std::string name) {
        return {std::move(name), SymbolType::NonTerminal};
    }

    /// Returns the canonical epsilon symbol (\L).
    [[nodiscard]] static Symbol epsilon() {
        return {"\\L", SymbolType::Epsilon};
    }

    /// Returns the canonical end-of-input marker ($).
    [[nodiscard]] static Symbol endOfInput() {
        return {"$", SymbolType::EndOfInput};
    }

    auto operator<=>(const Symbol&) const = default;
};

/// Hash specialization allowing Symbol to be stored in unordered containers.
template <>
struct std::hash<Symbol> {
    std::size_t operator()(const Symbol& symbol) const noexcept {
        constexpr auto kHashCombineMagic = 0x9e3779b97f4a7c15ULL;
        constexpr unsigned int kLeftShift = 6U;
        constexpr unsigned int kRightShift = 2U;

        const std::size_t h1 = std::hash<std::string>{}(symbol.name);
        const std::size_t h2 = std::hash<std::uint8_t>{}(static_cast<std::uint8_t>(symbol.type));
        const std::size_t mixed = h2 + kHashCombineMagic + (h1 << kLeftShift) + (h1 >> kRightShift);
        return h1 ^ mixed;
    }
};
