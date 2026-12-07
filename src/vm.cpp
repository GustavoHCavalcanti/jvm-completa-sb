#include "runtime.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace jvm {

namespace loader {
const size_t kMaxFrames = 4096;

/**
 * @brief Lê do atributo Code o bytecode, max_stack, max_locals e a tabela de exceções (JVMS 4.7.3).
 * @param m método que recebe os dados
 * @param code atributo Code lido pelo leitor da Entrega 1
 */
void parseCode(Method& m, const Attribute& code) {
    ByteReader r(code.info);
    m.maxStack = r.u2();
    m.maxLocals = r.u2();
    m.code = r.bytes(r.u4());
    uint16_t count = r.u2();
    for (uint16_t i = 0; i < count; ++i) {
        ExceptionHandler h;
        h.start = r.u2();
        h.end = r.u2();
        h.handler = r.u2();
        h.catchType = r.u2();
        m.handlers.push_back(h);
    }
}
} // namespace loader
using namespace loader;

/**
 * @brief Troca '/' por '.' em um nome interno de classe (java/lang/String vira java.lang.String).
 * @param s nome interno
 * @return o nome com pontos
 */
std::string dotted(std::string s) {
    for (char& c : s) if (c == '/') c = '.';
    return s;
}

/**
 * @brief Informa quantos slots de 32 bits um tipo ocupa.
 * @param type primeiro caractere do descritor
 * @return 2 para long e double, 0 para void e 1 para os demais
 */
int widthOf(char type) { return type == 'J' || type == 'D' ? 2 : (type == 'V' ? 0 : 1); }

/**
 * @brief Conta os slots ocupados pelos parâmetros de um descritor de método.
 *
 * Percorre o descritor entre os parênteses: J e D valem 2, referências e arrays valem 1.
 * @param d descritor, por exemplo (IJ[Ljava/lang/String;)V
 * @return número de slots, sem contar o this
 */
int argSlotsOf(const std::string& d) {
    int n = 0;
    size_t i = 1;
    while (i < d.size() && d[i] != ')') {
        char c = d[i];
        if (c == 'L') { i = d.find(';', i) + 1; n++; }
        else if (c == '[') {
            while (d[i] == '[') i++;
            i = d[i] == 'L' ? d.find(';', i) + 1 : i + 1;
            n++;
        } else { n += widthOf(c); i++; }
    }
    return n;
}

/**
 * @brief Converte texto UTF-8 para UTF-16, a codificação das Strings Java.
 *
 * Caracteres fora do plano básico viram par surrogate.
 * @param s texto UTF-8
 * @return o texto em UTF-16
 */
std::u16string toUtf16(const std::string& s) {
    std::u16string out;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = s[i];
        uint32_t cp; int extra;
        if (c < 0x80) { cp = c; extra = 0; }
        else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; extra = 1; }
        else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; extra = 2; }
        else { cp = c & 0x07; extra = 3; }
        i++;
        for (int k = 0; k < extra && i < s.size(); ++k, ++i) cp = (cp << 6) | (s[i] & 0x3F);
        if (cp >= 0x10000) {
            cp -= 0x10000;
            out += char16_t(0xD800 + (cp >> 10));
            out += char16_t(0xDC00 + (cp & 0x3FF));
        } else {
            out += char16_t(cp);
        }
    }
    return out;
}

/**
 * @brief Converte uma String Java (UTF-16) para UTF-8, usado na impressão.
 * @param s texto UTF-16
 * @return o texto em UTF-8
 */
std::string toUtf8(const std::u16string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        uint32_t c = s[i];
        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < s.size() && s[i + 1] >= 0xDC00 && s[i + 1] <= 0xDFFF)
            c = 0x10000 + ((c - 0xD800) << 10) + (s[++i] - 0xDC00);
        if (c < 0x80) out += char(c);
        else if (c < 0x800) { out += char(0xC0 | (c >> 6)); out += char(0x80 | (c & 0x3F)); }
        else if (c < 0x10000) {
            out += char(0xE0 | (c >> 12)); out += char(0x80 | ((c >> 6) & 0x3F)); out += char(0x80 | (c & 0x3F));
        } else {
            out += char(0xF0 | (c >> 18)); out += char(0x80 | ((c >> 12) & 0x3F));
            out += char(0x80 | ((c >> 6) & 0x3F)); out += char(0x80 | (c & 0x3F));
        }
    }
    return out;
}

/**
 * @brief Formata float e double como o Double.toString e o Float.toString do Java.
 *
 * Procura a menor quantidade de dígitos que, lida de volta, dá o mesmo valor. Entre 10^-3 e 10^7 usa notação decimal; fora disso, notação científica com E.
 * @param d valor
 * @param isFloat true para float
 * @return o texto, por exemplo 0.1, 1.0E10 e NaN
 */
std::string javaNumber(double d, bool isFloat) {
    if (std::isnan(d)) return "NaN";
    if (std::isinf(d)) return d > 0 ? "Infinity" : "-Infinity";
    if (d == 0) return std::signbit(d) ? "-0.0" : "0.0";
    char buf[48];
    int maxPrecision = isFloat ? 9 : 17;
    for (int p = 1; p <= maxPrecision; ++p) {
        std::snprintf(buf, sizeof buf, "%.*e", p - 1, d);
        double back = std::strtod(buf, nullptr);
        if (isFloat ? float(back) == float(d) : back == d) {
            // com um dígito só, o Java usa o decimal de dois dígitos mais próximo (Float.MIN_VALUE = 1.4E-45)
            if (p == 1) std::snprintf(buf, sizeof buf, "%.1e", d);
            break;
        }
    }
    std::string s(buf);
    bool negative = s[0] == '-';
    if (negative) s.erase(0, 1);
    size_t e = s.find('e');
    int exp = std::atoi(s.c_str() + e + 1);
    std::string digits;
    for (size_t i = 0; i < e; ++i) if (s[i] != '.') digits += s[i];
    while (digits.size() > 1 && digits.back() == '0') digits.pop_back();

    std::string out = negative ? "-" : "";
    double a = std::fabs(d);
    if (a >= 1e-3 && a < 1e7) {
        if (exp >= 0) {
            size_t intLen = size_t(exp) + 1;
            std::string ip = digits.substr(0, std::min(digits.size(), intLen));
            ip.resize(intLen, '0');
            out += ip + "." + (digits.size() > intLen ? digits.substr(intLen) : "0");
        } else {
            out += "0." + std::string(size_t(-exp - 1), '0') + digits;
        }
    } else {
        out += digits.substr(0, 1) + "." + (digits.size() > 1 ? digits.substr(1) : "0") + "E" + std::to_string(exp);
    }
    return out;
}

/**
 * @brief Cria a máquina virtual: heap com a posição 0 reservada para null, classes simuladas, funções nativas e tabela de instruções.
 * @param d diretório de onde os .class são lidos
 */
Vm::Vm(const std::string& d) : dir(d) {
    heap.push_back(std::unique_ptr<Object>());  // índice 0 = null
    defineBuiltins();
    registerNatives();
    buildTable();
}

/**
 * @brief Cria a ficha de uma classe da biblioteca Java que é simulada em C++.
 * @param name nome interno da classe
 * @param super superclasse (vazio para Object)
 * @param slots slots de campos próprios
 * @param iface true se é interface
 * @param ifaces interfaces implementadas
 * @return a ficha criada
 */
RuntimeClass* Vm::defineBuiltin(const std::string& name, const std::string& super, int slots,
                                bool iface, const std::vector<std::string>& ifaces) {
    classes[name].reset(new RuntimeClass);
    RuntimeClass* c = classes[name].get();
    c->name = name;
    c->builtin = true;
    c->isInterface = iface;
    c->state = 2;
    if (!super.empty()) c->super = classes.at(super).get();
    for (const std::string& i : ifaces) c->interfaces.push_back(classes.at(i).get());
    c->fieldSlots = (c->super ? c->super->fieldSlots : 0) + slots;
    return c;
}

/**
 * @brief Registra as classes simuladas: Object, String, StringBuilder, PrintStream, Math, wrappers e a árvore de exceções.
 */
void Vm::defineBuiltins() {
    objectClass = defineBuiltin("java/lang/Object", "", 0);
    for (const char* i : {"java/io/Serializable", "java/lang/Comparable", "java/lang/CharSequence", "java/lang/Cloneable"})
        defineBuiltin(i, "java/lang/Object", 0, true);
    stringClass = defineBuiltin("java/lang/String", "java/lang/Object", 0, false,
                                {"java/io/Serializable", "java/lang/Comparable", "java/lang/CharSequence"});
    defineBuiltin("java/lang/StringBuilder", "java/lang/Object", 0, false, {"java/lang/CharSequence"});
    defineBuiltin("java/lang/StringBuffer", "java/lang/Object", 0, false, {"java/lang/CharSequence"});
    defineBuiltin("java/lang/System", "java/lang/Object", 0);
    defineBuiltin("java/lang/Math", "java/lang/Object", 0);
    defineBuiltin("java/io/PrintStream", "java/lang/Object", 1);  // slot 0: 1 = out, 2 = err
    defineBuiltin("java/lang/Enum", "java/lang/Object", 2, false, {"java/lang/Comparable"});
    defineBuiltin("java/lang/Number", "java/lang/Object", 0);
    defineBuiltin("java/lang/Integer", "java/lang/Number", 1, false, {"java/lang/Comparable"});
    defineBuiltin("java/lang/Long", "java/lang/Number", 2, false, {"java/lang/Comparable"});
    defineBuiltin("java/lang/Double", "java/lang/Number", 2, false, {"java/lang/Comparable"});
    defineBuiltin("java/lang/Float", "java/lang/Number", 1, false, {"java/lang/Comparable"});
    defineBuiltin("java/lang/Character", "java/lang/Object", 1, false, {"java/lang/Comparable"});
    defineBuiltin("java/lang/Boolean", "java/lang/Object", 1, false, {"java/lang/Comparable"});

    // Throwable guarda a mensagem no slot 0 e a causa no slot 1; as exceções do programa herdam esses campos.
    defineBuiltin("java/lang/Throwable", "java/lang/Object", 2, false, {"java/io/Serializable"});
    const char* tree[][2] = {
        {"java/lang/Exception", "java/lang/Throwable"},
        {"java/lang/Error", "java/lang/Throwable"},
        {"java/lang/RuntimeException", "java/lang/Exception"},
        {"java/lang/ArithmeticException", "java/lang/RuntimeException"},
        {"java/lang/IndexOutOfBoundsException", "java/lang/RuntimeException"},
        {"java/lang/ArrayIndexOutOfBoundsException", "java/lang/IndexOutOfBoundsException"},
        {"java/lang/StringIndexOutOfBoundsException", "java/lang/IndexOutOfBoundsException"},
        {"java/lang/NullPointerException", "java/lang/RuntimeException"},
        {"java/lang/NegativeArraySizeException", "java/lang/RuntimeException"},
        {"java/lang/ClassCastException", "java/lang/RuntimeException"},
        {"java/lang/ArrayStoreException", "java/lang/RuntimeException"},
        {"java/lang/IllegalArgumentException", "java/lang/RuntimeException"},
        {"java/lang/NumberFormatException", "java/lang/IllegalArgumentException"},
        {"java/lang/IllegalStateException", "java/lang/RuntimeException"},
        {"java/lang/StackOverflowError", "java/lang/Error"},
        {"java/lang/NoClassDefFoundError", "java/lang/Error"},
        {"java/lang/NoSuchFieldError", "java/lang/Error"},
        {"java/lang/InstantiationError", "java/lang/Error"},
    };
    for (const auto& t : tree) defineBuiltin(t[0], t[1], 0);
}

/**
 * @brief Carrega uma classe na área de métodos no primeiro uso.
 *
 * Se a classe já foi carregada, devolve a ficha. Senão lê dir/Nome.class com o leitor da Entrega 1, carrega antes a superclasse e as interfaces, calcula a posição de cada campo de instância (herdados primeiro), cria os campos static com o valor de ConstantValue e monta os métodos. Se o arquivo não existe, lança NoClassDefFoundError.
 * @param name nome interno da classe
 * @return a ficha da classe
 */
RuntimeClass* Vm::loadClass(const std::string& name) {
    auto it = classes.find(name);
    if (it != classes.end()) return it->second.get();

    std::string path = dir + "/" + name + ".class";
    if (!std::ifstream(path.c_str(), std::ios::binary)) throwNew("java/lang/NoClassDefFoundError", name);
    std::unique_ptr<ClassFile> cf(new ClassFile(path));
    if (cf->className(cf->thisClass()) != name)
        throw std::runtime_error(path + " contém a classe " + cf->className(cf->thisClass()));

    classes[name].reset(new RuntimeClass);
    RuntimeClass* c = classes[name].get();
    c->name = name;
    c->isInterface = (cf->accessFlags() & ACC_INTERFACE) != 0;
    c->isAbstract = (cf->accessFlags() & ACC_ABSTRACT) != 0;

    // a superclasse é carregada antes, porque os campos dela vêm primeiro no objeto
    c->super = cf->superClass() ? loadClass(cf->className(cf->superClass())) : nullptr;
    for (uint16_t i : cf->interfaces()) c->interfaces.push_back(loadClass(cf->className(i)));
    c->fieldSlots = c->super ? c->super->fieldSlots : 0;

    for (const Member& f : cf->fields()) {
        std::string fname = cf->utf8(f.nameIndex);
        char type = cf->utf8(f.descriptorIndex)[0];
        int w = widthOf(type);
        if (!(f.flags & ACC_STATIC)) {
            c->fieldOffset[fname] = c->fieldSlots;
            c->fieldSlots += w;
            continue;
        }
        std::vector<Slot>& slots = c->statics[fname];
        slots.assign(size_t(w), 0);
        for (const Attribute& a : f.attributes) {
            if (a.name != "ConstantValue") continue;
            ByteReader value(a.info);
            const CpEntry& e = cf->pool().at(value.u2());
            if (e.tag == 3 || e.tag == 4) slots[0] = e.bits;
            else if (e.tag == 5 || e.tag == 6) { slots[0] = Slot(e.wide); slots[1] = Slot(e.wide >> 32); }
            else if (e.tag == 8) slots[0] = intern(toUtf16(cf->utf8(e.a)));
        }
    }

    for (const Member& mm : cf->methods()) {
        Method m;
        m.owner = c;
        m.name = cf->utf8(mm.nameIndex);
        m.desc = cf->utf8(mm.descriptorIndex);
        m.flags = mm.flags;
        m.argSlots = argSlotsOf(m.desc);
        m.ret = m.desc[m.desc.find(')') + 1];
        for (const Attribute& a : mm.attributes)
            if (a.name == "Code") parseCode(m, a);
        c->methods[m.name + m.desc] = m;
    }
    c->refs.resize(cf->pool().size());
    c->file = std::move(cf);
    return c;
}

/**
 * @brief Inicializa a classe uma vez: inicializa a superclasse e roda o bloco static (`<clinit>`).
 *
 * O estado 1 (inicializando) evita repetir a inicialização quando o `<clinit>` usa a própria classe.
 * @param c classe
 */
void Vm::initClass(RuntimeClass* c) {
    if (c->state != 0) return;
    c->state = 1;
    if (c->super) initClass(c->super);
    auto it = c->methods.find("<clinit>()V");
    if (it != c->methods.end()) callJava(&it->second, Args());
    c->state = 2;
}

/**
 * @brief Resolve uma Fieldref ou Methodref do pool para classe, nome e descritor.
 * @param c classe dona do pool
 * @param index índice no pool
 * @return a referência resolvida, guardada em cache por índice
 */
const MemberRef& Vm::memberRef(RuntimeClass* c, uint16_t index) {
    MemberRef& r = c->refs.at(index);
    if (r.ok) return r;
    const std::vector<CpEntry>& pool = c->file->pool();
    const CpEntry& e = pool.at(index);
    const CpEntry& nt = pool.at(e.b);
    r.cls = c->file->className(e.a);
    r.name = c->file->utf8(nt.a);
    r.desc = c->file->utf8(nt.b);
    if (r.desc[0] == '(') {
        r.argSlots = argSlotsOf(r.desc);
        r.ret = r.desc[r.desc.find(')') + 1];
    } else {
        r.ret = r.desc[0];
    }
    r.ok = true;
    return r;
}

/**
 * @brief Procura o método a executar, o que implementa o polimorfismo.
 *
 * Sobe pela hierarquia a partir de c. Em classe simulada, procura a função nativa. Se não achar, procura um método default nas interfaces (Java 8).
 * @param c classe onde a busca começa (a classe real do objeto no invokevirtual)
 * @param name nome do método
 * @param desc descritor
 * @return o método Java ou a função nativa encontrada
 */
Target Vm::findMethod(RuntimeClass* c, const std::string& name, const std::string& desc) {
    Target t;
    std::string key = name + desc;
    for (RuntimeClass* k = c; k; k = k->super) {
        if (k->builtin) {
            auto n = natives.find(k->name + "." + key);
            if (n != natives.end()) { t.native = &n->second; return t; }
            continue;
        }
        auto m = k->methods.find(key);
        if (m != k->methods.end() && !(m->second.flags & ACC_ABSTRACT)) { t.method = &m->second; return t; }
    }
    std::vector<RuntimeClass*> pending;
    for (RuntimeClass* k = c; k; k = k->super) pending.insert(pending.end(), k->interfaces.begin(), k->interfaces.end());
    while (!pending.empty()) {
        RuntimeClass* i = pending.back();
        pending.pop_back();
        auto m = i->methods.find(key);
        if (m != i->methods.end() && !m->second.code.empty()) { t.method = &m->second; return t; }
        pending.insert(pending.end(), i->interfaces.begin(), i->interfaces.end());
    }
    return t;
}

/**
 * @brief Acha a posição de um campo de instância dentro do objeto.
 *
 * Sobe a partir da classe da referência até a classe que declara o campo. O resultado fica em cache na referência.
 * @param r Fieldref resolvida
 * @return o índice do primeiro slot do campo
 */
int Vm::fieldOffset(const MemberRef& r) {
    if (r.fieldOffset >= 0) return r.fieldOffset;
    for (RuntimeClass* k = loadClass(r.cls); k; k = k->super) {
        auto it = k->fieldOffset.find(r.name);
        if (it != k->fieldOffset.end()) return const_cast<MemberRef&>(r).fieldOffset = it->second;
    }
    throwNew("java/lang/NoSuchFieldError", r.name);
}

/**
 * @brief Acha o armazenamento de um campo static, inicializando a classe que o declara.
 * @param r Fieldref resolvida
 * @return os slots do campo
 */
std::vector<Slot>& Vm::staticField(MemberRef& r) {
    if (r.staticSlots) return *r.staticSlots;
    RuntimeClass* start = loadClass(r.cls);
    initClass(start);
    std::vector<RuntimeClass*> pending(1, start);
    while (!pending.empty()) {
        RuntimeClass* k = pending.back();
        pending.pop_back();
        auto it = k->statics.find(r.name);
        if (it != k->statics.end()) {
            initClass(k);
            return *(r.staticSlots = &it->second);
        }
        if (k->super) pending.push_back(k->super);
        pending.insert(pending.end(), k->interfaces.begin(), k->interfaces.end());
    }
    throwNew("java/lang/NoSuchFieldError", r.name);
}

/**
 * @brief Diz se a classe é igual, subclasse ou implementa o tipo alvo.
 * @param c classe
 * @param target nome interno do tipo
 * @return true se c é compatível com target
 */
bool Vm::isSubclass(const RuntimeClass* c, const std::string& target) const {
    for (const RuntimeClass* k = c; k; k = k->super) {
        if (k->name == target) return true;
        for (const RuntimeClass* i : k->interfaces)
            if (isSubclass(i, target)) return true;
    }
    return false;
}

/**
 * @brief Implementa a regra de instanceof e checkcast para objetos e arrays.
 *
 * Arrays são compatíveis com Object, Cloneable, Serializable e com arrays cujo tipo dos elementos é compatível.
 * @param r referência não nula
 * @param target nome do tipo, que pode ser um descritor de array
 * @return true se o objeto é do tipo
 */
bool Vm::isInstance(Ref r, const std::string& target) {
    Object& o = obj(r);
    if (o.kind != Object::ARRAY) return isSubclass(o.cls, target);
    if (target[0] != '[')
        return target == "java/lang/Object" || target == "java/lang/Cloneable" || target == "java/io/Serializable";
    std::string src = o.type, dst = target;
    while (src[0] == '[' && dst[0] == '[') {
        src.erase(0, 1);
        dst.erase(0, 1);
        if (src == dst) return true;
        if (src[0] == 'L' && dst[0] == 'L')
            return isSubclass(loadClass(src.substr(1, src.size() - 2)), dst.substr(1, dst.size() - 2));
        if (src[0] == '[' && dst[0] == 'L') return dst == "Ljava/lang/Object;";
    }
    return false;
}

/**
 * @brief Acessa um objeto do heap pela referência.
 *
 * Referência 0 lança NullPointerException.
 * @param r referência
 * @return o objeto
 */
Object& Vm::obj(Ref r) {
    if (r == 0) throwNew("java/lang/NullPointerException");
    if (r >= heap.size()) throw std::runtime_error("referência inválida: " + std::to_string(r));
    return *heap[r];
}

/**
 * @brief Coloca um objeto no fim do heap.
 *
 * Sem coletor de lixo: os objetos ficam até o programa terminar.
 * @param o objeto novo
 * @return a referência, que é a posição no vetor
 */
Ref Vm::alloc(Object* o) {
    heap.push_back(std::unique_ptr<Object>(o));
    return Ref(heap.size() - 1);
}

/**
 * @brief Cria um objeto de uma classe com todos os campos zerados (instrução new).
 * @param c classe
 * @return a referência do objeto
 */
Ref Vm::newInstance(RuntimeClass* c) {
    Object* o = new Object;
    o->cls = c;
    if (c->name == "java/lang/StringBuilder" || c->name == "java/lang/StringBuffer") o->kind = Object::BUILDER;
    else if (c == stringClass) o->kind = Object::STRING;
    o->fields.assign(size_t(c->fieldSlots), 0);
    return alloc(o);
}

/**
 * @brief Cria uma String no heap.
 * @param s texto UTF-16
 * @return a referência da String
 */
Ref Vm::newString(const std::u16string& s) {
    Object* o = new Object;
    o->kind = Object::STRING;
    o->cls = stringClass;
    o->text = s;
    return alloc(o);
}

/**
 * @brief Cria uma String no heap a partir de texto UTF-8.
 * @param utf8 texto
 * @return a referência da String
 */
Ref Vm::newString(const std::string& utf8) { return newString(toUtf16(utf8)); }

/**
 * @brief Devolve a String única para um texto, usada pelo ldc (literais iguais são o mesmo objeto).
 * @param s texto
 * @return a referência da String
 */
Ref Vm::intern(const std::u16string& s) {
    auto it = interned.find(s);
    if (it != interned.end()) return it->second;
    Ref r = newString(s);
    interned[s] = r;
    return r;
}

/**
 * @brief Tamanho em bytes de um elemento de array.
 * @param type caractere do tipo (I, J, B...)
 * @return 1, 2, 4 ou 8
 */
int Vm::elementSize(char type) {
    switch (type) {
        case 'Z': case 'B': return 1;
        case 'C': case 'S': return 2;
        case 'J': case 'D': return 8;
        default: return 4;  // int, float e referências
    }
}

/**
 * @brief Cria um array com cabeçalho (tipo e length) e dados zerados.
 *
 * length negativo lança NegativeArraySizeException.
 * @param type descritor do array, como [I
 * @param length quantidade de elementos
 * @return a referência do array
 */
Ref Vm::newArray(const std::string& type, int32_t length) {
    if (length < 0) throwNew("java/lang/NegativeArraySizeException", std::to_string(length));
    Object* o = new Object;
    o->kind = Object::ARRAY;
    o->cls = objectClass;
    o->type = type;
    o->length = length;
    try {
        o->data.assign(size_t(length) * size_t(elementSize(type[1])), 0);
    } catch (const std::bad_alloc&) {
        delete o;
        throwNew("java/lang/OutOfMemoryError", "Java heap space");
    }
    return alloc(o);
}

/**
 * @brief Acessa o texto de uma String ou StringBuilder.
 * @param r referência
 * @return o texto
 */
std::u16string& Vm::textOf(Ref r) { return obj(r).text; }

/**
 * @brief Cria uma exceção Java e a lança.
 *
 * Lança JavaThrow, que o laço run() captura para procurar o catch.
 * @param cls classe da exceção
 * @param msg mensagem (vazia = null)
 */
void Vm::throwNew(const std::string& cls, const std::string& msg) {
    Ref ex = newInstance(loadClass(cls));
    if (!msg.empty()) {
        Ref text = newString(msg);
        heap[ex]->fields[0] = text;
    }
    throw JavaThrow{ex};
}

/**
 * @brief Cria o frame de uma chamada e coloca no topo da pilha de frames.
 *
 * Reserva max_locals variáveis locais e max_stack posições de pilha. Passando de 4096 frames, lança StackOverflowError.
 * @param m método chamado
 * @param args argumentos, que viram as primeiras variáveis locais
 */
void Vm::pushFrame(Method* m, const Args& args) {
    if (m->code.empty())
        throw std::runtime_error("método sem código (native ou abstract): " + m->owner->name + "." + m->name + m->desc);
    if (frames.size() >= kMaxFrames) throwNew("java/lang/StackOverflowError");
    std::unique_ptr<Frame> f(new Frame);
    f->method = m;
    f->cp = m->owner->file.get();
    f->code = m->code.data();
    f->locals.assign(std::max<size_t>(m->maxLocals, args.size()), 0);
    std::copy(args.begin(), args.end(), f->locals.begin());
    f->stack.reserve(m->maxStack);
    frames.push_back(std::move(f));
}

/**
 * @brief Faz a chamada: tira os argumentos da pilha de quem chama e cria o frame ou executa a função nativa.
 *
 * Chamar: tira os argumentos da pilha de quem chama e cria o frame (ou roda a função em C++).
 * @param caller frame que chama
 * @param t método resolvido
 * @param argSlots slots dos argumentos, incluindo o this
 */
void Vm::invoke(Frame& caller, const Target& t, int argSlots) {
    Args args(caller.stack.end() - argSlots, caller.stack.end());
    caller.stack.resize(caller.stack.size() - size_t(argSlots));
    if (t.native) (*t.native)(*this, args, caller);
    else pushFrame(t.method, args);
}

/**
 * @brief Executa um método Java a partir do C++ e espera ele terminar.
 *
 * Usado no bloco static e quando o println precisa do toString() do programa.
 * @param m método
 * @param args argumentos
 * @return os slots do valor de retorno
 */
std::vector<Slot> Vm::callJava(Method* m, const Args& args) {
    pushFrame(m, args);
    run(frames.size() - 1);
    return retval;
}

/**
 * @brief Laço principal do interpretador.
 *
 * Enquanto houver frames acima da base: lê o opcode no pc do frame do topo e chama tabela[opcode]. Se a instrução lançar uma exceção Java, chama unwind().
 * @param base quantidade de frames que não pertencem a esta execução
 */
void Vm::run(size_t base) {
    bases.push_back(base);
    try {
        while (frames.size() > base) {
            Frame& f = *frames.back();
            f.opPc = f.pc;
            try {
                table[f.code[f.pc]](*this, f);   // busca o opcode e executa
            } catch (const JavaThrow& t) {
                unwind(t.ref, base);
            }
        }
    } catch (...) {
        bases.pop_back();
        throw;
    }
    bases.pop_back();
}

/**
 * @brief Trata uma exceção Java.
 *
 * Procura na tabela de exceções do frame do topo um catch que cubra o pc e aceite a classe da exceção. Se achar, limpa a pilha de operandos, empilha a exceção e pula para o handler. Se não, remove o frame e tenta em quem chamou. Chegando à base, relança.
 * @param ex objeto da exceção
 * @param base limite de frames desta execução
 */
void Vm::unwind(Ref ex, size_t base) {
    RuntimeClass* exClass = heap[ex]->cls;
    while (frames.size() > base) {
        Frame& f = *frames.back();
        for (const ExceptionHandler& h : f.method->handlers) {
            if (f.opPc < h.start || f.opPc >= h.end) continue;
            if (h.catchType && !isSubclass(exClass, classNameAt(f.method->owner, h.catchType))) continue;
            f.stack.clear();
            f.push(ex);
            f.pc = h.handler;
            return;
        }
        frames.pop_back();
    }
    throw JavaThrow{ex};
}

/**
 * @brief Escolhe a saída do PrintStream simulado.
 * @param printStream System.out ou System.err
 * @return std::cout ou std::cerr
 */
std::ostream& Vm::stream(Ref printStream) {
    if (obj(printStream).fields[0] == 2) {
        std::cout.flush();
        return std::cerr;
    }
    return std::cout;
}

/**
 * @brief Converte qualquer referência em texto, como String.valueOf(Object).
 *
 * Para objetos do programa, chama o toString() reescrito; senão usa o toString simulado.
 * @param r referência (pode ser null)
 * @return o texto
 */
std::u16string Vm::stringOf(Ref r) {
    if (!r) return u"null";
    Object& o = obj(r);
    if (o.kind == Object::STRING || o.kind == Object::BUILDER) return o.text;
    Target t = findMethod(o.cls, "toString", "()Ljava/lang/String;");
    Ref s;
    if (t.method) {
        s = callJava(t.method, Args(1, r)).at(0);
    } else {
        Frame scratch;
        Args args(1, r);
        (*t.native)(*this, args, scratch);
        s = scratch.pop();
    }
    return s ? textOf(s) : u"null";
}

/**
 * @brief Converte um valor da pilha em texto, como o Java faz no println e na concatenação.
 * @param type tipo (I, J, F, D, C, Z, [ para char[], L para objeto)
 * @param v slots do valor
 * @return o texto
 */
std::u16string Vm::formatValue(char type, const Slot* v) {
    switch (type) {
        case 'I': case 'S': case 'B': return toUtf16(std::to_string(asInt(v[0])));
        case 'J': return toUtf16(std::to_string(asLong(v[0], v[1])));
        case 'F': return toUtf16(javaNumber(asFloat(v[0]), true));
        case 'D': return toUtf16(javaNumber(asDouble(v[0], v[1]), false));
        case 'C': return std::u16string(1, char16_t(v[0]));
        case 'Z': return v[0] ? u"true" : u"false";
        case '[': {
            Object& a = obj(v[0]);
            std::u16string s(size_t(a.length), u'\0');
            if (a.length) std::memcpy(&s[0], a.data.data(), a.data.size());
            return s;
        }
        default: return stringOf(v[0]);
    }
}

/**
 * @brief Roda o programa: carrega a classe principal, cria o String[] args e executa main.
 *
 * Exceção não tratada é impressa como no Java: Exception in thread "main" e a pilha.
 * @param mainClass nome interno da classe
 * @param args argumentos da linha de comando
 * @return 0 se terminou normal, 1 se uma exceção não foi tratada
 */
int Vm::runMain(const std::string& mainClass, const std::vector<std::string>& args) {
    try {
        try {
            RuntimeClass* c = loadClass(mainClass);
            initClass(c);
            auto it = c->methods.find("main([Ljava/lang/String;)V");
            if (it == c->methods.end() || !it->second.isStatic())
                throw std::runtime_error("a classe " + dotted(mainClass) + " não tem public static void main(String[])");
            Ref array = newArray("[Ljava/lang/String;", int32_t(args.size()));
            for (size_t i = 0; i < args.size(); ++i) {
                Ref s = newString(args[i]);
                std::memcpy(&heap[array]->data[i * 4], &s, 4);
            }
            pushFrame(&it->second, Args(1, array));
            run(0);
        } catch (const JavaThrow& t) {
            frames.clear();
            std::string text = toUtf8(stringOf(t.ref));
            std::cout.flush();
            std::cerr << "Exception in thread \"main\" " << text << "\n";
            return 1;
        }
    } catch (const JavaThrow& t) {
        std::cout.flush();
        std::cerr << "Exception in thread \"main\" " << dotted(heap[t.ref]->cls->name) << "\n";
        return 1;
    }
    std::cout.flush();
    return 0;
}

/**
 * @brief Ponto de entrada do modo interpretador, chamado pelo main.
 * @param dir diretório dos .class
 * @param mainClass classe principal
 * @param args argumentos para o programa Java
 * @return código de saída
 */
int runInterpreter(const std::string& dir, const std::string& mainClass, const std::vector<std::string>& args) {
    Vm vm(dir);
    return vm.runMain(mainClass, args);
}

} // namespace jvm
