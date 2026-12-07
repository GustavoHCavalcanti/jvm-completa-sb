#include "classfile.hpp"
#include "runtime.hpp"
#include <exception>
#include <iostream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
namespace {
// O programa escreve em UTF-8, mas o console do Windows usa outra página de código por padrão.
// Sem console (saída redirecionada ou terminal mintty), as chamadas não têm efeito.
class ConsoleUtf8 {
public:
    ConsoleUtf8() : previous_(GetConsoleOutputCP()) { SetConsoleOutputCP(CP_UTF8); }
    ~ConsoleUtf8() {
        std::cout.flush();
        if (previous_) SetConsoleOutputCP(previous_);
    }
private:
    UINT previous_;
};
}
#endif

namespace {
/**
 * @brief Mostra como usar o programa.
 * @return 2 (código de erro de uso)
 */
int usage() {
    std::cerr << "Uso:\n"
                 "  jvm --viewer arquivo.class\n"
                 "  jvm --interpreter <diretório> <ClassePrincipal> [argumentos]\n"
                 "  jvm --interpreter caminho/ClassePrincipal.class [argumentos]\n";
    return 2;
}
}

/**
 * @brief Lê a linha de comando e escolhe o modo: --viewer (Entrega 1) ou --interpreter.
 *
 * --interpreter aceita `<diretório> <Classe>` ou o caminho do .class da classe principal; o que vier depois vai para o String[] args do programa.
 * @param argc quantidade de argumentos
 * @param argv argumentos
 * @return código de saída
 */
int main(int argc, char** argv) {
#ifdef _WIN32
    ConsoleUtf8 consoleUtf8;
#endif
    std::ios::sync_with_stdio(false);
    if (argc < 3) return usage();
    std::string mode = argv[1];
    try {
        if (mode == "--viewer" || mode == "-viewer") {
            if (argc != 3) return usage();
            jvm::ClassFile cf(argv[2]);
            cf.display(std::cout);
            return 0;
        }
        if (mode == "--interpreter" || mode == "-interpreter") {
            std::string dir, cls;
            int first;
            std::string a = argv[2];
            if (a.size() > 6 && a.compare(a.size() - 6, 6, ".class") == 0) {
                size_t slash = a.find_last_of("/\\");
                dir = slash == std::string::npos ? "." : a.substr(0, slash);
                cls = a.substr(slash == std::string::npos ? 0 : slash + 1);
                cls.resize(cls.size() - 6);
                first = 3;
            } else {
                if (argc < 4) return usage();
                dir = a;
                cls = argv[3];
                for (char& c : cls) if (c == '.') c = '/';
                first = 4;
            }
            std::vector<std::string> args(argv + first, argv + argc);
            return jvm::runInterpreter(dir, cls, args);
        }
    } catch (const std::exception& e) {
        std::cout.flush();
        std::cerr << "Erro: " << e.what() << "\n";
        return 1;
    }
    return usage();
}
