// Uma função por instrução (ou por família de instruções parecidas).
// Cada uma lê os seus operandos, faz o trabalho e avança o pc.
#include "runtime.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>

namespace jvm {
namespace instr {

/**
 * @brief Lê um operando de 2 bytes do bytecode.
 * @param f frame
 * @param at posição no código
 * @return o valor sem sinal
 */
uint16_t u2(const Frame& f, uint32_t at) { return uint16_t((f.code[at] << 8) | f.code[at + 1]); }
/**
 * @brief Lê um operando de 2 bytes com sinal (deslocamento de desvio).
 * @param f frame
 * @param at posição no código
 * @return o valor com sinal
 */
int16_t s2(const Frame& f, uint32_t at) { return int16_t(u2(f, at)); }
/**
 * @brief Lê um operando de 4 bytes com sinal (switch e goto_w).
 * @param f frame
 * @param at posição no código
 * @return o valor com sinal
 */
int32_t s4(const Frame& f, uint32_t at) { return int32_t((uint32_t(u2(f, at)) << 16) | u2(f, at + 2)); }
/**
 * @brief Lê o opcode da instrução atual.
 * @param f frame
 * @return o opcode
 */
uint8_t opcode(const Frame& f) { return f.code[f.pc]; }

/**
 * @brief Converte float/double para int com as regras do Java (f2i, d2i).
 * @param v valor
 * @return NaN vira 0; fora da faixa satura em MIN/MAX
 */
int32_t toInt(double v) {
    if (std::isnan(v)) return 0;
    if (v >= 2147483647.0) return std::numeric_limits<int32_t>::max();
    if (v <= -2147483648.0) return std::numeric_limits<int32_t>::min();
    return int32_t(v);
}
/**
 * @brief Converte float/double para long com as regras do Java (f2l, d2l).
 * @param v valor
 * @return NaN vira 0; fora da faixa satura em MIN/MAX
 */
int64_t toLong(double v) {
    if (std::isnan(v)) return 0;
    if (v >= 9223372036854775807.0) return std::numeric_limits<int64_t>::max();
    if (v <= -9223372036854775808.0) return std::numeric_limits<int64_t>::min();
    return int64_t(v);
}

/**
 * @brief Posição da tabela para opcode inexistente: para a execução com mensagem de erro.
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void unimplemented(Vm&, Frame& f) {
    throw std::runtime_error("opcode 0x" + std::to_string(opcode(f)) + " não implementado (" +
                             f.method->owner->name + "." + f.method->name + ", pc " + std::to_string(f.pc) + ")");
}

/**
 * @brief nop: não faz nada.
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void nop(Vm&, Frame& f) { f.pc++; }

/**
 * @brief aconst_null, iconst_*, lconst_*, fconst_*, dconst_*: empilha a constante do próprio opcode.
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void constant(Vm&, Frame& f) {
    uint8_t op = opcode(f);
    if (op == 0x01) f.push(0);                                  // aconst_null
    else if (op <= 0x08) f.pushInt(op - 0x03);                   // iconst_m1..iconst_5
    else if (op <= 0x0a) f.pushLong(op - 0x09);                  // lconst_0, lconst_1
    else if (op <= 0x0d) f.pushFloat(float(op - 0x0b));          // fconst_0..2
    else f.pushDouble(double(op - 0x0e));                        // dconst_0, dconst_1
    f.pc++;
}

/**
 * @brief bipush: empilha um byte com sinal como int.
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void bipush(Vm&, Frame& f) { f.pushInt(int8_t(f.code[f.pc + 1])); f.pc += 2; }
/**
 * @brief sipush: empilha um short com sinal como int.
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void sipush(Vm&, Frame& f) { f.pushInt(s2(f, f.pc + 1)); f.pc += 3; }

/**
 * @brief ldc, ldc_w, ldc2_w: empilha uma constante do pool.
 *
 * Integer e Float ocupam 1 slot, Long e Double 2. String cria (ou reaproveita) a String no heap.
 * @param vm máquina virtual (heap, frames e classes)
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void ldc(Vm& vm, Frame& f) {
    uint8_t op = opcode(f);
    uint16_t index = op == 0x12 ? f.code[f.pc + 1] : u2(f, f.pc + 1);
    const ClassFile& cf = *f.cp;
    const CpEntry& e = cf.pool().at(index);
    switch (e.tag) {
        case 3: case 4: f.push(e.bits); break;
        case 5: case 6: f.pushWide(e.wide); break;
        case 8: f.push(vm.intern(toUtf16(cf.utf8(e.a)))); break;
        default: throw std::runtime_error("ldc de constante não suportada (tag " + std::to_string(e.tag) + ")");
    }
    f.pc += op == 0x12 ? 2 : 3;
}

/**
 * @brief Copia uma variável local para a pilha de operandos.
 * @param f frame
 * @param index índice da variável
 * @param kind 0 int, 1 long, 2 float, 3 double, 4 referência
 */
void loadLocal(Frame& f, unsigned index, int kind) {
    f.push(f.locals.at(index));
    if (kind == 1 || kind == 3) f.push(f.locals.at(index + 1));
}
/**
 * @brief Tira um valor da pilha e grava na variável local.
 * @param f frame
 * @param index índice da variável
 * @param kind 0 int, 1 long, 2 float, 3 double, 4 referência
 */
void storeLocal(Frame& f, unsigned index, int kind) {
    if (kind == 1 || kind == 3) f.locals.at(index + 1) = f.pop();
    f.locals.at(index) = f.pop();
}

/**
 * @brief iload, lload, fload, dload, aload e as formas _0 a _3.
 *
 * kind: 0 int, 1 long, 2 float, 3 double, 4 referência
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void load(Vm&, Frame& f) {
    uint8_t op = opcode(f);
    if (op <= 0x19) { loadLocal(f, f.code[f.pc + 1], op - 0x15); f.pc += 2; }
    else { loadLocal(f, unsigned(op - 0x1a) % 4, (op - 0x1a) / 4); f.pc++; }
}

/**
 * @brief istore, lstore, fstore, dstore, astore e as formas _0 a _3.
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void store(Vm&, Frame& f) {
    uint8_t op = opcode(f);
    if (op <= 0x3a) { storeLocal(f, f.code[f.pc + 1], op - 0x36); f.pc += 2; }
    else { storeLocal(f, unsigned(op - 0x3b) % 4, (op - 0x3b) / 4); f.pc++; }
}

/**
 * @brief Confere o índice e devolve o endereço de um elemento de array.
 *
 * Fora de 0 <= índice < length lança ArrayIndexOutOfBoundsException; array null lança NullPointerException.
 * @param vm máquina virtual (heap, frames e classes)
 * @param array referência do array
 * @param index índice
 * @return ponteiro para os bytes do elemento
 */
uint8_t* element(Vm& vm, Ref array, int32_t index) {
    Object& a = vm.obj(array);
    if (index < 0 || index >= a.length)
        vm.throwNew("java/lang/ArrayIndexOutOfBoundsException",
                    "Index " + std::to_string(index) + " out of bounds for length " + std::to_string(a.length));
    return a.data.data() + size_t(index) * size_t(Vm::elementSize(a.type[1]));
}

/**
 * @brief iaload, laload, faload, daload, aaload, baload, caload, saload.
 *
 * Desempilha índice e array e empilha o elemento. byte e short têm extensão de sinal; char não.
 * @param vm máquina virtual (heap, frames e classes)
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void arrayLoad(Vm& vm, Frame& f) {
    uint8_t op = opcode(f);
    int32_t index = f.popInt();
    uint8_t* p = element(vm, f.pop(), index);
    switch (op) {
        case 0x2e: case 0x30: case 0x32: { Slot v; std::memcpy(&v, p, 4); f.push(v); break; }  // iaload faload aaload
        case 0x2f: case 0x31: { uint64_t v; std::memcpy(&v, p, 8); f.pushWide(v); break; }    // laload daload
        case 0x33: f.pushInt(int8_t(*p)); break;                                               // baload
        case 0x34: { uint16_t v; std::memcpy(&v, p, 2); f.pushInt(v); break; }                 // caload
        default: { int16_t v; std::memcpy(&v, p, 2); f.pushInt(v); break; }                    // saload
    }
    f.pc++;
}

/**
 * @brief iastore, lastore, fastore, dastore, aastore, bastore, castore, sastore.
 * @param vm máquina virtual (heap, frames e classes)
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void arrayStore(Vm& vm, Frame& f) {
    uint8_t op = opcode(f);
    if (op == 0x50 || op == 0x52) {  // lastore dastore
        uint64_t v = bitsOf(f.popLong());
        int32_t index = f.popInt();
        std::memcpy(element(vm, f.pop(), index), &v, 8);
    } else {
        Slot v = f.pop();
        int32_t index = f.popInt();
        uint8_t* p = element(vm, f.pop(), index);
        if (op == 0x54) *p = uint8_t(v);                                       // bastore
        else if (op == 0x55 || op == 0x56) { uint16_t s = uint16_t(v); std::memcpy(p, &s, 2); }  // castore sastore
        else std::memcpy(p, &v, 4);
    }
    f.pc++;
}

/**
 * @brief pop, pop2, dup, dup_x1, dup_x2, dup2, dup2_x1, dup2_x2, swap.
 *
 * Como long e double ocupam 2 slots, as formas da especificação ficam corretas operando direto em slots.
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void stackOp(Vm&, Frame& f) {
    std::vector<Slot>& s = f.stack;
    size_t n = s.size();
    switch (opcode(f)) {
        case 0x57: s.pop_back(); break;                                              // pop
        case 0x58: s.resize(n - 2); break;                                           // pop2
        case 0x59: { Slot a = s[n - 1]; s.push_back(a); break; }                     // dup
        case 0x5a: { Slot a = s[n - 1]; s.insert(s.end() - 2, a); break; }           // dup_x1
        case 0x5b: { Slot a = s[n - 1]; s.insert(s.end() - 3, a); break; }           // dup_x2
        case 0x5c: { Slot a = s[n - 2], b = s[n - 1]; s.push_back(a); s.push_back(b); break; }  // dup2
        case 0x5d: { Slot a = s[n - 2], b = s[n - 1]; s.insert(s.end() - 3, {a, b}); break; }  // dup2_x1
        case 0x5e: { Slot a = s[n - 2], b = s[n - 1]; s.insert(s.end() - 4, {a, b}); break; }  // dup2_x2
        default: std::swap(s[n - 1], s[n - 2]); break;                              // swap
    }
    f.pc++;
}

/**
 * @brief Aritmética e lógica de int: iadd, isub, imul, idiv, irem, ineg, ishl, ishr, iushr, iand, ior, ixor.
 *
 * Soma, subtração e multiplicação usam aritmética sem sinal para ter o mesmo estouro do Java. Divisão por zero lança ArithmeticException; MIN / -1 dá MIN.
 * @param vm máquina virtual (heap, frames e classes)
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void intMath(Vm& vm, Frame& f) {
    uint8_t op = opcode(f);
    if (op == 0x74) { f.push(Slot(0) - f.pop()); f.pc++; return; }  // ineg
    int32_t b = f.popInt(), a = f.popInt();
    uint32_t ua = uint32_t(a), ub = uint32_t(b);
    switch (op) {
        case 0x60: f.push(ua + ub); break;
        case 0x64: f.push(ua - ub); break;
        case 0x68: f.push(ua * ub); break;
        case 0x6c: case 0x70:
            if (b == 0) vm.throwNew("java/lang/ArithmeticException", "/ by zero");
            if (a == std::numeric_limits<int32_t>::min() && b == -1) f.pushInt(op == 0x6c ? a : 0);
            else f.pushInt(op == 0x6c ? a / b : a % b);
            break;
        case 0x78: f.push(ua << (b & 31)); break;
        case 0x7a: f.pushInt(a >> (b & 31)); break;
        case 0x7c: f.push(ua >> (b & 31)); break;
        case 0x7e: f.push(ua & ub); break;
        case 0x80: f.push(ua | ub); break;
        default: f.push(ua ^ ub); break;
    }
    f.pc++;
}

/**
 * @brief Aritmética e lógica de long: ladd, lsub, lmul, ldiv, lrem, lneg, lshl, lshr, lushr, land, lor, lxor.
 *
 * Nos shifts a distância é um int e só os 6 bits baixos valem.
 * @param vm máquina virtual (heap, frames e classes)
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void longMath(Vm& vm, Frame& f) {
    uint8_t op = opcode(f);
    if (op == 0x75) { f.pushWide(uint64_t(0) - bitsOf(f.popLong())); f.pc++; return; }  // lneg
    if (op == 0x79 || op == 0x7b || op == 0x7d) {  // shifts: a distância é int
        int32_t shift = f.popInt() & 63;
        int64_t a = f.popLong();
        if (op == 0x79) f.pushWide(bitsOf(a) << shift);
        else if (op == 0x7b) f.pushLong(a >> shift);
        else f.pushWide(bitsOf(a) >> shift);
        f.pc++;
        return;
    }
    int64_t b = f.popLong(), a = f.popLong();
    uint64_t ua = bitsOf(a), ub = bitsOf(b);
    switch (op) {
        case 0x61: f.pushWide(ua + ub); break;
        case 0x65: f.pushWide(ua - ub); break;
        case 0x69: f.pushWide(ua * ub); break;
        case 0x6d: case 0x71:
            if (b == 0) vm.throwNew("java/lang/ArithmeticException", "/ by zero");
            if (a == std::numeric_limits<int64_t>::min() && b == -1) f.pushLong(op == 0x6d ? a : 0);
            else f.pushLong(op == 0x6d ? a / b : a % b);
            break;
        case 0x7f: f.pushWide(ua & ub); break;
        case 0x81: f.pushWide(ua | ub); break;
        default: f.pushWide(ua ^ ub); break;
    }
    f.pc++;
}

/**
 * @brief fadd, fsub, fmul, fdiv, frem, fneg.
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void floatMath(Vm&, Frame& f) {
    uint8_t op = opcode(f);
    if (op == 0x76) { f.pushFloat(-f.popFloat()); f.pc++; return; }
    float b = f.popFloat(), a = f.popFloat();
    switch (op) {
        case 0x62: f.pushFloat(a + b); break;
        case 0x66: f.pushFloat(a - b); break;
        case 0x6a: f.pushFloat(a * b); break;
        case 0x6e: f.pushFloat(a / b); break;
        default: f.pushFloat(std::fmod(a, b)); break;
    }
    f.pc++;
}

/**
 * @brief dadd, dsub, dmul, ddiv, drem, dneg.
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void doubleMath(Vm&, Frame& f) {
    uint8_t op = opcode(f);
    if (op == 0x77) { f.pushDouble(-f.popDouble()); f.pc++; return; }
    double b = f.popDouble(), a = f.popDouble();
    switch (op) {
        case 0x63: f.pushDouble(a + b); break;
        case 0x67: f.pushDouble(a - b); break;
        case 0x6b: f.pushDouble(a * b); break;
        case 0x6f: f.pushDouble(a / b); break;
        default: f.pushDouble(std::fmod(a, b)); break;
    }
    f.pc++;
}

/**
 * @brief iinc: soma uma constante de 8 bits a uma variável local int.
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void iinc(Vm&, Frame& f) {
    Slot& v = f.locals.at(f.code[f.pc + 1]);
    v = Slot(v + uint32_t(int32_t(int8_t(f.code[f.pc + 2]))));
    f.pc += 3;
}

/**
 * @brief Conversões i2l, i2f, i2d, l2i, l2f, l2d, f2i, f2l, f2d, d2i, d2l, d2f, i2b, i2c, i2s.
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void convert(Vm&, Frame& f) {
    switch (opcode(f)) {
        case 0x85: f.pushLong(f.popInt()); break;                    // i2l
        case 0x86: f.pushFloat(float(f.popInt())); break;            // i2f
        case 0x87: f.pushDouble(f.popInt()); break;                  // i2d
        case 0x88: f.push(Slot(bitsOf(f.popLong()))); break;         // l2i
        case 0x89: f.pushFloat(float(f.popLong())); break;           // l2f
        case 0x8a: f.pushDouble(double(f.popLong())); break;         // l2d
        case 0x8b: f.pushInt(toInt(f.popFloat())); break;            // f2i
        case 0x8c: f.pushLong(toLong(f.popFloat())); break;          // f2l
        case 0x8d: f.pushDouble(f.popFloat()); break;                // f2d
        case 0x8e: f.pushInt(toInt(f.popDouble())); break;           // d2i
        case 0x8f: f.pushLong(toLong(f.popDouble())); break;         // d2l
        case 0x90: f.pushFloat(float(f.popDouble())); break;         // d2f
        case 0x91: f.pushInt(int8_t(f.pop())); break;                // i2b
        case 0x92: f.pushInt(uint16_t(f.pop())); break;              // i2c
        default: f.pushInt(int16_t(f.pop())); break;                 // i2s
    }
    f.pc++;
}

/**
 * @brief lcmp, fcmpl, fcmpg, dcmpl, dcmpg: empilha -1, 0 ou 1.
 *
 * Com NaN, as formas *l empilham -1 e as *g empilham 1.
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void compare(Vm&, Frame& f) {
    uint8_t op = opcode(f);
    int result;
    if (op == 0x94) {
        int64_t b = f.popLong(), a = f.popLong();
        result = a < b ? -1 : (a > b ? 1 : 0);
    } else {
        double b, a;
        if (op <= 0x96) { b = f.popFloat(); a = f.popFloat(); }
        else { b = f.popDouble(); a = f.popDouble(); }
        if (std::isnan(a) || std::isnan(b)) result = (op == 0x95 || op == 0x97) ? -1 : 1;  // *cmpl / *cmpg
        else result = a < b ? -1 : (a > b ? 1 : 0);
    }
    f.pushInt(result);
    f.pc++;
}

/**
 * @brief Desvios condicionais: if<cond>, if_icmp<cond>, if_acmp<cond>, ifnull, ifnonnull.
 *
 * Se a condição vale, soma ao pc o deslocamento de 16 bits; senão avança 3 bytes.
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void branch(Vm&, Frame& f) {
    uint8_t op = opcode(f);
    bool jump;
    if (op >= 0x99 && op <= 0x9e) {
        int32_t v = f.popInt();
        const bool r[] = {v == 0, v != 0, v < 0, v >= 0, v > 0, v <= 0};
        jump = r[op - 0x99];
    } else if (op >= 0x9f && op <= 0xa4) {
        int32_t b = f.popInt(), a = f.popInt();
        const bool r[] = {a == b, a != b, a < b, a >= b, a > b, a <= b};
        jump = r[op - 0x9f];
    } else if (op == 0xa5 || op == 0xa6) {
        Slot b = f.pop(), a = f.pop();
        jump = (a == b) == (op == 0xa5);
    } else {
        jump = (f.pop() == 0) == (op == 0xc6);  // ifnull / ifnonnull
    }
    f.pc = jump ? uint32_t(int32_t(f.pc) + s2(f, f.pc + 1)) : f.pc + 3;
}

/**
 * @brief goto, goto_w, jsr, jsr_w.
 *
 * jsr empilha o endereço da instrução seguinte (usado pelo finally em bytecode Java 2).
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void jump(Vm&, Frame& f) {
    uint8_t op = opcode(f);
    bool wide = op == 0xc8 || op == 0xc9;
    int32_t offset = wide ? s4(f, f.pc + 1) : s2(f, f.pc + 1);
    if (op == 0xa8 || op == 0xc9) f.push(f.pc + (wide ? 5 : 3));  // jsr: empilha o endereço de retorno
    f.pc = uint32_t(int32_t(f.pc) + offset);
}

/**
 * @brief ret: volta para o endereço guardado na variável local (par do jsr).
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void ret(Vm&, Frame& f) { f.pc = f.locals.at(f.code[f.pc + 1]); }

/**
 * @brief tableswitch: switch com casos seguidos.
 *
 * Os operandos começam alinhados em 4 bytes. Se a chave está entre low e high, usa a posição key - low da tabela; senão o default.
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void tableswitch(Vm&, Frame& f) {
    uint32_t p = (f.pc + 4) & ~3u;
    int32_t def = s4(f, p), low = s4(f, p + 4), high = s4(f, p + 8);
    int32_t key = f.popInt();
    int32_t offset = (key < low || key > high) ? def : s4(f, p + 12 + 4 * uint32_t(key - low));
    f.pc = uint32_t(int32_t(f.pc) + offset);
}

/**
 * @brief lookupswitch: switch com casos esparsos (pares chave/deslocamento).
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void lookupswitch(Vm&, Frame& f) {
    uint32_t p = (f.pc + 4) & ~3u;
    int32_t offset = s4(f, p), pairs = s4(f, p + 4);
    int32_t key = f.popInt();
    for (int32_t i = 0; i < pairs; ++i)
        if (s4(f, p + 8 + 8 * uint32_t(i)) == key) { offset = s4(f, p + 12 + 8 * uint32_t(i)); break; }
    f.pc = uint32_t(int32_t(f.pc) + offset);
}

/**
 * @brief ireturn, lreturn, freturn, dreturn, areturn, return.
 *
 * Tira o valor do frame, remove o frame e empilha o valor no frame de quem chamou. Se a chamada veio do C++ (callJava), guarda o valor em retval.
 * @param vm máquina virtual (heap, frames e classes)
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void returnOp(Vm& vm, Frame& f) {
    uint8_t op = opcode(f);
    int w = op == 0xb1 ? 0 : (op == 0xad || op == 0xaf ? 2 : 1);
    Slot v[2] = {0, 0};
    for (int i = w - 1; i >= 0; --i) v[i] = f.pop();
    vm.frames.pop_back();
    if (vm.frames.size() > vm.bases.back()) {
        Frame& caller = *vm.frames.back();
        for (int i = 0; i < w; ++i) caller.push(v[i]);
    } else {
        vm.retval.assign(v, v + w);
    }
}

/**
 * @brief getstatic: empilha um campo static.
 *
 * System.out e System.err viram objetos PrintStream simulados. Nos outros casos, inicializa a classe e lê o campo.
 * @param vm máquina virtual (heap, frames e classes)
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void getstatic(Vm& vm, Frame& f) {
    MemberRef& r = const_cast<MemberRef&>(vm.memberRef(f.method->owner, u2(f, f.pc + 1)));
    if (r.cls == "java/lang/System" && (r.name == "out" || r.name == "err")) {
        Ref& stream = r.name == "out" ? vm.outRef : vm.errRef;
        if (!stream) {
            stream = vm.newInstance(vm.classes.at("java/io/PrintStream").get());
            vm.heap[stream]->fields[0] = r.name == "out" ? 1 : 2;
        }
        f.push(stream);
    } else {
        for (Slot s : vm.staticField(r)) f.push(s);
    }
    f.pc += 3;
}

/**
 * @brief putstatic: grava um campo static.
 * @param vm máquina virtual (heap, frames e classes)
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void putstatic(Vm& vm, Frame& f) {
    MemberRef& r = const_cast<MemberRef&>(vm.memberRef(f.method->owner, u2(f, f.pc + 1)));
    std::vector<Slot>& slots = vm.staticField(r);
    for (size_t i = slots.size(); i-- > 0;) slots[i] = f.pop();
    f.pc += 3;
}

/**
 * @brief getfield: desempilha o objeto e empilha o campo.
 * @param vm máquina virtual (heap, frames e classes)
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void getfield(Vm& vm, Frame& f) {
    const MemberRef& r = vm.memberRef(f.method->owner, u2(f, f.pc + 1));
    int offset = vm.fieldOffset(r);
    Object& o = vm.obj(f.pop());
    f.push(o.fields.at(size_t(offset)));
    if (widthOf(r.ret) == 2) f.push(o.fields.at(size_t(offset) + 1));
    f.pc += 3;
}

/**
 * @brief putfield: desempilha valor e objeto e grava o campo.
 * @param vm máquina virtual (heap, frames e classes)
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void putfield(Vm& vm, Frame& f) {
    const MemberRef& r = vm.memberRef(f.method->owner, u2(f, f.pc + 1));
    int offset = vm.fieldOffset(r);
    Slot hi = widthOf(r.ret) == 2 ? f.pop() : 0;
    Slot lo = f.pop();
    Object& o = vm.obj(f.pop());
    o.fields.at(size_t(offset)) = lo;
    if (widthOf(r.ret) == 2) o.fields.at(size_t(offset) + 1) = hi;
    f.pc += 3;
}

/**
 * @brief Copia um array (clone() chamado em array).
 * @param vm máquina virtual (heap, frames e classes)
 * @param r array
 * @return o array novo
 */
Ref cloneArray(Vm& vm, Ref r) {
    Object& a = vm.obj(r);
    Ref copy = vm.newArray(a.type, a.length);
    vm.heap[copy]->data = vm.heap[r]->data;
    return copy;
}

/**
 * @brief invokevirtual, invokespecial, invokestatic, invokeinterface.
 *
 * invokestatic inicializa a classe e procura o método nela. invokespecial (construtor, private, super) procura a partir da classe da referência. invokevirtual e invokeinterface procuram a partir da classe real do objeto, o que dá o polimorfismo. Depois chama Vm::invoke.
 * @param vm máquina virtual (heap, frames e classes)
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void invokeOp(Vm& vm, Frame& f) {
    uint8_t op = opcode(f);
    const MemberRef& r = vm.memberRef(f.method->owner, u2(f, f.pc + 1));
    uint32_t next = f.pc + (op == 0xb9 ? 5 : 3);
    int argSlots = r.argSlots + (op == 0xb8 ? 0 : 1);
    Target t;
    if (op == 0xb8) {                                    // invokestatic
        RuntimeClass* c = vm.loadClass(r.cls);
        vm.initClass(c);
        t = vm.findMethod(c, r.name, r.desc);
    } else {
        Ref self = f.stack.at(f.stack.size() - size_t(argSlots));
        Object& o = vm.obj(self);                        // null aqui vira NullPointerException
        if (op == 0xb7) {                                // invokespecial: construtor, private e super
            t = vm.findMethod(vm.loadClass(r.cls), r.name, r.desc);
        } else if (o.kind == Object::ARRAY && r.name == "clone") {
            f.pop();
            f.push(cloneArray(vm, self));
            f.pc = next;
            return;
        } else {                                         // invokevirtual / invokeinterface: classe real do objeto
            t = vm.findMethod(o.cls, r.name, r.desc);
        }
    }
    if (!t.found())
        throw std::runtime_error("método não suportado pela JVM: " + dotted(r.cls) + "." + r.name + r.desc);
    f.pc = next;
    vm.invoke(f, t, argSlots);
}

/**
 * @brief invokedynamic (lambdas): não implementado, para com erro.
 */
void invokedynamic(Vm&, Frame&) {
    throw std::runtime_error("invokedynamic (lambdas do Java 8) não é suportado por esta JVM");
}

/**
 * @brief new: carrega e inicializa a classe e empilha um objeto novo com campos zerados.
 * @param vm máquina virtual (heap, frames e classes)
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void newObject(Vm& vm, Frame& f) {
    RuntimeClass* c = vm.loadClass(vm.classNameAt(f.method->owner, u2(f, f.pc + 1)));
    if (c->isInterface || c->isAbstract) vm.throwNew("java/lang/InstantiationError", dotted(c->name));
    vm.initClass(c);
    f.push(vm.newInstance(c));
    f.pc += 3;
}

/**
 * @brief newarray: cria array de tipo primitivo.
 * @param vm máquina virtual (heap, frames e classes)
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void newarray(Vm& vm, Frame& f) {
    static const char types[] = "ZCFDBSIJ";  // atype 4..11
    uint8_t atype = f.code[f.pc + 1];
    if (atype < 4 || atype > 11) throw std::runtime_error("newarray com tipo inválido");
    f.push(vm.newArray(std::string("[") + types[atype - 4], f.popInt()));
    f.pc += 2;
}

/**
 * @brief Monta o descritor de um array de um tipo.
 * @param component nome da classe ou descritor de array
 * @return o descritor, por exemplo [Ljava/lang/String;
 */
std::string arrayOf(const std::string& component) {
    return "[" + (component[0] == '[' ? component : "L" + component + ";");
}

/**
 * @brief anewarray: cria array de referências.
 * @param vm máquina virtual (heap, frames e classes)
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void anewarray(Vm& vm, Frame& f) {
    std::string type = arrayOf(vm.classNameAt(f.method->owner, u2(f, f.pc + 1)));
    f.push(vm.newArray(type, f.popInt()));
    f.pc += 3;
}

/**
 * @brief Cria um array de várias dimensões recursivamente.
 *
 * int[2][3] é um array de 2 referências, cada uma para um int[3].
 * @param vm máquina virtual (heap, frames e classes)
 * @param type descritor
 * @param counts tamanho de cada dimensão
 * @param level dimensão atual
 * @return a referência do array
 */
Ref multiArray(Vm& vm, const std::string& type, const std::vector<int32_t>& counts, size_t level) {
    Ref r = vm.newArray(type, counts[level]);
    if (level + 1 < counts.size()) {
        for (int32_t i = 0; i < counts[level]; ++i) {
            Ref sub = multiArray(vm, type.substr(1), counts, level + 1);
            std::memcpy(&vm.heap[r]->data[size_t(i) * 4], &sub, 4);
        }
    }
    return r;
}

/**
 * @brief multianewarray: cria array de várias dimensões.
 * @param vm máquina virtual (heap, frames e classes)
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void multianewarray(Vm& vm, Frame& f) {
    std::string type = vm.classNameAt(f.method->owner, u2(f, f.pc + 1));
    std::vector<int32_t> counts(f.code[f.pc + 3]);
    for (size_t i = counts.size(); i-- > 0;) counts[i] = f.popInt();
    for (int32_t n : counts)
        if (n < 0) vm.throwNew("java/lang/NegativeArraySizeException", std::to_string(n));
    f.push(multiArray(vm, type, counts, 0));
    f.pc += 4;
}

/**
 * @brief arraylength: empilha o length do cabeçalho do array.
 * @param vm máquina virtual (heap, frames e classes)
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void arraylength(Vm& vm, Frame& f) {
    f.pushInt(vm.obj(f.pop()).length);
    f.pc++;
}

/**
 * @brief athrow: lança o objeto do topo da pilha como exceção.
 * @param vm máquina virtual (heap, frames e classes)
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void athrow(Vm& vm, Frame& f) {
    Ref ex = f.pop();
    vm.obj(ex);
    throw JavaThrow{ex};
}

/**
 * @brief checkcast e instanceof.
 *
 * instanceof empilha 1 ou 0 (null dá 0). checkcast deixa a referência na pilha ou lança ClassCastException; null sempre passa.
 * @param vm máquina virtual (heap, frames e classes)
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void typeCheck(Vm& vm, Frame& f) {
    std::string target = vm.classNameAt(f.method->owner, u2(f, f.pc + 1));
    Ref r = f.pop();
    bool ok = r != 0 && vm.isInstance(r, target);
    if (opcode(f) == 0xc1) {                // instanceof
        f.pushInt(ok ? 1 : 0);
    } else {                                // checkcast: null sempre passa
        if (r && !ok) {
            Object& o = vm.obj(r);
            std::string from = o.kind == Object::ARRAY ? o.type : o.cls->name;
            vm.throwNew("java/lang/ClassCastException",
                        "class " + dotted(from) + " cannot be cast to class " + dotted(target));
        }
        f.push(r);
    }
    f.pc += 3;
}

/**
 * @brief monitorenter e monitorexit: sem threads, só conferem a referência.
 *
 * Sem threads: monitorenter e monitorexit só conferem a referência.
 * @param vm máquina virtual (heap, frames e classes)
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void monitor(Vm& vm, Frame& f) {
    vm.obj(f.pop());
    f.pc++;
}

/**
 * @brief wide: versão de load, store, iinc e ret com índice de 16 bits.
 * @param f frame corrente; a pilha de operandos e o pc são alterados
 */
void wide(Vm&, Frame& f) {
    uint8_t op = f.code[f.pc + 1];
    unsigned index = u2(f, f.pc + 2);
    if (op == 0x84) {
        Slot& v = f.locals.at(index);
        v = Slot(v + uint32_t(int32_t(s2(f, f.pc + 4))));
        f.pc += 6;
        return;
    }
    if (op >= 0x15 && op <= 0x19) loadLocal(f, index, op - 0x15);
    else if (op >= 0x36 && op <= 0x3a) storeLocal(f, index, op - 0x36);
    else if (op == 0xa9) { f.pc = f.locals.at(index); return; }
    else throw std::runtime_error("wide com opcode inválido");
    f.pc += 4;
}

} // namespace instr
using namespace instr;

/**
 * @brief Monta a tabela de despacho: tabela[opcode] = função da instrução.
 *
 * Feita uma vez, no construtor. Opcodes sem função apontam para unimplemented.
 */
void Vm::buildTable() {
    for (Instruction& i : table) i = unimplemented;
    table[0x00] = nop;
    for (int op = 0x01; op <= 0x0f; ++op) table[op] = constant;
    table[0x10] = bipush;
    table[0x11] = sipush;
    table[0x12] = table[0x13] = table[0x14] = ldc;
    for (int op = 0x15; op <= 0x2d; ++op) table[op] = load;
    for (int op = 0x2e; op <= 0x35; ++op) table[op] = arrayLoad;
    for (int op = 0x36; op <= 0x4e; ++op) table[op] = store;
    for (int op = 0x4f; op <= 0x56; ++op) table[op] = arrayStore;
    for (int op = 0x57; op <= 0x5f; ++op) table[op] = stackOp;
    for (int op = 0x60; op <= 0x77; ++op) {
        static const Instruction byType[] = {intMath, longMath, floatMath, doubleMath};
        table[op] = byType[(op - 0x60) % 4];
    }
    for (int op = 0x78; op <= 0x83; ++op) table[op] = (op % 2 == 0) ? intMath : longMath;
    table[0x84] = iinc;
    for (int op = 0x85; op <= 0x93; ++op) table[op] = convert;
    for (int op = 0x94; op <= 0x98; ++op) table[op] = compare;
    for (int op = 0x99; op <= 0xa6; ++op) table[op] = branch;
    table[0xa7] = table[0xa8] = table[0xc8] = table[0xc9] = jump;
    table[0xa9] = ret;
    table[0xaa] = tableswitch;
    table[0xab] = lookupswitch;
    for (int op = 0xac; op <= 0xb1; ++op) table[op] = returnOp;
    table[0xb2] = getstatic;
    table[0xb3] = putstatic;
    table[0xb4] = getfield;
    table[0xb5] = putfield;
    for (int op = 0xb6; op <= 0xb9; ++op) table[op] = invokeOp;
    table[0xba] = invokedynamic;
    table[0xbb] = newObject;
    table[0xbc] = newarray;
    table[0xbd] = anewarray;
    table[0xbe] = arraylength;
    table[0xbf] = athrow;
    table[0xc0] = table[0xc1] = typeCheck;
    table[0xc2] = table[0xc3] = monitor;
    table[0xc4] = wide;
    table[0xc5] = multianewarray;
    table[0xc6] = table[0xc7] = branch;
}

} // namespace jvm
