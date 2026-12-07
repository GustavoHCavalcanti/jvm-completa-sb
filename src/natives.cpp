// Partes da biblioteca Java simuladas em C++. Quando o programa chama uma delas,
// a JVM executa a função daqui no lugar do bytecode.
#include "runtime.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <sstream>

namespace jvm {
namespace lib {

/**
 * @brief toUpperCase/toLowerCase para letras sem e com acento (ASCII e Latin-1).
 * @param s texto
 * @param upper true para maiúsculas
 * @return o texto convertido
 */
std::u16string changeCase(std::u16string s, bool upper) {
    for (char16_t& c : s) {
        bool isLower = (c >= u'a' && c <= u'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7);
        bool isUpper = (c >= u'A' && c <= u'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7);
        if (upper && isLower) c = char16_t(c - 32);
        if (!upper && isUpper) c = char16_t(c + 32);
    }
    return s;
}

/**
 * @brief Confere um índice de String e lança StringIndexOutOfBoundsException se estiver fora.
 * @param vm máquina virtual
 * @param index índice
 * @param length tamanho do texto
 */
void checkIndex(Vm& vm, int32_t index, size_t length) {
    if (index < 0 || size_t(index) >= length)
        vm.throwNew("java/lang/StringIndexOutOfBoundsException", "index " + std::to_string(index) + ", length " + std::to_string(length));
}

/**
 * @brief Integer.parseInt: sinal opcional e dígitos, conferindo estouro.
 * @param vm máquina virtual
 * @param r String com o número
 * @return o número
 */
int32_t parseInt(Vm& vm, Ref r) {
    const std::u16string& s = vm.textOf(r);
    std::string error = "For input string: \"" + toUtf8(s) + "\"";
    size_t i = (!s.empty() && (s[0] == u'-' || s[0] == u'+')) ? 1 : 0;
    if (i >= s.size()) vm.throwNew("java/lang/NumberFormatException", error);
    int64_t v = 0;
    for (; i < s.size(); ++i) {
        if (s[i] < u'0' || s[i] > u'9') vm.throwNew("java/lang/NumberFormatException", error);
        v = v * 10 + (s[i] - u'0');
        if (v > 2147483648LL) vm.throwNew("java/lang/NumberFormatException", error);
    }
    if (s[0] == u'-') v = -v;
    if (v > INT32_MAX) vm.throwNew("java/lang/NumberFormatException", error);
    return int32_t(v);
}

} // namespace lib
using namespace lib;

/**
 * @brief Registra as funções da biblioteca Java simuladas em C++.
 *
 * A chave é classe.nome+descritor, por exemplo java/io/PrintStream.println(I)V. findMethod()
 * usa essa tabela quando a busca chega a uma classe simulada. Os argumentos chegam em a
 * (a[0] é o this nos métodos de instância) e o retorno é empilhado em f.
 */
void Vm::registerNatives() {
    auto def = [this](const std::string& key, Native fn) { natives[key] = fn; };

    // Object
    def("java/lang/Object.<init>()V", [](Vm&, Args&, Frame&) {});
    def("java/lang/Object.hashCode()I", [](Vm&, Args& a, Frame& f) { f.push(a[0]); });
    def("java/lang/Object.equals(Ljava/lang/Object;)Z", [](Vm&, Args& a, Frame& f) { f.pushInt(a[0] == a[1]); });
    def("java/lang/Object.toString()Ljava/lang/String;", [](Vm& vm, Args& a, Frame& f) {
        Object& o = vm.obj(a[0]);
        std::ostringstream text;
        text << (o.kind == Object::ARRAY ? o.type : dotted(o.cls->name)) << "@" << std::hex << a[0];
        f.push(vm.newString(text.str()));
    });

    // System.out e System.err: print e println de cada tipo
    for (std::string type : {"I", "J", "F", "D", "C", "Z", "Ljava/lang/String;", "Ljava/lang/Object;", "[C"}) {
        char t = type[0];
        def("java/io/PrintStream.print(" + type + ")V", [t](Vm& vm, Args& a, Frame&) {
            std::string text = toUtf8(vm.formatValue(t, &a[1]));
            vm.stream(a[0]) << text;
        });
        def("java/io/PrintStream.println(" + type + ")V", [t](Vm& vm, Args& a, Frame&) {
            std::string text = toUtf8(vm.formatValue(t, &a[1]));
            vm.stream(a[0]) << text << '\n';
        });
    }
    def("java/io/PrintStream.println()V", [](Vm& vm, Args& a, Frame&) { vm.stream(a[0]) << '\n'; });

    // System
    def("java/lang/System.currentTimeMillis()J", [](Vm&, Args&, Frame& f) {
        auto now = std::chrono::system_clock::now().time_since_epoch();
        f.pushLong(std::chrono::duration_cast<std::chrono::milliseconds>(now).count());
    });
    def("java/lang/System.nanoTime()J", [](Vm&, Args&, Frame& f) {
        auto now = std::chrono::steady_clock::now().time_since_epoch();
        f.pushLong(std::chrono::duration_cast<std::chrono::nanoseconds>(now).count());
    });
    def("java/lang/System.exit(I)V", [](Vm&, Args& a, Frame&) {
        std::cout.flush();
        std::exit(asInt(a[0]));
    });
    def("java/lang/System.arraycopy(Ljava/lang/Object;ILjava/lang/Object;II)V", [](Vm& vm, Args& a, Frame&) {
        Object& src = vm.obj(a[0]);
        Object& dst = vm.obj(a[2]);
        int32_t from = asInt(a[1]), to = asInt(a[3]), count = asInt(a[4]);
        if (src.kind != Object::ARRAY || dst.kind != Object::ARRAY || src.type[1] != dst.type[1])
            vm.throwNew("java/lang/ArrayStoreException", "arraycopy: type mismatch");
        if (from < 0 || to < 0 || count < 0 || int64_t(from) + count > src.length || int64_t(to) + count > dst.length)
            vm.throwNew("java/lang/ArrayIndexOutOfBoundsException", "arraycopy: last index out of bounds");
        size_t size = size_t(elementSize(src.type[1]));
        if (count) std::memmove(&dst.data[size_t(to) * size], &src.data[size_t(from) * size], size_t(count) * size);
    });

    // String
    def("java/lang/String.<init>()V", [](Vm&, Args&, Frame&) {});
    def("java/lang/String.<init>(Ljava/lang/String;)V", [](Vm& vm, Args& a, Frame&) {
        std::u16string s = vm.textOf(a[1]);
        vm.textOf(a[0]) = s;
    });
    def("java/lang/String.<init>([C)V", [](Vm& vm, Args& a, Frame&) {
        std::u16string s = vm.formatValue('[', &a[1]);
        vm.textOf(a[0]) = s;
    });
    def("java/lang/String.length()I", [](Vm& vm, Args& a, Frame& f) { f.pushInt(int32_t(vm.textOf(a[0]).size())); });
    def("java/lang/String.isEmpty()Z", [](Vm& vm, Args& a, Frame& f) { f.pushInt(vm.textOf(a[0]).empty()); });
    def("java/lang/String.charAt(I)C", [](Vm& vm, Args& a, Frame& f) {
        const std::u16string& s = vm.textOf(a[0]);
        checkIndex(vm, asInt(a[1]), s.size());
        f.push(s[size_t(asInt(a[1]))]);
    });
    def("java/lang/String.equals(Ljava/lang/Object;)Z", [](Vm& vm, Args& a, Frame& f) {
        f.pushInt(a[1] && vm.obj(a[1]).kind == Object::STRING && vm.textOf(a[0]) == vm.textOf(a[1]));
    });
    def("java/lang/String.hashCode()I", [](Vm& vm, Args& a, Frame& f) {
        uint32_t h = 0;
        for (char16_t c : vm.textOf(a[0])) h = 31 * h + c;  // s[0]*31^(n-1) + ... + s[n-1]
        f.push(h);
    });
    auto compareTo = [](Vm& vm, Args& a, Frame& f) {
        const std::u16string& x = vm.textOf(a[0]);
        const std::u16string& y = vm.textOf(a[1]);
        size_t n = std::min(x.size(), y.size());
        for (size_t i = 0; i < n; ++i)
            if (x[i] != y[i]) return f.pushInt(int32_t(x[i]) - int32_t(y[i]));
        f.pushInt(int32_t(x.size()) - int32_t(y.size()));
    };
    def("java/lang/String.compareTo(Ljava/lang/String;)I", compareTo);
    def("java/lang/String.compareTo(Ljava/lang/Object;)I", compareTo);
    def("java/lang/String.toString()Ljava/lang/String;", [](Vm&, Args& a, Frame& f) { f.push(a[0]); });
    def("java/lang/String.concat(Ljava/lang/String;)Ljava/lang/String;", [](Vm& vm, Args& a, Frame& f) {
        f.push(vm.newString(vm.textOf(a[0]) + vm.textOf(a[1])));
    });
    auto substring = [](Vm& vm, Args& a, Frame& f, int32_t begin, int32_t end) {
        std::u16string s = vm.textOf(a[0]);
        if (begin < 0 || end < begin || size_t(end) > s.size())
            vm.throwNew("java/lang/StringIndexOutOfBoundsException",
                        "begin " + std::to_string(begin) + ", end " + std::to_string(end) + ", length " + std::to_string(s.size()));
        f.push(vm.newString(s.substr(size_t(begin), size_t(end - begin))));
    };
    def("java/lang/String.substring(I)Ljava/lang/String;", [substring](Vm& vm, Args& a, Frame& f) {
        substring(vm, a, f, asInt(a[1]), int32_t(vm.textOf(a[0]).size()));
    });
    def("java/lang/String.substring(II)Ljava/lang/String;", [substring](Vm& vm, Args& a, Frame& f) {
        substring(vm, a, f, asInt(a[1]), asInt(a[2]));
    });
    def("java/lang/String.indexOf(I)I", [](Vm& vm, Args& a, Frame& f) {
        size_t p = vm.textOf(a[0]).find(char16_t(a[1]));
        f.pushInt(p == std::u16string::npos ? -1 : int32_t(p));
    });
    def("java/lang/String.indexOf(Ljava/lang/String;)I", [](Vm& vm, Args& a, Frame& f) {
        size_t p = vm.textOf(a[0]).find(vm.textOf(a[1]));
        f.pushInt(p == std::u16string::npos ? -1 : int32_t(p));
    });
    def("java/lang/String.contains(Ljava/lang/CharSequence;)Z", [](Vm& vm, Args& a, Frame& f) {
        f.pushInt(vm.textOf(a[0]).find(vm.textOf(a[1])) != std::u16string::npos);
    });
    def("java/lang/String.startsWith(Ljava/lang/String;)Z", [](Vm& vm, Args& a, Frame& f) {
        f.pushInt(vm.textOf(a[0]).compare(0, vm.textOf(a[1]).size(), vm.textOf(a[1])) == 0);
    });
    def("java/lang/String.toUpperCase()Ljava/lang/String;", [](Vm& vm, Args& a, Frame& f) {
        f.push(vm.newString(changeCase(vm.textOf(a[0]), true)));
    });
    def("java/lang/String.toLowerCase()Ljava/lang/String;", [](Vm& vm, Args& a, Frame& f) {
        f.push(vm.newString(changeCase(vm.textOf(a[0]), false)));
    });
    def("java/lang/String.trim()Ljava/lang/String;", [](Vm& vm, Args& a, Frame& f) {
        std::u16string s = vm.textOf(a[0]);
        size_t begin = 0, end = s.size();
        while (begin < end && s[begin] <= u' ') begin++;
        while (end > begin && s[end - 1] <= u' ') end--;
        f.push(vm.newString(s.substr(begin, end - begin)));
    });
    def("java/lang/String.replace(CC)Ljava/lang/String;", [](Vm& vm, Args& a, Frame& f) {
        std::u16string s = vm.textOf(a[0]);
        std::replace(s.begin(), s.end(), char16_t(a[1]), char16_t(a[2]));
        f.push(vm.newString(s));
    });
    def("java/lang/String.toCharArray()[C", [](Vm& vm, Args& a, Frame& f) {
        std::u16string s = vm.textOf(a[0]);
        Ref r = vm.newArray("[C", int32_t(s.size()));
        if (!s.empty()) std::memcpy(vm.heap[r]->data.data(), s.data(), s.size() * 2);
        f.push(r);
    });
    for (std::string type : {"I", "J", "F", "D", "C", "Z", "Ljava/lang/Object;", "[C"}) {
        char t = type[0];
        def("java/lang/String.valueOf(" + type + ")Ljava/lang/String;", [t](Vm& vm, Args& a, Frame& f) {
            f.push(vm.newString(vm.formatValue(t, &a[0])));
        });
    }

    // StringBuilder e StringBuffer: o texto mutável fica no próprio objeto
    for (std::string cls : {"java/lang/StringBuilder", "java/lang/StringBuffer"}) {
        std::string self = "L" + cls + ";";
        def(cls + ".<init>()V", [](Vm&, Args&, Frame&) {});
        def(cls + ".<init>(I)V", [](Vm&, Args&, Frame&) {});
        def(cls + ".<init>(Ljava/lang/String;)V", [](Vm& vm, Args& a, Frame&) {
            std::u16string s = vm.textOf(a[1]);
            vm.textOf(a[0]) = s;
        });
        for (std::string type : {"I", "J", "F", "D", "C", "Z", "Ljava/lang/String;", "Ljava/lang/Object;",
                                 "Ljava/lang/CharSequence;", "[C"}) {
            char t = type[0];
            def(cls + ".append(" + type + ")" + self, [t](Vm& vm, Args& a, Frame& f) {
                std::u16string s = vm.formatValue(t, &a[1]);
                vm.textOf(a[0]) += s;
                f.push(a[0]);
            });
        }
        def(cls + ".toString()Ljava/lang/String;", [](Vm& vm, Args& a, Frame& f) {
            std::u16string s = vm.textOf(a[0]);
            f.push(vm.newString(s));
        });
        def(cls + ".length()I", [](Vm& vm, Args& a, Frame& f) { f.pushInt(int32_t(vm.textOf(a[0]).size())); });
        def(cls + ".charAt(I)C", [](Vm& vm, Args& a, Frame& f) {
            const std::u16string& s = vm.textOf(a[0]);
            checkIndex(vm, asInt(a[1]), s.size());
            f.push(s[size_t(asInt(a[1]))]);
        });
        def(cls + ".setLength(I)V", [](Vm& vm, Args& a, Frame&) { vm.textOf(a[0]).resize(size_t(asInt(a[1]))); });
        def(cls + ".reverse()" + self, [](Vm& vm, Args& a, Frame& f) {
            std::u16string& s = vm.textOf(a[0]);
            std::reverse(s.begin(), s.end());
            f.push(a[0]);
        });
    }

    // Integer, Long, Double...: o valor primitivo fica no slot 0 (e 1, se for long ou double)
    struct Box { std::string cls, unbox; char prim; };
    for (const Box& b : {Box{"java/lang/Integer", "intValue", 'I'}, Box{"java/lang/Long", "longValue", 'J'},
                         Box{"java/lang/Double", "doubleValue", 'D'}, Box{"java/lang/Float", "floatValue", 'F'},
                         Box{"java/lang/Character", "charValue", 'C'}, Box{"java/lang/Boolean", "booleanValue", 'Z'}}) {
        std::string prim(1, b.prim), cls = b.cls;
        char t = b.prim;
        size_t width = size_t(widthOf(t));
        def(cls + ".valueOf(" + prim + ")L" + cls + ";", [cls, width](Vm& vm, Args& a, Frame& f) {
            Ref r = vm.newInstance(vm.classes.at(cls).get());
            for (size_t i = 0; i < width; ++i) vm.heap[r]->fields[i] = a[i];
            f.push(r);
        });
        def(cls + "." + b.unbox + "()" + prim, [width](Vm& vm, Args& a, Frame& f) {
            for (size_t i = 0; i < width; ++i) f.push(vm.obj(a[0]).fields[i]);
        });
        def(cls + ".toString()Ljava/lang/String;", [t](Vm& vm, Args& a, Frame& f) {
            std::vector<Slot> value = vm.obj(a[0]).fields;
            f.push(vm.newString(vm.formatValue(t, value.data())));
        });
        def(cls + ".toString(" + prim + ")Ljava/lang/String;", [t](Vm& vm, Args& a, Frame& f) {
            f.push(vm.newString(vm.formatValue(t, &a[0])));
        });
        def(cls + ".equals(Ljava/lang/Object;)Z", [](Vm& vm, Args& a, Frame& f) {
            f.pushInt(a[1] && vm.obj(a[1]).cls == vm.obj(a[0]).cls && vm.obj(a[1]).fields == vm.obj(a[0]).fields);
        });
        def(cls + ".hashCode()I", [](Vm& vm, Args& a, Frame& f) {
            const std::vector<Slot>& v = vm.obj(a[0]).fields;
            f.push(v.size() == 2 ? v[0] ^ v[1] : v[0]);
        });
    }
    def("java/lang/Integer.parseInt(Ljava/lang/String;)I", [](Vm& vm, Args& a, Frame& f) { f.pushInt(parseInt(vm, a[0])); });
    def("java/lang/Character.isDigit(C)Z", [](Vm&, Args& a, Frame& f) { f.pushInt(a[0] >= u'0' && a[0] <= u'9'); });
    def("java/lang/Character.isLetter(C)Z", [](Vm&, Args& a, Frame& f) {
        char16_t c = char16_t(a[0]);
        f.pushInt(changeCase(std::u16string(1, c), true) != changeCase(std::u16string(1, c), false));
    });
    def("java/lang/Character.toUpperCase(C)C", [](Vm&, Args& a, Frame& f) {
        f.push(changeCase(std::u16string(1, char16_t(a[0])), true)[0]);
    });
    def("java/lang/Character.toLowerCase(C)C", [](Vm&, Args& a, Frame& f) {
        f.push(changeCase(std::u16string(1, char16_t(a[0])), false)[0]);
    });

    // Math
    def("java/lang/Math.abs(I)I", [](Vm&, Args& a, Frame& f) { f.push(asInt(a[0]) < 0 ? Slot(0) - a[0] : a[0]); });
    def("java/lang/Math.abs(D)D", [](Vm&, Args& a, Frame& f) { f.pushDouble(std::fabs(asDouble(a[0], a[1]))); });
    def("java/lang/Math.max(II)I", [](Vm&, Args& a, Frame& f) { f.pushInt(std::max(asInt(a[0]), asInt(a[1]))); });
    def("java/lang/Math.min(II)I", [](Vm&, Args& a, Frame& f) { f.pushInt(std::min(asInt(a[0]), asInt(a[1]))); });
    def("java/lang/Math.max(DD)D", [](Vm&, Args& a, Frame& f) { f.pushDouble(std::max(asDouble(a[0], a[1]), asDouble(a[2], a[3]))); });
    def("java/lang/Math.min(DD)D", [](Vm&, Args& a, Frame& f) { f.pushDouble(std::min(asDouble(a[0], a[1]), asDouble(a[2], a[3]))); });
    def("java/lang/Math.sqrt(D)D", [](Vm&, Args& a, Frame& f) { f.pushDouble(std::sqrt(asDouble(a[0], a[1]))); });
    def("java/lang/Math.pow(DD)D", [](Vm&, Args& a, Frame& f) { f.pushDouble(std::pow(asDouble(a[0], a[1]), asDouble(a[2], a[3]))); });
    def("java/lang/Math.floor(D)D", [](Vm&, Args& a, Frame& f) { f.pushDouble(std::floor(asDouble(a[0], a[1]))); });
    def("java/lang/Math.ceil(D)D", [](Vm&, Args& a, Frame& f) { f.pushDouble(std::ceil(asDouble(a[0], a[1]))); });

    // Throwable: slot 0 = mensagem, slot 1 = causa
    def("java/lang/Throwable.<init>()V", [](Vm&, Args&, Frame&) {});
    def("java/lang/Throwable.<init>(Ljava/lang/String;)V", [](Vm& vm, Args& a, Frame&) { vm.obj(a[0]).fields[0] = a[1]; });
    def("java/lang/Throwable.<init>(Ljava/lang/String;Ljava/lang/Throwable;)V", [](Vm& vm, Args& a, Frame&) {
        vm.obj(a[0]).fields[0] = a[1];
        vm.obj(a[0]).fields[1] = a[2];
    });
    def("java/lang/Throwable.getMessage()Ljava/lang/String;", [](Vm& vm, Args& a, Frame& f) { f.push(vm.obj(a[0]).fields[0]); });
    def("java/lang/Throwable.getCause()Ljava/lang/Throwable;", [](Vm& vm, Args& a, Frame& f) { f.push(vm.obj(a[0]).fields[1]); });
    def("java/lang/Throwable.toString()Ljava/lang/String;", [](Vm& vm, Args& a, Frame& f) {
        Object& o = vm.obj(a[0]);
        std::u16string s = toUtf16(dotted(o.cls->name));
        if (o.fields[0]) s += u": " + vm.textOf(o.fields[0]);
        f.push(vm.newString(s));
    });
    def("java/lang/Throwable.printStackTrace()V", [](Vm& vm, Args& a, Frame&) {
        std::string text = toUtf8(vm.stringOf(a[0]));
        std::cout.flush();
        std::cerr << text << "\n";
    });

    // Enum: slot 0 = nome, slot 1 = ordinal
    def("java/lang/Enum.<init>(Ljava/lang/String;I)V", [](Vm& vm, Args& a, Frame&) {
        vm.obj(a[0]).fields[0] = a[1];
        vm.obj(a[0]).fields[1] = a[2];
    });
    def("java/lang/Enum.name()Ljava/lang/String;", [](Vm& vm, Args& a, Frame& f) { f.push(vm.obj(a[0]).fields[0]); });
    def("java/lang/Enum.toString()Ljava/lang/String;", [](Vm& vm, Args& a, Frame& f) { f.push(vm.obj(a[0]).fields[0]); });
    def("java/lang/Enum.ordinal()I", [](Vm& vm, Args& a, Frame& f) { f.push(vm.obj(a[0]).fields[1]); });
}

} // namespace jvm
