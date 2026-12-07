# Atividades do grupo

Grupo 10 - Gustavo H. A. Cavalcanti (222034109), Pedro Henrique Barcellos (251031936) e Vitor Amorim Mello (231037048).

## Entrega 1 - Leitor-exibidor

- **Gustavo:** criou o repositório e fez o leitor-exibidor. Testou no Mac.
- **Pedro:** testou a compilação e a execução no Windows.
- **Vitor:** fez os slides da apresentação.

## Entrega 2 - Projeto lógico

- **Gustavo:** tomou as decisões do projeto (slots de 32 bits, heap como vetor, tabela de 256 funções) e fez os slides.
- **Pedro:** apresentou a parte de estruturas de dados.
- **Vitor:** fez a parte de atividades dos slides.

## Entrega final - JVM

- **Gustavo:** instruções e a tabela de 256 funções (instructions.cpp). Slides, roteiro, vídeo e envio da entrega.
- **Pedro:** linha de comando (main.cpp, com as flags e a pasta dos .class), pilha de frames e laço do interpretador, incluindo o tratamento de exceções, e a biblioteca simulada (println, String e StringBuilder).
- **Vitor:** área de métodos e heap (carregar as classes, criar objetos e arrays), testes comparando com o java, testes no Windows e no Mac e o site no Doxygen.

## Compilador

GCC com `-std=c++11 -Wall -Wextra -Wpedantic -O2`, sem nenhum aviso. Testado com GCC 13.3 no Linux e com MinGW-w64 GCC 13 gerando o `jvm.exe` para Windows.

## Bytecodes não implementados

Dos 202 opcodes da JVM 8, só o `invokedynamic` (0xBA) não foi implementado. Ele aparece em lambdas, que ficaram fora do escopo.

`monitorenter` e `monitorexit` existem, mas como não há threads eles só conferem se a referência não é null.
