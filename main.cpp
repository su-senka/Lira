#include "lexer.hpp"
#include "parser.hpp"
#include "compiler.hpp"
#include "vm.hpp"

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>

using namespace lira;

static std::string read_file(const std::string& path) {
    std::ifstream file(path);
    if (!file) {
        std::cerr << "Error: Could not open file '" << path << "'\n";
        std::exit(1);
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

static void print_value(const Value& v) {
    if (auto d = std::get_if<double>(&v)) {
        // Print whole numbers without a decimal point or scientific notation.
        double val = *d;
        long long as_int = static_cast<long long>(val);
        if (val == static_cast<double>(as_int)) {
            std::cout << as_int;
        } else {
            std::cout << val;
        }
    } else if (auto b = std::get_if<bool>(&v)) {
        std::cout << (*b ? "true" : "false");
    } else if (auto s = std::get_if<std::string>(&v)) {
        std::cout << *s;
    } else {
        std::cout << "nil";
    }
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: lira <script.li>\n";
        return 1;
    }
    std::string source = read_file(argv[1]);

    Lexer lex(source);
    auto tokens = lex.scan_all();

    Parser parser(tokens);
    auto ast = parser.parse();

    Compiler comp;
    auto functions = comp.compile(ast);

    VM vm(std::move(functions));
    print_value(vm.run());

    return 0;
}
