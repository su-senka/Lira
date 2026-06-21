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
        std::cerr << "error: could not open file '" << path << "'\n";
        std::exit(1);
    }
    std::stringstream buf;
    buf << file.rdbuf();
    return buf.str();
}

static void print_value(const Value& v) {
    if (auto d = std::get_if<double>(&v)) {
        double val = *d;
        long long as_int = static_cast<long long>(val);
        if (val == static_cast<double>(as_int))
            std::cout << as_int;
        else
            std::cout << val;
    } else if (auto b = std::get_if<bool>(&v)) {
        std::cout << (*b ? "true" : "false");
    } else if (auto s = std::get_if<std::string>(&v)) {
        std::cout << *s;
    } else {
        std::cout << "nil";
    }
}

static std::vector<Function> compile_source(const std::string& source) {
    Lexer lex(source);
    auto tokens = lex.scan_all();
    Parser parser(tokens);
    auto ast = parser.parse();
    if (parser.had_error())
        throw std::runtime_error("parse error");
    Compiler comp;
    return comp.compile(ast);
}

static int cmd_run(const std::string& path) {
    try {
        std::string source = read_file(path);
        VM vm(compile_source(source));
        Value result = vm.run();
        print_value(result);
        std::cout << '\n';
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 1;
    }
}

static int cmd_check(const std::string& path) {
    try {
        std::string source = read_file(path);
        compile_source(source);
        std::cout << path << ": OK\n";
        return 0;
    } catch (const std::runtime_error& e) {
        // Parse/compile errors already print details; only add context if meaningful.
        std::string msg = e.what();
        if (msg != "parse error")
            std::cerr << path << ": " << msg << '\n';
        return 1;
    }
}

static int cmd_repl() {
    std::cout << "Lira REPL (Ctrl+D to exit)\n";
    std::string line;
    while (true) {
        std::cout << "> " << std::flush;
        if (!std::getline(std::cin, line)) break;
        if (line.empty()) continue;

        try {
            // Allow expression input without trailing semicolon.
            std::string src = line;
            if (!src.empty() && src.back() != ';' && src.back() != '}')
                src += ';';
            VM vm(compile_source(src));
            Value result = vm.run();
            // Suppress nil — produced by statements like `let x = 5;`
            if (!std::holds_alternative<std::monostate>(result)) {
                print_value(result);
                std::cout << '\n';
            }
        } catch (const std::exception& e) {
            std::cerr << "error: " << e.what() << '\n';
        }
    }
    std::cout << '\n';
    return 0;
}

static void print_usage() {
    std::cout <<
        "Usage: lira <command> [args]\n"
        "\n"
        "Commands:\n"
        "  run <file>    Run a Lira script\n"
        "  check <file>  Parse and compile without running\n"
        "  repl          Start the interactive REPL\n"
        "  help          Show this message\n";
}

int main(int argc, char** argv) {
    if (argc < 2) {
        print_usage();
        return 1;
    }

    std::string cmd = argv[1];

    if (cmd == "run") {
        if (argc < 3) { std::cerr << "error: 'run' requires a file argument\n"; return 1; }
        return cmd_run(argv[2]);
    }
    if (cmd == "check") {
        if (argc < 3) { std::cerr << "error: 'check' requires a file argument\n"; return 1; }
        return cmd_check(argv[2]);
    }
    if (cmd == "repl") {
        return cmd_repl();
    }
    if (cmd == "help" || cmd == "--help" || cmd == "-h") {
        print_usage();
        return 0;
    }

    std::cerr << "error: unknown command '" << cmd << "'\n\n";
    print_usage();
    return 1;
}
