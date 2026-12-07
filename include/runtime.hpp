#ifndef JVM_RUNTIME_HPP
#define JVM_RUNTIME_HPP

#include "classfile.hpp"

#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace jvm {

/// Todo valor ocupa slots de 32 bits; long e double ocupam dois (parte baixa primeiro).
/// Uma referência é o índice do objeto no heap; 0 é null.
typedef uint32_t Slot;
typedef uint32_t Ref;

const uint16_t ACC_STATIC = 0x0008;
const uint16_t ACC_NATIVE = 0x0100;
const uint16_t ACC_INTERFACE = 0x0200;
const uint16_t ACC_ABSTRACT = 0x0400;

inline int32_t asInt(Slot s) { int32_t v; std::memcpy(&v, &s, 4); return v; }
inline Slot fromInt(int32_t v) { Slot s; std::memcpy(&s, &v, 4); return s; }
inline float asFloat(Slot s) { float v; std::memcpy(&v, &s, 4); return v; }
inline Slot fromFloat(float v) { Slot s; std::memcpy(&s, &v, 4); return s; }
inline int64_t asLong(Slot lo, Slot hi) {
    uint64_t u = (uint64_t(hi) << 32) | lo; int64_t v; std::memcpy(&v, &u, 8); return v;
}
inline double asDouble(Slot lo, Slot hi) {
    uint64_t u = (uint64_t(hi) << 32) | lo; double v; std::memcpy(&v, &u, 8); return v;
}
inline uint64_t bitsOf(int64_t v) { uint64_t u; std::memcpy(&u, &v, 8); return u; }
inline uint64_t bitsOf(double v) { uint64_t u; std::memcpy(&u, &v, 8); return u; }

struct RuntimeClass;

struct ExceptionHandler { uint16_t start, end, handler, catchType; };

struct Method {
    RuntimeClass* owner = nullptr;
    std::string name, desc;
    uint16_t flags = 0, maxStack = 0, maxLocals = 0;
    std::vector<uint8_t> code;
    std::vector<ExceptionHandler> handlers;
    int argSlots = 0;  ///< sem contar o this
    char ret = 'V';
    bool isStatic() const { return (flags & ACC_STATIC) != 0; }
};

/// Referência simbólica já resolvida para texto (Fieldref/Methodref), guardada por índice do pool.
struct MemberRef {
    bool ok = false;
    std::string cls, name, desc;
    int argSlots = 0;
    char ret = 'V';
    int fieldOffset = -1;
    std::vector<Slot>* staticSlots = nullptr;
};

/// A ficha da classe na área de métodos.
struct RuntimeClass {
    std::string name;
    RuntimeClass* super = nullptr;
    std::vector<RuntimeClass*> interfaces;
    std::unique_ptr<ClassFile> file;               ///< nulo nas classes simuladas em C++
    std::map<std::string, Method> methods;          ///< chave: nome + descritor
    std::map<std::string, int> fieldOffset;         ///< campos de instância declarados aqui
    std::map<std::string, std::vector<Slot>> statics;
    std::vector<MemberRef> refs;
    int fieldSlots = 0;                             ///< inclui os campos herdados
    bool builtin = false, isInterface = false, isAbstract = false;
    int state = 0;                                  ///< 0 carregada, 1 inicializando, 2 inicializada
};

struct Object {
    enum Kind { INSTANCE, ARRAY, STRING, BUILDER };
    Kind kind = INSTANCE;
    RuntimeClass* cls = nullptr;
    std::vector<Slot> fields;                       ///< INSTANCE: campos herdados primeiro
    std::string type;                               ///< ARRAY: descritor ("[I"); Class: nome da classe
    int32_t length = 0;                             ///< ARRAY
    std::vector<uint8_t> data;                      ///< ARRAY: length * tamanho do elemento
    std::u16string text;                            ///< STRING e StringBuilder
};

struct Frame {
    Method* method = nullptr;
    const ClassFile* cp = nullptr;                  ///< pool de constantes da classe do método (via ClassFile::pool())
    const uint8_t* code = nullptr;
    uint32_t pc = 0, opPc = 0;
    std::vector<Slot> locals, stack;

    void push(Slot s) { stack.push_back(s); }
    Slot pop() { Slot s = stack.back(); stack.pop_back(); return s; }
    void pushInt(int32_t v) { push(fromInt(v)); }
    int32_t popInt() { return asInt(pop()); }
    void pushFloat(float v) { push(fromFloat(v)); }
    float popFloat() { return asFloat(pop()); }
    void pushWide(uint64_t u) { push(Slot(u)); push(Slot(u >> 32)); }
    void pushLong(int64_t v) { pushWide(bitsOf(v)); }
    void pushDouble(double v) { pushWide(bitsOf(v)); }
    int64_t popLong() { Slot hi = pop(); Slot lo = pop(); return asLong(lo, hi); }
    double popDouble() { Slot hi = pop(); Slot lo = pop(); return asDouble(lo, hi); }
};

/// Exceção Java em andamento; atravessa o C++ até achar um catch.
struct JavaThrow { Ref ref; };

class Vm;
typedef std::vector<Slot> Args;
typedef std::function<void(Vm&, Args&, Frame&)> Native;
typedef void (*Instruction)(Vm&, Frame&);

struct Target {
    Method* method = nullptr;
    const Native* native = nullptr;
    bool found() const { return method || native; }
};

class Vm {
public:
    explicit Vm(const std::string& dir);
    int runMain(const std::string& mainClass, const std::vector<std::string>& args);

    // área de métodos
    RuntimeClass* loadClass(const std::string& name);
    void initClass(RuntimeClass* c);
    const MemberRef& memberRef(RuntimeClass* c, uint16_t index);
    std::string classNameAt(RuntimeClass* c, uint16_t index) { return c->file->className(index); }
    Target findMethod(RuntimeClass* c, const std::string& name, const std::string& desc);
    int fieldOffset(const MemberRef& r);
    std::vector<Slot>& staticField(MemberRef& r);
    bool isSubclass(const RuntimeClass* c, const std::string& target) const;
    bool isInstance(Ref r, const std::string& target);

    // heap
    Object& obj(Ref r);
    Ref alloc(Object* o);
    Ref newInstance(RuntimeClass* c);
    Ref newString(const std::u16string& s);
    Ref newString(const std::string& utf8);
    Ref intern(const std::u16string& s);
    Ref newArray(const std::string& type, int32_t length);
    static int elementSize(char type);

    // execução
    void invoke(Frame& caller, const Target& t, int argSlots);
    void pushFrame(Method* m, const Args& args);
    std::vector<Slot> callJava(Method* m, const Args& args);
    void run(size_t base);
    void unwind(Ref ex, size_t base);
    [[noreturn]] void throwNew(const std::string& cls, const std::string& msg = std::string());

    // conversões usadas pelas funções simuladas
    std::u16string stringOf(Ref r);
    std::u16string formatValue(char type, const Slot* v);
    std::u16string& textOf(Ref r);
    std::ostream& stream(Ref printStream);

    std::string dir;
    std::map<std::string, std::unique_ptr<RuntimeClass>> classes;
    std::vector<std::unique_ptr<Object>> heap;
    std::vector<std::unique_ptr<Frame>> frames;
    std::vector<size_t> bases;
    std::vector<Slot> retval;
    std::unordered_map<std::string, Native> natives;
    std::map<std::u16string, Ref> interned;
    Instruction table[256];
    RuntimeClass* stringClass = nullptr;
    RuntimeClass* objectClass = nullptr;
    Ref outRef = 0, errRef = 0;

private:
    RuntimeClass* defineBuiltin(const std::string& name, const std::string& super, int slots,
                                bool iface = false, const std::vector<std::string>& ifaces = {});
    void defineBuiltins();
    void registerNatives();
    void buildTable();
};

int runInterpreter(const std::string& dir, const std::string& mainClass, const std::vector<std::string>& args);
std::u16string toUtf16(const std::string& s);
std::string toUtf8(const std::u16string& s);
std::string javaNumber(double d, bool isFloat);
std::string dotted(std::string s);
int argSlotsOf(const std::string& desc);
int widthOf(char type);

} // namespace jvm
#endif
