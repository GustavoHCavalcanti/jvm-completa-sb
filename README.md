# JVM em C++

Trabalho de Software Básico (CIC0104, UnB, 2026/2, turma do prof. Marcelo Ladeira).
Grupo: Gustavo H. A. Cavalcanti, Pedro Henrique Barcellos e Vitor Amorim Mello.

O programa lê arquivos `.class` e tem dois modos:

```
jvm --viewer arquivo.class                              leitor-exibidor (Entrega 1)
jvm --interpreter <diretório> <ClassePrincipal> [args]   executa o main da classe
jvm --interpreter caminho/ClassePrincipal.class [args]   mesma coisa, passando o arquivo
```

No modo interpretador as outras classes do programa são lidas do mesmo diretório da classe principal.
Roda bytecode Java 2, 6 e 8.

## Compilar

Só precisa do GCC, com C++11.

Windows 10/11, no terminal **MSYS2 UCRT64** (instalar uma vez com `pacman -S --needed mingw-w64-ucrt-x86_64-gcc make`):

```
make
./jvm.exe --interpreter tests/exemplos_professor fatorial
```

Sem make, uma linha só:

```
g++ -std=c++11 -Wall -Wextra -Wpedantic -O2 -Iinclude src/*.cpp -static -o jvm.exe
```

Linux: `make` e depois `./jvm --interpreter ...`. O `-static` só é usado no Windows.

## Onde está cada coisa

| Arquivo | O que faz |
|---|---|
| `src/main.cpp` | lê a linha de comando e escolhe o modo |
| `include/classfile.hpp`, `src/classfile.cpp` | leitor do `.class` (pool de constantes, campos, métodos, atributos) |
| `src/viewer.cpp` | exibidor: mostra o que o leitor montou e os mnemônicos do bytecode |
| `include/runtime.hpp` | estruturas da JVM: classe, método, objeto, frame |
| `src/vm.cpp` | área de métodos, heap, pilha de frames, laço do interpretador e exceções |
| `src/instructions.cpp` | uma função para cada instrução (ou família de instruções) |
| `src/natives.cpp` | partes da biblioteca Java simuladas em C++ (`println`, `String`, `StringBuilder`, `Math`...) |

## O que não foi implementado

- `invokedynamic`, usado por lambdas. Com `javac --release 8` a concatenação de strings usa `StringBuilder` e funciona normalmente.
- Threads: `monitorenter` e `monitorexit` só conferem a referência.
- Coletor de lixo.
- Classes da biblioteca Java fora das simuladas, como coleções, `Scanner` e `String.format`.

## Testes

```
make test
```

Compara a saída da nossa JVM com a do `java` em programas de `tests/interpreter` e nos `.class` que o professor passou (`tests/exemplos_professor`), e testa o exibidor com arquivos montados byte a byte. Precisa de Python 3 e de um JDK.

`make cppcheck` faz a análise estática e `make sanitize` compila com AddressSanitizer e UBSan para a análise dinâmica.

## Documentação

`make site` gera em `site/html` uma página para cada função, com objetivo, parâmetros, o que a função faz e o diagrama de quem chama quem. Precisa do Doxygen e do Graphviz.
