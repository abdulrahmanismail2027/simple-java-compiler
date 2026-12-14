cmake_minimum_required(VERSION 3.25)
project(simple_java_compiler)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED True)

include_directories(include)

add_library(core
        src/core/SymbolTable.cpp
)

add_library(grammar
        src/grammar/FirstFollow.cpp
        src/grammar/Grammar.cpp
        src/grammar/GrammarTransformer.cpp
        src/grammar/ParseTable.cpp
        src/grammar/ParseTableBuilder.cpp
        src/grammar/Production.cpp
)

add_library(io
        src/io/RuleParser.cpp
        src/io/CFGParser.cpp
)
target_link_libraries(io PUBLIC grammar)

add_library(regex
        src/regex/RegexParser.cpp
        src/regex/RegexPreprocessor.cpp
)

add_library(automata
        src/automata/DFATransitionTable.cpp
        src/automata/NFATransitionTable.cpp
        src/automata/NFA.cpp
        src/automata/DFA.cpp
        src/automata/DFAMinimizer.cpp
        src/automata/FA.cpp
        src/automata/ThompsonConstructor.cpp
        src/automata/LexerNFAFactory.cpp
)

add_library(lexer
        src/lexer/Lexer.cpp
)
target_link_libraries(lexer PUBLIC core automata io regex)

add_library(parser
        src/parser/PredictiveParser.cpp
)
target_link_libraries(parser PUBLIC core grammar lexer)

add_executable(lexer_main src/lexer/main.cpp)
target_link_libraries(lexer_main PRIVATE core io automata regex)

add_executable(parser_main src/parser/main.cpp)
target_link_libraries(parser_main PRIVATE core grammar io automata regex lexer parser)

include(FetchContent)
FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/5376968f6948923e2411081fd9372e71a59d8e77.zip
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

enable_testing()

add_executable(unit_tests
        tests/automata/test_DFAConstruction.cpp
        tests/automata/test_DFAMinimization.cpp
        tests/grammar/test_FirstFollow.cpp
        tests/grammar/test_Grammar.cpp
        tests/grammar/test_GrammarTransformer.cpp
        tests/grammar/test_ParseTable.cpp
        tests/grammar/test_ParseTableBuilder.cpp
        tests/io/test_CFGParser.cpp
        tests/io/test_RuleParser.cpp
        tests/parser/test_PredictiveParser.cpp
        tests/regex/test_RegexParser.cpp
        tests/automata/test_ThompsonConstruction.cpp
)

target_link_libraries(unit_tests PRIVATE core grammar io automata regex lexer parser gtest_main)

include(GoogleTest)
gtest_discover_tests(unit_tests)
 