#pragma once

#include "grammar/Grammar.h"

#include <istream>
#include <string>
#include <string_view>

/**
 * @brief Parses context-free grammars in the `# LHS = RHS` format into a Grammar.
 *
 * Syntax rules:
 * - Each production rule starts with `#` (`# LHS = RHS`) and may span multiple lines.
 * - Alternatives are separated by `|`; single-quoted tokens (`'id'`) are terminals
 *   (supporting `\` escapes); standalone `\L` represents epsilon.
 */
class CFGParser {
    std::string file_path;

public:
    /// Creates a parser bound to the CFG file at @p path.
    explicit CFGParser(std::string path);

    /**
     * @brief Opens and parses the configured CFG file.
     * @throws std::runtime_error If the file cannot be opened or contains syntax errors.
     */
    [[nodiscard]] Grammar parse() const;

    /**
     * @brief Parses CFG rules directly from an in-memory string.
     * @throws std::runtime_error On empty input or syntax errors.
     */
    [[nodiscard]] static Grammar parseString(std::string_view content);

    /**
     * @brief Parses CFG rules from an input stream.
     * @throws std::runtime_error On stream failure, empty input, or syntax errors.
     */
    [[nodiscard]] static Grammar parseStream(std::istream& input);
};
