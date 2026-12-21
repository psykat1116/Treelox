/**
 * @file main.cpp
 * @brief Command-line entry point.
 *
 * Usage:
 * @code
 * lox <filename>            # run a program (same as `lox run <filename>`)
 * lox tokenize <filename>   # print the tokens
 * lox parse <filename>      # print the expression tree
 * lox evaluate <filename>   # print the expression's value
 * lox run <filename>        # run a program (statements)
 * @endcode
 */
#include "ast/AstPrinter.hpp"
#include "interpreter/Interpreter.hpp"
#include "parser/Parser.hpp"
#include "resolver/Resolver.hpp"
#include "lexer/Scanner.hpp"
#include "lexer/Token.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

/// @name Exit codes (as in the book, following sysexits.h)
/// @{
constexpr int EXIT_USAGE = 1;       ///< Bad command line or unreadable file.
constexpr int EXIT_DATA_ERROR = 65; ///< The source had a lexical or syntax error.
constexpr int EXIT_RUNTIME_ERROR = 70; ///< Evaluation failed, e.g. `-"hi"`.
/// @}

/**
 * @brief Reads a whole file into a string.
 *
 * Prints an error and exits with #EXIT_USAGE if the file cannot be opened.
 *
 * @param filename Path to the file.
 * @return The file's contents.
 */
static std::string readFile(const std::string &filename)
{
    std::ifstream file(filename);
    if (!file.is_open())
    {
        std::cerr << "Error reading file: " << filename << std::endl;
        std::exit(EXIT_USAGE);
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

/**
 * @brief Runs the `tokenize` command: prints every token, one per line, to stdout.
 * @param filename Path to the Lox source file.
 * @return 0 on success, #EXIT_DATA_ERROR if any lexical error was reported.
 */
static int runTokenize(const std::string &filename)
{
    Scanner scanner(readFile(filename));
    std::vector<Token> tokens = scanner.scanTokens();

    for (const Token &token : tokens)
        std::cout << toString(token) << std::endl;

    return scanner.hadError() ? EXIT_DATA_ERROR : 0;
}

/**
 * @brief Runs the `parse` command: prints the expression tree, e.g. `(+ 2.0 3.0)`.
 *
 * Pipeline: source -> Scanner -> tokens -> Parser -> Expr tree -> AstPrinter.
 *
 * @param filename Path to the Lox source file.
 * @return 0 on success, #EXIT_DATA_ERROR on a lexical or syntax error.
 */
static int runParse(const std::string &filename)
{
    Scanner scanner(readFile(filename));
    std::vector<Token> tokens = scanner.scanTokens();

    Parser parser(std::move(tokens));
    ExprPtr expr = parser.parse();

    if (scanner.hadError() || parser.hadError())
        return EXIT_DATA_ERROR;

    std::cout << AstPrinter().print(*expr) << std::endl;
    return 0;
}

/**
 * @brief Runs the `evaluate` command: prints the expression's value, e.g. `5`.
 *
 * Pipeline: source -> Scanner -> tokens -> Parser -> Expr tree -> Interpreter.
 *
 * @param filename Path to the Lox source file.
 * @return 0 on success, #EXIT_DATA_ERROR on a lexical or syntax error,
 * #EXIT_RUNTIME_ERROR on a runtime error.
 */
static int runEvaluate(const std::string &filename)
{
    Scanner scanner(readFile(filename));
    std::vector<Token> tokens = scanner.scanTokens();

    Parser parser(std::move(tokens));
    ExprPtr expr = parser.parse();

    if (scanner.hadError() || parser.hadError())
        return EXIT_DATA_ERROR;

    Interpreter interpreter;
    interpreter.interpret(*expr);
    return interpreter.hadRuntimeError() ? EXIT_RUNTIME_ERROR : 0;
}

/**
 * @brief Runs the `run` command: executes a whole program, e.g. `print 1 + 2;`.
 *
 * Pipeline: source -> Scanner -> tokens -> Parser -> statements -> Resolver -> Interpreter.
 * Nothing runs if there is any lexical, syntax or resolution error.
 *
 * @param filename Path to the Lox source file.
 * @return 0 on success, #EXIT_DATA_ERROR on a lexical or syntax error,
 * #EXIT_RUNTIME_ERROR on a runtime error.
 */
static int runProgram(const std::string &filename)
{
    Scanner scanner(readFile(filename));
    std::vector<Token> tokens = scanner.scanTokens();

    Parser parser(std::move(tokens));
    Program program = parser.parseProgram();

    if (scanner.hadError() || parser.hadError())
        return EXIT_DATA_ERROR;

    Interpreter interpreter;

    // Static pass: binds variable uses to scopes and finds errors like
    // `return` at top level. Its errors are compile errors, like syntax errors.
    Resolver resolver(interpreter);
    resolver.resolve(program);
    if (resolver.hadError())
        return EXIT_DATA_ERROR;

    interpreter.interpret(program);
    return interpreter.hadRuntimeError() ? EXIT_RUNTIME_ERROR : 0;
}

/**
 * @brief Program entry point.
 * @param argc Argument count.
 * @param argv Arguments: either a source file alone (run it), or a command followed by a source file.
 * @return The exit code of the command, or #EXIT_USAGE on bad usage.
 */
int main(int argc, char *argv[])
{
    std::cout << std::unitbuf;
    std::cerr << std::unitbuf;

    if (argc == 2)
        return runProgram(argv[1]);

    if (argc != 3)
    {
        std::cerr << "Usage: lox [tokenize|parse|evaluate|run] <filename>" << std::endl;
        return EXIT_USAGE;
    }

    const std::string command = argv[1];
    if (command == "tokenize")
        return runTokenize(argv[2]);
    if (command == "parse")
        return runParse(argv[2]);
    if (command == "evaluate")
        return runEvaluate(argv[2]);
    if (command == "run")
        return runProgram(argv[2]);

    std::cerr << "Unknown command: " << command << std::endl;
    return EXIT_USAGE;
}
