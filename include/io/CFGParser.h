#pragma once

#include "grammar/Grammar.h"

#include <istream>
#include <string>
#include <string_view>

class CFGParser {
    std::string file_path;

public:
    explicit CFGParser(std::string path);

    [[nodiscard]] Grammar parse() const;
    [[nodiscard]] static Grammar parseString(std::string_view content);
    [[nodiscard]] static Grammar parseStream(std::istream& input);
};
