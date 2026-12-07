# JVM em C++ {#mainpage}

Trabalho de Software Básico (CIC0104, UnB, 2026/2). Grupo: Gustavo H. A. Cavalcanti, Pedro Henrique Barcellos e Vitor Amorim Mello.

- `jvm --viewer arquivo.class`: leitor-exibidor (Entrega 1).
- `jvm --interpreter <diretório> <ClassePrincipal> [args]`: executa o `main` da classe, lendo os `.class` do diretório.

## Como as funções conversam

![Fluxo do interpretador](fluxo.svg)

1. main() lê a linha de comando e chama runInterpreter().
2. Vm::runMain() carrega a classe principal com Vm::loadClass(), que usa o leitor da Entrega 1 (jvm::ClassFile).
3. Vm::run() é o laço do interpretador: pega o opcode do frame do topo e chama `table[opcode]`, montada em Vm::buildTable().
4. As instruções de chamada (invokeOp()) acham o método com Vm::findMethod() e chamam Vm::invoke(), que cria um frame com Vm::pushFrame() ou executa uma função simulada em C++ (Vm::registerNatives()).
5. Uma exceção Java vira jvm::JavaThrow no C++, e Vm::unwind() procura o catch na tabela de exceções de cada frame.

## Estruturas de dados

| Estrutura | Parte da JVM | O que guarda |
|---|---|---|
| jvm::Slot | | valor de 32 bits; long e double usam dois |
| jvm::RuntimeClass | área de métodos | nome, superclasse, interfaces, métodos, posição de cada campo, campos static |
| jvm::Method | área de métodos | bytecode, max_stack, max_locals, tabela de exceções |
| jvm::Object | heap | campos do objeto (os herdados primeiro), ou tipo, length e dados do array, ou o texto da String |
| jvm::Frame | pilha de frames | método, ponteiro para o pool de constantes da classe, pc, variáveis locais e pilha de operandos |
| `Vm::heap` | heap | vetor de objetos; a posição é a referência e 0 é null |
| `Vm::classes` | área de métodos | nome da classe para a ficha dela |
| `Vm::table` | execução | 256 ponteiros de função, um por opcode |

## Biblioteca Java

Da API Java só a classe Object pode ser usada, então o resto é simulado em C++ no natives.cpp: `print` e `println`, String, StringBuilder, StringBuffer, Math, Integer, Long, Double, Float, Character, Boolean, Throwable com as exceções da JVM, Enum e `System.arraycopy`.

## Não implementado

- `invokedynamic` (lambdas).
- Threads: `monitorenter` e `monitorexit` só conferem a referência.
- Coletor de lixo.
