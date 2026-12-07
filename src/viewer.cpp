// Exibidor (--viewer): mostra as estruturas lidas do .class, no estilo do jclasslib.
#include "classfile.hpp"

#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>

namespace jvm {
namespace viewer {

/**
 * @brief Escreve um número em hexadecimal, como 0x002A.
 * @param v valor
 * @param width quantidade mínima de dígitos
 * @return o texto
 */
std::string hex(uint64_t v, unsigned width = 0) {
    std::ostringstream out;
    out << "0x" << std::hex << std::uppercase << std::setw(int(width)) << std::setfill('0') << v;
    return out.str();
}

struct Flag {
    uint16_t bit;
    const char* name;
};

/**
 * @brief Converte access_flags em palavras.
 * @param flags valor de access_flags
 * @param kind 0 classe, 1 campo, 2 método (o mesmo bit tem nome diferente em cada caso)
 * @return por exemplo "public static", ou "(none)"
 */
std::string accessText(uint16_t flags, int kind) {
    static const std::vector<Flag> classFlags = {{0x0001, "public"}, {0x0010, "final"}, {0x0020, "super"},
        {0x0200, "interface"}, {0x0400, "abstract"}, {0x1000, "synthetic"}, {0x2000, "annotation"}, {0x4000, "enum"}};
    static const std::vector<Flag> fieldFlags = {{0x0001, "public"}, {0x0002, "private"}, {0x0004, "protected"},
        {0x0008, "static"}, {0x0010, "final"}, {0x0040, "volatile"}, {0x0080, "transient"}, {0x1000, "synthetic"},
        {0x4000, "enum"}};
    static const std::vector<Flag> methodFlags = {{0x0001, "public"}, {0x0002, "private"}, {0x0004, "protected"},
        {0x0008, "static"}, {0x0010, "final"}, {0x0020, "synchronized"}, {0x0040, "bridge"}, {0x0080, "varargs"},
        {0x0100, "native"}, {0x0400, "abstract"}, {0x0800, "strict"}, {0x1000, "synthetic"}};
    const std::vector<Flag>& table = kind == 0 ? classFlags : (kind == 1 ? fieldFlags : methodFlags);
    std::string text;
    for (const Flag& f : table) {
        if (!(flags & f.bit)) continue;
        if (!text.empty()) text += ' ';
        text += f.name;
    }
    return text.empty() ? "(none)" : text;
}

/**
 * @brief Nome da tag de uma entrada do pool.
 * @param tag tag
 * @return por exemplo "Methodref"
 */
const char* tagName(unsigned tag) {
    switch (tag) {
        case 1: return "Utf8";
        case 3: return "Integer";
        case 4: return "Float";
        case 5: return "Long";
        case 6: return "Double";
        case 7: return "Class";
        case 8: return "String";
        case 9: return "Fieldref";
        case 10: return "Methodref";
        case 11: return "InterfaceMethodref";
        case 12: return "NameAndType";
        case 15: return "MethodHandle";
        case 16: return "MethodType";
        case 18: return "InvokeDynamic";
        default: return "Invalid";
    }
}

// Mnemônicos da JVM 8, na posição do opcode.
const char* const opcodeNames[] = {
    "nop", "aconst_null", "iconst_m1", "iconst_0", "iconst_1", "iconst_2", "iconst_3", "iconst_4", "iconst_5",
    "lconst_0", "lconst_1", "fconst_0", "fconst_1", "fconst_2", "dconst_0", "dconst_1", "bipush", "sipush",
    "ldc", "ldc_w", "ldc2_w", "iload", "lload", "fload", "dload", "aload", "iload_0", "iload_1", "iload_2",
    "iload_3", "lload_0", "lload_1", "lload_2", "lload_3", "fload_0", "fload_1", "fload_2", "fload_3",
    "dload_0", "dload_1", "dload_2", "dload_3", "aload_0", "aload_1", "aload_2", "aload_3", "iaload",
    "laload", "faload", "daload", "aaload", "baload", "caload", "saload", "istore", "lstore", "fstore",
    "dstore", "astore", "istore_0", "istore_1", "istore_2", "istore_3", "lstore_0", "lstore_1", "lstore_2",
    "lstore_3", "fstore_0", "fstore_1", "fstore_2", "fstore_3", "dstore_0", "dstore_1", "dstore_2",
    "dstore_3", "astore_0", "astore_1", "astore_2", "astore_3", "iastore", "lastore", "fastore", "dastore",
    "aastore", "bastore", "castore", "sastore", "pop", "pop2", "dup", "dup_x1", "dup_x2", "dup2", "dup2_x1",
    "dup2_x2", "swap", "iadd", "ladd", "fadd", "dadd", "isub", "lsub", "fsub", "dsub", "imul", "lmul",
    "fmul", "dmul", "idiv", "ldiv", "fdiv", "ddiv", "irem", "lrem", "frem", "drem", "ineg", "lneg", "fneg",
    "dneg", "ishl", "lshl", "ishr", "lshr", "iushr", "lushr", "iand", "land", "ior", "lor", "ixor", "lxor",
    "iinc", "i2l", "i2f", "i2d", "l2i", "l2f", "l2d", "f2i", "f2l", "f2d", "d2i", "d2l", "d2f", "i2b", "i2c",
    "i2s", "lcmp", "fcmpl", "fcmpg", "dcmpl", "dcmpg", "ifeq", "ifne", "iflt", "ifge", "ifgt", "ifle",
    "if_icmpeq", "if_icmpne", "if_icmplt", "if_icmpge", "if_icmpgt", "if_icmple", "if_acmpeq", "if_acmpne",
    "goto", "jsr", "ret", "tableswitch", "lookupswitch", "ireturn", "lreturn", "freturn", "dreturn",
    "areturn", "return", "getstatic", "putstatic", "getfield", "putfield", "invokevirtual", "invokespecial",
    "invokestatic", "invokeinterface", "invokedynamic", "new", "newarray", "anewarray", "arraylength",
    "athrow", "checkcast", "instanceof", "monitorenter", "monitorexit", "wide", "multianewarray", "ifnull",
    "ifnonnull", "goto_w", "jsr_w"};
const unsigned lastOpcode = 0xc9;

/**
 * @brief Diz se a instrução tem como operando um índice do pool de constantes.
 * @param op opcode
 * @return true para ldc, getfield, invoke*, new, checkcast...
 */
bool usesConstantPool(uint8_t op) {
    return (op >= 0x12 && op <= 0x14) || (op >= 0xb2 && op <= 0xba) || op == 0xbb || op == 0xbd ||
           op == 0xc0 || op == 0xc1 || op == 0xc5;
}

/**
 * @brief Confere se um atributo foi lido até o último byte.
 * @param r leitor do atributo
 * @param name nome do atributo, para a mensagem de erro
 */
void checkEnd(const ByteReader& r, const std::string& name) {
    if (r.remaining()) throw std::runtime_error("comprimento inválido no atributo " + name);
}

} // namespace viewer
using namespace viewer;

/**
 * @brief Exibe a classe inteira: cabeçalho, pool, flags, hierarquia, campos, métodos e atributos.
 * @param out saída
 */
void ClassFile::display(std::ostream& out) const {
    std::string parent;
    if (superClass_) parent = cpDescription(superClass_);
    else if (cpDescription(thisClass_) == "java/lang/Object") parent = "java/lang/Object (super_class=0)";
    else parent = "<none; zero is reserved for java/lang/Object>";

    out << "ClassFile\n";
    out << "magic: 0xCAFEBABE\n";
    out << "version: " << major_ << '.' << minor_ << " (major=" << major_ << ", minor=" << minor_ << ")\n";
    out << "constant_pool_count: " << pool_.size() << "\n";
    out << "Constant pool:\n";
    printPool(out);
    out << "access_flags: " << hex(flags_, 4) << " (" << accessText(flags_, 0) << ")\n";
    out << "this_class: #" << thisClass_ << " // " << cpDescription(thisClass_) << "\n";
    out << "super_class: #" << superClass_ << " // " << parent << "\n";
    out << "interfaces_count: " << interfaces_.size() << "\n";
    for (uint16_t i : interfaces_) out << "  #" << i << " // " << cpDescription(i) << "\n";
    out << "fields_count: " << fields_.size() << "\n";
    for (const Member& m : fields_) printMember(out, m, true);
    out << "methods_count: " << methods_.size() << "\n";
    for (const Member& m : methods_) printMember(out, m, false);
    out << "attributes_count: " << attributes_.size() << "\n";
    printAttributes(out, attributes_, 2);
}

/**
 * @brief Exibe o pool de constantes: índice, tag, índices referenciados e o valor resolvido.
 * @param out saída
 */
void ClassFile::printPool(std::ostream& out) const {
    for (size_t i = 1; i < pool_.size(); i++) {
        const CpEntry& e = pool_[i];
        out << "  #" << i << " = ";
        if (e.tag == 0) {
            out << "<second slot>\n";
            continue;
        }
        out << tagName(e.tag) << ' ';
        std::string value = cpDescription(uint16_t(i));
        switch (e.tag) {
            case 1: out << quoted(e.text); break;
            case 3: case 4: out << value << " (" << hex(e.bits, 8) << ")"; break;
            case 5: case 6: out << value << " (" << hex(e.wide, 16) << ")"; break;
            case 7: case 8: case 16: out << '#' << e.a << " // " << value; break;
            case 12: out << '#' << e.a << ":#" << e.b << " // " << value; break;
            case 15: out << "kind=" << e.a << " #" << e.b << " // " << value; break;
            default: out << '#' << e.a << ".#" << e.b << " // " << value; break;  // refs e InvokeDynamic
        }
        out << "\n";
    }
}

/**
 * @brief Exibe um campo ou método e os seus atributos.
 * @param out saída
 * @param m campo ou método
 * @param isField true para campo
 */
void ClassFile::printMember(std::ostream& out, const Member& m, bool isField) const {
    out << "  " << utf8(m.nameIndex) << " : " << utf8(m.descriptorIndex) << " flags=" << hex(m.flags, 4) << " ("
        << accessText(m.flags, isField ? 1 : 2) << ") name_index=#" << m.nameIndex
        << " descriptor_index=#" << m.descriptorIndex << "\n";
    printAttributes(out, m.attributes, 4);
}

/**
 * @brief Exibe uma lista de atributos, interpretando os atributos do Java 8.
 *
 * Atributo desconhecido aparece só com nome e tamanho, como manda a especificação.
 * @param out saída
 * @param list atributos
 * @param indent recuo em espaços
 */
void ClassFile::printAttributes(std::ostream& out, const std::vector<Attribute>& list, unsigned indent) const {
    const std::string pad(indent, ' ');
    for (const Attribute& a : list) {
        out << pad << a.name << " (#" << a.nameIndex << ", length=" << a.info.size() << ")";
        ByteReader r(a.info);
        const std::string& n = a.name;

        if (n == "Code") {
            out << "\n";
            printCode(out, a, indent + 2);
            continue;
        }
        if (n == "ConstantValue" || n == "SourceFile" || n == "Signature") {
            uint16_t i = r.u2();
            out << " #" << i << " // " << cpDescription(i);
        } else if (n == "Exceptions") {
            uint16_t count = r.u2();
            out << " count=" << count;
            for (unsigned i = 0; i < count; i++) {
                uint16_t c = r.u2();
                out << "\n" << pad << "  #" << c << " // " << cpDescription(c);
            }
        } else if (n == "LineNumberTable") {
            uint16_t count = r.u2();
            out << " entries=" << count;
            for (unsigned i = 0; i < count; i++) {
                uint16_t pc = r.u2(), line = r.u2();
                out << "\n" << pad << "  pc=" << pc << " line=" << line;
            }
        } else if (n == "LocalVariableTable" || n == "LocalVariableTypeTable") {
            uint16_t count = r.u2();
            out << " entries=" << count;
            for (unsigned i = 0; i < count; i++) {
                uint16_t start = r.u2(), length = r.u2(), name = r.u2(), desc = r.u2(), slot = r.u2();
                out << "\n" << pad << "  pc=" << start << ".." << start + length << " #" << name << " "
                    << cpDescription(name) << " : #" << desc << " " << cpDescription(desc) << " slot=" << slot;
            }
        } else if (n == "Synthetic" || n == "Deprecated") {
            // atributos vazios
        } else if (n == "EnclosingMethod") {
            uint16_t c = r.u2(), m = r.u2();
            out << " class #" << c << " // " << cpDescription(c) << " method #" << m;
            if (m) out << " // " << cpDescription(m);
        } else if (n == "InnerClasses") {
            uint16_t count = r.u2();
            out << " count=" << count;
            for (unsigned i = 0; i < count; i++) {
                uint16_t inner = r.u2(), outer = r.u2(), name = r.u2(), flags = r.u2();
                out << "\n" << pad << "  inner=#" << inner << " // " << cpDescription(inner) << " outer=#" << outer;
                if (outer) out << " // " << cpDescription(outer);
                out << " name=#" << name;
                if (name) out << " // " << cpDescription(name);
                out << " flags=" << hex(flags, 4);
            }
        } else if (n == "MethodParameters") {
            uint8_t count = r.u1();
            out << " count=" << unsigned(count);
            for (unsigned i = 0; i < count; i++) {
                uint16_t name = r.u2(), flags = r.u2();
                out << "\n" << pad << "  name=#" << name;
                if (name) out << " // " << cpDescription(name);
                out << " flags=" << hex(flags, 4);
            }
        } else if (n == "BootstrapMethods") {
            uint16_t count = r.u2();
            out << " count=" << count;
            for (unsigned i = 0; i < count; i++) {
                uint16_t ref = r.u2(), argc = r.u2();
                out << "\n" << pad << "  [" << i << "] method_ref=#" << ref << " // " << cpDescription(ref) << " args=" << argc;
                for (unsigned j = 0; j < argc; j++) {
                    uint16_t arg = r.u2();
                    out << " #" << arg << "=" << cpDescription(arg);
                }
            }
        } else if (n == "StackMapTable") {
            printStackMap(out, r, indent);
        } else if (n == "RuntimeVisibleAnnotations" || n == "RuntimeInvisibleAnnotations") {
            printAnnotations(out, r, indent);
        } else if (n == "RuntimeVisibleParameterAnnotations" || n == "RuntimeInvisibleParameterAnnotations") {
            uint8_t count = r.u1();
            out << " parameters=" << unsigned(count);
            for (unsigned i = 0; i < count; i++) {
                out << "\n" << pad << "  parameter[" << i << "]";
                printAnnotations(out, r, indent + 2);
            }
        } else if (n == "RuntimeVisibleTypeAnnotations" || n == "RuntimeInvisibleTypeAnnotations") {
            uint16_t count = r.u2();
            out << " count=" << count;
            for (unsigned i = 0; i < count; i++) {
                out << "\n" << pad << "  ";
                printTypeAnnotation(out, r, indent + 1);
            }
        } else if (n == "AnnotationDefault") {
            out << " value=";
            printElementValue(out, r, indent);
        } else if (n == "SourceDebugExtension") {
            out << " bytes=" << a.info.size() << " data=";
            for (uint8_t b : a.info) out << hex(b, 2) << ' ';
            out << "\n";
            continue;
        } else {
            out << " (desconhecido, preservado sem interpretação)\n";
            continue;
        }
        checkEnd(r, n);
        out << "\n";
    }
}

/**
 * @brief Exibe o atributo Code: tamanhos, bytecode, tabela de exceções e atributos internos.
 * @param out saída
 * @param code atributo Code
 * @param indent recuo em espaços
 */
void ClassFile::printCode(std::ostream& out, const Attribute& code, unsigned indent) const {
    const std::string pad(indent, ' ');
    ByteReader r(code.info);
    uint16_t maxStack = r.u2(), maxLocals = r.u2();
    uint32_t length = r.u4();
    if (length > r.remaining()) throw std::runtime_error("code_length inválido");
    std::vector<uint8_t> bytecode = r.bytes(length);
    uint16_t handlers = r.u2();

    out << pad << "max_stack=" << maxStack << " max_locals=" << maxLocals << " code_length=" << length << "\n";
    disassemble(out, bytecode, indent + 2);
    out << pad << "exception_table=" << handlers << "\n";
    for (unsigned i = 0; i < handlers; i++) {
        uint16_t start = r.u2(), end = r.u2(), handler = r.u2(), type = r.u2();
        out << pad << "  [" << start << "," << end << ") -> " << handler << " catch #" << type << " // "
            << (type ? cpDescription(type) : "all") << "\n";
    }

    std::vector<Attribute> nested(r.u2());
    for (Attribute& a : nested) {
        a.nameIndex = r.u2();
        uint32_t size = r.u4();
        if (size > r.remaining()) throw std::runtime_error("atributo aninhado excede Code");
        a.name = utf8(a.nameIndex);
        a.info = r.bytes(size);
    }
    if (r.remaining()) throw std::runtime_error("comprimento de Code inconsistente");
    printAttributes(out, nested, indent);
}

/**
 * @brief Exibe o bytecode: posição, mnemônico e operandos.
 *
 * Operandos que são índices do pool aparecem com a constante (#5 // java/lang/System.out...).
 * Desvios aparecem já com o endereço de destino.
 * @param out saída
 * @param code bytes do método
 * @param indent recuo em espaços
 */
void ClassFile::disassemble(std::ostream& out, const std::vector<uint8_t>& code, unsigned indent) const {
    const std::string pad(indent, ' ');
    size_t p = 0;
    auto u1 = [&]() -> uint8_t {
        if (p >= code.size()) throw std::runtime_error("operando truncado");
        return code[p++];
    };
    auto u2 = [&]() { uint16_t hi = u1(); return uint16_t((hi << 8) | u1()); };
    auto s2 = [&]() { return int16_t(u2()); };
    auto s4 = [&]() { uint32_t hi = u2(); return int32_t((hi << 16) | u2()); };

    while (p < code.size()) {
        size_t start = p;
        uint8_t op = code[p++];
        if (op > lastOpcode) {
            out << pad << start << ": <invalid opcode " << hex(op, 2) << ">\n";
            return;
        }
        out << pad << start << ": " << opcodeNames[op];
        try {
            if (op == 0xaa || op == 0xab) {  // tableswitch, lookupswitch: operandos alinhados em 4 bytes
                while (p % 4) u1();
                int64_t base = int64_t(start);
                out << " default:" << base + s4();
                if (op == 0xaa) {
                    int32_t low = s4(), high = s4();
                    if (high < low || uint64_t(int64_t(high) - low) > code.size()) throw std::runtime_error("tableswitch inválido");
                    out << " low:" << low << " high:" << high;
                    for (int64_t key = low; key <= high; key++) out << " " << key << ":" << base + s4();
                } else {
                    int32_t pairs = s4();
                    if (pairs < 0 || uint32_t(pairs) > code.size() / 8) throw std::runtime_error("lookupswitch inválido");
                    int32_t previous = std::numeric_limits<int32_t>::min();
                    for (int32_t k = 0; k < pairs; k++) {
                        int32_t key = s4(), offset = s4();
                        if (k && key <= previous) throw std::runtime_error("lookupswitch keys fora de ordem");
                        previous = key;
                        out << " " << key << ":" << base + offset;
                    }
                }
            } else if (op == 0xc4) {  // wide
                uint8_t inner = u1();
                bool ok = (inner >= 0x15 && inner <= 0x19) || (inner >= 0x36 && inner <= 0x3a) || inner == 0x84 || inner == 0xa9;
                if (!ok) throw std::runtime_error("subopcode wide inválido");
                out << " " << opcodeNames[inner] << " " << u2();
                if (inner == 0x84) out << " " << s2();
            } else if (op == 0x10) {
                out << " " << int(int8_t(u1()));
            } else if (op == 0x11) {
                out << " " << s2();
            } else if (usesConstantPool(op)) {
                uint16_t index = op == 0x12 ? u1() : u2();
                out << " #" << index << " // " << cpDescription(index);
                if (op == 0xb9) { unsigned count = u1(); out << " count/zero=" << count << "/" << unsigned(u1()); }
                if (op == 0xba) { unsigned zero = u1(); out << " zero=" << zero << "/" << unsigned(u1()); }
                if (op == 0xc5) out << " dimensions=" << unsigned(u1());
            } else if (op == 0x84) {  // iinc
                unsigned local = u1();
                out << " local=" << local << " increment=" << int(int8_t(u1()));
            } else if ((op >= 0x15 && op <= 0x19) || (op >= 0x36 && op <= 0x3a) || op == 0xa9) {
                out << " " << unsigned(u1());
            } else if (op == 0xbc) {  // newarray
                static const char* types[] = {"", "", "", "", "boolean", "char", "float", "double", "byte", "short", "int", "long"};
                uint8_t t = u1();
                if (t < 4 || t > 11) throw std::runtime_error("newarray atype inválido");
                out << " " << unsigned(t) << " // " << types[t];
            } else if ((op >= 0x99 && op <= 0xa8) || op == 0xc6 || op == 0xc7) {
                out << " " << int64_t(start) + s2();
            } else if (op == 0xc8 || op == 0xc9) {
                out << " " << int64_t(start) + s4();
            }
        } catch (const std::exception& e) {
            out << " <" << e.what() << ">\n";
            return;
        }
        out << "\n";
    }
}

/**
 * @brief Exibe o StackMapTable (Java 6 e 8): um quadro por ponto de desvio.
 * @param out saída
 * @param r leitor do atributo
 * @param indent recuo em espaços
 */
void ClassFile::printStackMap(std::ostream& out, ByteReader& r, unsigned indent) const {
    const std::string pad(indent, ' ');
    uint16_t count = r.u2();
    out << " frames=" << count;
    int32_t offset = -1;
    for (unsigned i = 0; i < count; i++) {
        uint8_t type = r.u1();
        uint16_t delta;
        out << "\n" << pad << "  frame_type=" << unsigned(type);
        if (type <= 63) {
            delta = type;
        } else if (type <= 127) {
            delta = uint16_t(type - 64);
            out << " stack=";
            printVerificationType(out, r);
        } else if (type == 247) {
            delta = r.u2();
            out << " stack=";
            printVerificationType(out, r);
        } else if (type >= 248 && type <= 251) {
            delta = r.u2();
        } else if (type >= 252 && type <= 254) {
            delta = r.u2();
            out << " locals=";
            for (unsigned j = 0; j < unsigned(type - 251); j++) {
                if (j) out << ",";
                printVerificationType(out, r);
            }
        } else if (type == 255) {
            delta = r.u2();
            uint16_t locals = r.u2();
            out << " locals=" << locals << "{";
            for (unsigned j = 0; j < locals; j++) {
                if (j) out << ",";
                printVerificationType(out, r);
            }
            uint16_t stack = r.u2();
            out << "} stack=" << stack << "{";
            for (unsigned j = 0; j < stack; j++) {
                if (j) out << ",";
                printVerificationType(out, r);
            }
            out << "}";
        } else {
            throw std::runtime_error("frame_type inválido");
        }
        offset += delta + 1;
        out << " offset=" << offset;
    }
}

/**
 * @brief Exibe um verification_type_info do StackMapTable.
 * @param out saída
 * @param r leitor do atributo
 */
void ClassFile::printVerificationType(std::ostream& out, ByteReader& r) const {
    static const char* names[] = {"Top", "Integer", "Float", "Double", "Long", "Null", "UninitializedThis"};
    uint8_t tag = r.u1();
    if (tag <= 6) {
        out << names[tag];
    } else if (tag == 7) {
        uint16_t i = r.u2();
        out << "Object #" << i << " // " << cpDescription(i);
    } else if (tag == 8) {
        out << "Uninitialized offset=" << r.u2();
    } else {
        throw std::runtime_error("verification_type_info inválido");
    }
}

/**
 * @brief Exibe a lista de annotations de um atributo.
 * @param out saída
 * @param r leitor do atributo
 * @param depth nível de recuo
 */
void ClassFile::printAnnotations(std::ostream& out, ByteReader& r, unsigned depth) const {
    uint16_t count = r.u2();
    out << " count=" << count;
    for (unsigned i = 0; i < count; i++) {
        out << "\n" << std::string(depth + 2, ' ') << "annotation ";
        printAnnotation(out, r, depth + 1);
    }
}

/**
 * @brief Exibe uma annotation: o tipo e os pares nome = valor.
 * @param out saída
 * @param r leitor do atributo
 * @param depth nível de recuo
 */
void ClassFile::printAnnotation(std::ostream& out, ByteReader& r, unsigned depth) const {
    if (depth > 64) throw std::runtime_error("anotação excessivamente aninhada");
    uint16_t type = r.u2(), pairs = r.u2();
    out << "type #" << type << " // " << cpDescription(type) << " pairs=" << pairs;
    for (unsigned i = 0; i < pairs; i++) {
        uint16_t name = r.u2();
        out << "\n" << std::string(depth + 2, ' ') << "element #" << name << " // " << cpDescription(name) << " = ";
        printElementValue(out, r, depth + 1);
    }
}

/**
 * @brief Exibe o valor de um elemento de annotation (constante, enum, classe, annotation ou array).
 * @param out saída
 * @param r leitor do atributo
 * @param depth nível de recuo
 */
void ClassFile::printElementValue(std::ostream& out, ByteReader& r, unsigned depth) const {
    if (depth > 64) throw std::runtime_error("anotação excessivamente aninhada");
    char tag = char(r.u1());
    out << tag << ' ';
    if (std::string("BCDFIJSZs").find(tag) != std::string::npos) {
        uint16_t i = r.u2();
        out << "#" << i << " // " << cpDescription(i);
    } else if (tag == 'e') {
        uint16_t type = r.u2(), name = r.u2();
        out << "enum #" << type << "." << cpDescription(type) << " #" << name << "." << cpDescription(name);
    } else if (tag == 'c') {
        uint16_t i = r.u2();
        out << "class #" << i << " // " << cpDescription(i);
    } else if (tag == '@') {
        printAnnotation(out, r, depth + 1);
    } else if (tag == '[') {
        uint16_t count = r.u2();
        out << "[" << count << "]";
        for (unsigned i = 0; i < count; i++) {
            out << "\n" << std::string(depth + 2, ' ');
            printElementValue(out, r, depth + 1);
        }
    } else {
        throw std::runtime_error("element_value tag inválida");
    }
}

/**
 * @brief Exibe uma type annotation (Java 8): alvo, caminho e a annotation.
 * @param out saída
 * @param r leitor do atributo
 * @param depth nível de recuo
 */
void ClassFile::printTypeAnnotation(std::ostream& out, ByteReader& r, unsigned depth) const {
    uint8_t target = r.u1();
    out << "target=" << hex(target, 2) << " info=";
    switch (target) {
        case 0x00: case 0x01: case 0x16:
            out << unsigned(r.u1());
            break;
        case 0x10: case 0x17: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46:
            out << r.u2();
            break;
        case 0x11: case 0x12: {
            unsigned first = r.u1();
            out << first << "," << unsigned(r.u1());
            break;
        }
        case 0x13: case 0x14: case 0x15:
            break;
        case 0x40: case 0x41: {
            uint16_t count = r.u2();
            out << "localvar[" << count << "]";
            for (unsigned i = 0; i < count; i++) {
                uint16_t start = r.u2(), length = r.u2(), slot = r.u2();
                out << " {start=" << start << ",len=" << length << ",slot=" << slot << "}";
            }
            break;
        }
        case 0x47: case 0x48: case 0x49: case 0x4a: case 0x4b: {
            uint16_t offset = r.u2();
            out << offset << "," << unsigned(r.u1());
            break;
        }
        default:
            throw std::runtime_error("target_type de type annotation inválido");
    }
    uint8_t length = r.u1();
    out << " path=";
    for (unsigned i = 0; i < length; i++) {
        unsigned kind = r.u1();
        out << kind << ":" << unsigned(r.u1()) << "/";
    }
    out << " annotation ";
    printAnnotation(out, r, depth + 1);
}

} // namespace jvm
