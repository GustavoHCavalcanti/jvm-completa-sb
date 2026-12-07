// Leitor de arquivos .class (Entrega 1): carrega o arquivo e monta as estruturas da especificação.
#include "classfile.hpp"

#include <cstring>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>

namespace jvm {
namespace reader {

/**
 * @brief Acrescenta um caractere (code point) ao texto em UTF-8.
 * @param out texto de saída
 * @param cp code point Unicode
 */
void appendUtf8(std::string& out, uint32_t cp) {
    if (cp <= 0x7f) {
        out += char(cp);
    } else if (cp <= 0x7ff) {
        out += char(0xc0 | (cp >> 6));
        out += char(0x80 | (cp & 0x3f));
    } else if (cp <= 0xffff) {
        out += char(0xe0 | (cp >> 12));
        out += char(0x80 | ((cp >> 6) & 0x3f));
        out += char(0x80 | (cp & 0x3f));
    } else {
        out += char(0xf0 | (cp >> 18));
        out += char(0x80 | ((cp >> 12) & 0x3f));
        out += char(0x80 | ((cp >> 6) & 0x3f));
        out += char(0x80 | (cp & 0x3f));
    }
}

/**
 * @brief Converte o Modified UTF-8 do .class para UTF-8 comum.
 *
 * No .class o caractere 0 ocupa 2 bytes e caracteres acima de 0xFFFF vêm como dois
 * caracteres de 3 bytes (par surrogate). Primeiro lê os caracteres de 16 bits e depois
 * junta os pares.
 * @param b bytes da entrada Utf8
 * @return o texto em UTF-8
 */
std::string decodeModifiedUtf8(const std::vector<uint8_t>& b) {
    std::vector<uint16_t> units;
    size_t i = 0;
    while (i < b.size()) {
        uint8_t x = b[i++];
        uint16_t c;
        if (x >= 0x01 && x <= 0x7f) {
            c = x;
        } else if ((x & 0xe0) == 0xc0) {
            if (i >= b.size() || (b[i] & 0xc0) != 0x80) throw std::runtime_error("Modified UTF-8 inválido");
            c = uint16_t(((x & 0x1f) << 6) | (b[i++] & 0x3f));
            if (c != 0 && c < 0x80) throw std::runtime_error("Modified UTF-8 não canônico");
        } else if ((x & 0xf0) == 0xe0) {
            if (i + 1 >= b.size() || (b[i] & 0xc0) != 0x80 || (b[i + 1] & 0xc0) != 0x80)
                throw std::runtime_error("Modified UTF-8 inválido");
            c = uint16_t(((x & 0x0f) << 12) | ((b[i] & 0x3f) << 6) | (b[i + 1] & 0x3f));
            i += 2;
            if (c < 0x800) throw std::runtime_error("Modified UTF-8 não canônico");
        } else {
            throw std::runtime_error("byte inválido em Modified UTF-8");
        }
        units.push_back(c);
    }

    std::string out;
    for (size_t k = 0; k < units.size(); k++) {
        uint32_t c = units[k];
        bool high = c >= 0xd800 && c <= 0xdbff;
        bool low = c >= 0xdc00 && c <= 0xdfff;
        if (high) {
            if (k + 1 >= units.size() || units[k + 1] < 0xdc00 || units[k + 1] > 0xdfff)
                throw std::runtime_error("par surrogate inválido em Modified UTF-8");
            c = 0x10000 + ((c - 0xd800) << 10) + (units[++k] - 0xdc00);
        } else if (low) {
            throw std::runtime_error("par surrogate inválido em Modified UTF-8");
        }
        appendUtf8(out, c);
    }
    return out;
}

} // namespace reader
using namespace reader;

/**
 * @brief Põe um texto entre aspas, escapando caracteres de controle, para exibir Utf8 e String.
 * @param text texto
 * @return o texto entre aspas
 */
std::string quoted(const std::string& text) {
    std::ostringstream out;
    out << '"';
    for (unsigned char c : text) {
        if (c == '\\') out << "\\\\";
        else if (c == '"') out << "\\\"";
        else if (c == '\n') out << "\\n";
        else if (c == '\r') out << "\\r";
        else if (c == '\t') out << "\\t";
        else if (c == 0) out << "\\u0000";
        else if (c < 0x20 || c == 0x7f) out << "\\x" << std::hex << std::setw(2) << std::setfill('0') << unsigned(c) << std::dec;
        else out << char(c);
    }
    out << '"';
    return out.str();
}

/**
 * @brief Lê o arquivo .class inteiro para a memória e monta as estruturas.
 * @param path caminho do arquivo
 */
ClassFile::ClassFile(const std::string& path) {
    std::ifstream file(path.c_str(), std::ios::binary);
    if (!file) throw std::runtime_error("não foi possível abrir: " + path);
    file.seekg(0, std::ios::end);
    std::streamoff size = file.tellg();
    if (size < 0) throw std::runtime_error("não foi possível medir o arquivo");
    if (uint64_t(size) > 512ull * 1024 * 1024) throw std::runtime_error("arquivo excessivamente grande (>512 MiB)");
    data_.resize(size_t(size));
    file.seekg(0);
    if (size && !file.read(reinterpret_cast<char*>(&data_[0]), size)) throw std::runtime_error("falha ao ler arquivo");
    parse();
}

/**
 * @brief Lê o ClassFile na ordem da especificação (JVMS 4.1).
 *
 * magic, versão, pool de constantes, flags, this_class, super_class, interfaces,
 * campos, métodos e atributos. No fim confere se não sobraram bytes e se os índices
 * de classe apontam para entradas Class.
 */
void ClassFile::parse() {
    ByteReader r(data_);
    if (r.u4() != 0xcafebabe) throw std::runtime_error("assinatura inválida; esperado CAFEBABE");
    minor_ = r.u2();
    major_ = r.u2();
    readConstantPool(r);
    checkConstantPool();

    flags_ = r.u2();
    thisClass_ = r.u2();
    superClass_ = r.u2();
    uint16_t count = r.u2();
    for (uint16_t i = 0; i < count; i++) interfaces_.push_back(r.u2());

    fields_ = readMembers(r);
    methods_ = readMembers(r);
    attributes_ = readAttributes(r);
    if (r.remaining()) throw std::runtime_error("bytes excedentes após ClassFile");

    std::vector<uint16_t> classIndexes = interfaces_;
    classIndexes.push_back(thisClass_);
    if (superClass_) classIndexes.push_back(superClass_);  // só java/lang/Object tem super_class 0
    for (uint16_t index : classIndexes)
        if (!index || index >= pool_.size() || pool_[index].tag != 7)
            throw std::runtime_error("índice de classe inválido no ClassFile");
}

/**
 * @brief Lê o pool de constantes. A posição 0 não é usada.
 *
 * Long e Double ocupam duas posições; a segunda fica com tag 0.
 * @param r leitor posicionado no constant_pool_count
 */
void ClassFile::readConstantPool(ByteReader& r) {
    uint16_t count = r.u2();
    if (count == 0) throw std::runtime_error("constant_pool_count inválido");
    pool_.resize(count);
    for (uint16_t i = 1; i < count; i++) {
        CpEntry& e = pool_[i];
        e.tag = r.u1();
        switch (e.tag) {
            case 1:  // Utf8
                e.text = decodeModifiedUtf8(r.bytes(r.u2()));
                break;
            case 3: case 4:  // Integer, Float
                e.bits = r.u4();
                break;
            case 5: case 6:  // Long, Double
                e.wide = r.u8();
                if (i + 1 >= count) throw std::runtime_error("Long/Double sem slot de continuação");
                i++;
                break;
            case 7: case 8: case 16:  // Class, String, MethodType
                e.a = r.u2();
                break;
            case 9: case 10: case 11: case 12: case 18:  // refs, NameAndType, InvokeDynamic
                e.a = r.u2();
                e.b = r.u2();
                break;
            case 15:  // MethodHandle
                e.a = r.u1();
                e.b = r.u2();
                break;
            default:
                throw std::runtime_error("tag constant pool desconhecida: " + std::to_string(e.tag));
        }
    }
}

/**
 * @brief Confere se cada entrada do pool aponta para entradas do tipo certo.
 *
 * Exemplo: um Methodref precisa apontar para um Class e para um NameAndType.
 */
void ClassFile::checkConstantPool() const {
    for (size_t i = 1; i < pool_.size(); i++) {
        const CpEntry& e = pool_[i];
        auto require = [&](uint16_t index, uint8_t tag) {
            if (!index || index >= pool_.size() || pool_[index].tag != tag)
                throw std::runtime_error("referência inválida na constant pool #" + std::to_string(i));
        };
        switch (e.tag) {
            case 7: case 8: case 16: require(e.a, 1); break;
            case 9: case 10: case 11: require(e.a, 7); require(e.b, 12); break;
            case 12: require(e.a, 1); require(e.b, 1); break;
            case 18: require(e.b, 12); break;
            case 15:
                if (e.a < 1 || e.a > 9 || !e.b || e.b >= pool_.size() || pool_[e.b].tag < 9 || pool_[e.b].tag > 11)
                    throw std::runtime_error("MethodHandle inválido na constant pool");
                break;
            default: break;
        }
    }
}

/**
 * @brief Lê a lista de campos ou de métodos.
 * @param r leitor posicionado no fields_count ou methods_count
 * @return os membros lidos
 */
std::vector<Member> ClassFile::readMembers(ByteReader& r) const {
    std::vector<Member> list(r.u2());
    for (Member& m : list) {
        m.flags = r.u2();
        m.nameIndex = r.u2();
        m.descriptorIndex = r.u2();
        m.attributes = readAttributes(r);
        utf8(m.nameIndex);
        utf8(m.descriptorIndex);
    }
    return list;
}

/**
 * @brief Lê uma lista de atributos guardando o conteúdo cru; o exibidor e a JVM interpretam depois.
 * @param r leitor posicionado no attributes_count
 * @return os atributos lidos
 */
std::vector<Attribute> ClassFile::readAttributes(ByteReader& r) const {
    std::vector<Attribute> list(r.u2());
    for (Attribute& a : list) {
        a.nameIndex = r.u2();
        uint32_t length = r.u4();
        if (length > r.remaining()) throw std::runtime_error("attribute_length excede o arquivo");
        a.name = utf8(a.nameIndex);
        a.info = r.bytes(length);
    }
    return list;
}

/**
 * @brief Acessa uma entrada do pool conferindo índice e tag.
 * @param index índice no pool
 * @param tag tag esperada
 * @return a entrada
 */
const CpEntry& ClassFile::entry(uint16_t index, uint8_t tag) const {
    if (!index || index >= pool_.size() || pool_[index].tag != tag) {
        if (tag == 1) throw std::runtime_error("índice #" + std::to_string(index) + " não aponta para Utf8");
        throw std::runtime_error("índice #" + std::to_string(index) + " não aponta para a constante esperada");
    }
    return pool_[index];
}

/**
 * @brief Texto de uma entrada Utf8 do pool.
 * @param index índice no pool
 * @return o texto
 */
std::string ClassFile::utf8(uint16_t index) const { return entry(index, 1).text; }

/**
 * @brief Descreve uma entrada do pool seguindo as referências até o texto.
 *
 * Exemplo: um Methodref vira java/io/PrintStream.println:(I)V.
 * @param index índice no pool
 * @return a descrição
 */
std::string ClassFile::cpDescription(uint16_t index) const {
    if (!index || index >= pool_.size() || pool_[index].tag == 0)
        return "<índice inválido #" + std::to_string(index) + ">";
    const CpEntry& e = pool_[index];
    std::ostringstream out;
    switch (e.tag) {
        case 1: return e.text;
        case 3: return std::to_string(int32_t(e.bits));
        case 4: {
            float f;
            std::memcpy(&f, &e.bits, 4);
            out << std::setprecision(std::numeric_limits<float>::max_digits10) << f;
            return out.str();
        }
        case 5: return std::to_string(int64_t(e.wide));
        case 6: {
            double d;
            std::memcpy(&d, &e.wide, 8);
            out << std::setprecision(std::numeric_limits<double>::max_digits10) << d;
            return out.str();
        }
        case 7: case 16: return cpDescription(e.a);
        case 8: return quoted(cpDescription(e.a));
        case 9: case 10: case 11: {
            const CpEntry& nt = pool_[e.b];
            return cpDescription(e.a) + "." + cpDescription(nt.a) + ":" + cpDescription(nt.b);
        }
        case 12: return cpDescription(e.a) + ":" + cpDescription(e.b);
        case 15: return "kind=" + std::to_string(e.a) + " #" + std::to_string(e.b) + " " + cpDescription(e.b);
        case 18: return "bootstrap=" + std::to_string(e.a) + " " + cpDescription(e.b);
        default: return "<invalid>";
    }
}

} // namespace jvm
