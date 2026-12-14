#pragma once

#include "grammar/Grammar.h"

#include <string>

[[nodiscard]] Grammar eliminateLeftRecursion(const Grammar& grammar);
[[nodiscard]] Grammar leftFactor(const Grammar& grammar);
[[nodiscard]] Grammar transformGrammar(const Grammar& grammar);
[[nodiscard]] std::string formatGrammar(const Grammar& grammar); 
