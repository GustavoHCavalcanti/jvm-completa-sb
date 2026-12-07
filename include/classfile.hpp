#ifndef JVM_CLASSFILE_HPP
#define JVM_CLASSFILE_HPP

#include <cstdint>
#include <iosfwd>
#include <stdexcept>
#include <string>
#include <vector>

namespace jvm {

/// Lê números big-endian de um trecho de bytes, conferindo se não passa do fim.
class ByteReader {
public:
    explicit ByteReader(const std::vector<uint8_t>& data) : data_(data), pos_(0) {}
    size_t remaining() const { return data_.size() - pos_; }
    uint8_t u1() {
        need(1);
        return data_[pos_++];
    }
    uint16_t u2() {
        uint16_t hi = u1();
        return uint16_t((hi << 8) | u1());
    }
    uint32_t u4() {
        uint32_t hi = u2();
        return (hi << 16) | u2();
    }
    uint64_t u8() {
        uint64_t hi = u4();
        return (hi << 32) | u4();
    }
    std::vector<uint8_t> bytes(size_t n) {
        need(n);
        std::vector<uint8_t> out(data_.begin() + long(pos_), data_.begin() + long(pos_ + n));
        pos_ += n;
        return out;
    }

private:
    const std::vector<uint8_t>& data_;
    size_t pos_;
    void need(size_t n) const {
        if (n > remaining()) throw std::runtime_error("arquivo truncado ou estrutura fora dos limites");
    }
};

/// Uma entrada do pool de constantes. Os campos usados dependem da tag.
struct CpEntry {
    uint8_t tag = 0;       ///< 0 marca o segundo slot de Long/Double
    uint16_t a = 0, b = 0; ///< índices para outras entradas (Class, NameAndType, Methodref...)
    uint32_t bits = 0;     ///< Integer e Float
    uint64_t wide = 0;     ///< Long e Double
    std::string text;      ///< Utf8, já convertido para UTF-8 comum
};

struct Attribute {
    uint16_t nameIndex = 0;
    std::string name;
    std::vector<uint8_t> info;
};

/// Campo ou método.
struct Member {
    uint16_t flags = 0, nameIndex = 0, descriptorIndex = 0;
    std::vector<Attribute> attributes;
};

std::string quoted(const std::string& text);

/// Um arquivo .class lido para a memória (leitor da Entrega 1).
class ClassFile {
public:
    explicit ClassFile(const std::string& path);

    void display(std::ostream& out) const;  // exibidor (--viewer), em viewer.cpp

    std::string utf8(uint16_t index) const;
    std::string cpDescription(uint16_t index) const;
    std::string className(uint16_t classIndex) const { return utf8(entry(classIndex, 7).a); }

    const std::vector<CpEntry>& pool() const { return pool_; }
    uint16_t accessFlags() const { return flags_; }
    uint16_t thisClass() const { return thisClass_; }
    uint16_t superClass() const { return superClass_; }
    const std::vector<uint16_t>& interfaces() const { return interfaces_; }
    const std::vector<Member>& fields() const { return fields_; }
    const std::vector<Member>& methods() const { return methods_; }
    const std::vector<Attribute>& attributes() const { return attributes_; }

private:
    std::vector<uint8_t> data_;
    std::vector<CpEntry> pool_;
    uint16_t minor_ = 0, major_ = 0, flags_ = 0, thisClass_ = 0, superClass_ = 0;
    std::vector<uint16_t> interfaces_;
    std::vector<Member> fields_, methods_;
    std::vector<Attribute> attributes_;

    void parse();
    void readConstantPool(ByteReader& r);
    void checkConstantPool() const;
    std::vector<Member> readMembers(ByteReader& r) const;
    std::vector<Attribute> readAttributes(ByteReader& r) const;
    const CpEntry& entry(uint16_t index, uint8_t tag) const;

    // exibidor (viewer.cpp)
    void printPool(std::ostream& out) const;
    void printMember(std::ostream& out, const Member& m, bool isField) const;
    void printAttributes(std::ostream& out, const std::vector<Attribute>& list, unsigned indent) const;
    void printCode(std::ostream& out, const Attribute& code, unsigned indent) const;
    void printStackMap(std::ostream& out, ByteReader& r, unsigned indent) const;
    void printVerificationType(std::ostream& out, ByteReader& r) const;
    void printAnnotation(std::ostream& out, ByteReader& r, unsigned depth) const;
    void printAnnotations(std::ostream& out, ByteReader& r, unsigned depth) const;
    void printElementValue(std::ostream& out, ByteReader& r, unsigned depth) const;
    void printTypeAnnotation(std::ostream& out, ByteReader& r, unsigned depth) const;
    void disassemble(std::ostream& out, const std::vector<uint8_t>& code, unsigned indent) const;
};

} // namespace jvm
#endif
