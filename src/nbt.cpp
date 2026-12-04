#include "nbt.hpp"

#include <cstring>
#include <stdexcept>

#include <miniz/miniz.h>

namespace {
struct Reader {
    const std::string& d;
    size_t p = 0;
    void need(size_t n) {
        if (p + n > d.size()) throw std::runtime_error("NBT: unexpected end of data");
    }
    uint64_t be(int n) {
        need(static_cast<size_t>(n));
        uint64_t v = 0;
        for (int i = 0; i < n; i++) v = (v << 8) | static_cast<unsigned char>(d[p++]);
        return v;
    }
    std::string string() {
        const size_t len = static_cast<size_t>(be(2));
        need(len);
        std::string s = d.substr(p, len);
        p += len;
        return s;
    }
};

int64_t sext(uint64_t v, int bytes) {
    const int shift = 64 - bytes * 8;
    return static_cast<int64_t>(v << shift) >> shift;
}

Nbt readPayload(Reader& r, uint8_t type, int depth) {
    if (depth > 512) throw std::runtime_error("NBT: too deep");
    Nbt t;
    t.type = type;
    switch (type) {
        case Nbt::Byte: t.num = sext(r.be(1), 1); break;
        case Nbt::Short: t.num = sext(r.be(2), 2); break;
        case Nbt::Int: t.num = sext(r.be(4), 4); break;
        case Nbt::Long: t.num = static_cast<int64_t>(r.be(8)); break;
        case Nbt::Float: t.num = static_cast<int64_t>(r.be(4)); break;
        case Nbt::Double: t.num = static_cast<int64_t>(r.be(8)); break;
        case Nbt::ByteArray: {
            const auto n = static_cast<size_t>(sext(r.be(4), 4));
            r.need(n);
            t.bytes.assign(reinterpret_cast<const int8_t*>(r.d.data() + r.p), reinterpret_cast<const int8_t*>(r.d.data() + r.p + n));
            r.p += n;
            break;
        }
        case Nbt::String: t.str = r.string(); break;
        case Nbt::List: {
            t.listType = static_cast<uint8_t>(r.be(1));
            const auto n = sext(r.be(4), 4);
            for (int64_t i = 0; i < n; i++) t.list.push_back(readPayload(r, t.listType, depth + 1));
            break;
        }
        case Nbt::Compound:
            while (true) {
                const auto ct = static_cast<uint8_t>(r.be(1));
                if (ct == Nbt::End) break;
                std::string name = r.string();
                t.items.emplace_back(std::move(name), readPayload(r, ct, depth + 1));
            }
            break;
        case Nbt::IntArray: {
            const auto n = sext(r.be(4), 4);
            for (int64_t i = 0; i < n; i++) t.ints.push_back(static_cast<int32_t>(sext(r.be(4), 4)));
            break;
        }
        case Nbt::LongArray: {
            const auto n = sext(r.be(4), 4);
            for (int64_t i = 0; i < n; i++) t.longs.push_back(static_cast<int64_t>(r.be(8)));
            break;
        }
        default: throw std::runtime_error("NBT: unknown tag type " + std::to_string(type));
    }
    return t;
}

void putBe(std::string& out, uint64_t v, int n) {
    for (int i = n - 1; i >= 0; i--) out += static_cast<char>((v >> (i * 8)) & 0xFF);
}
void putString(std::string& out, const std::string& s) {
    putBe(out, s.size(), 2);
    out += s;
}

void writePayload(std::string& out, const Nbt& t) {
    switch (t.type) {
        case Nbt::Byte: putBe(out, static_cast<uint64_t>(t.num), 1); break;
        case Nbt::Short: putBe(out, static_cast<uint64_t>(t.num), 2); break;
        case Nbt::Int:
        case Nbt::Float: putBe(out, static_cast<uint64_t>(t.num), 4); break;
        case Nbt::Long:
        case Nbt::Double: putBe(out, static_cast<uint64_t>(t.num), 8); break;
        case Nbt::ByteArray:
            putBe(out, t.bytes.size(), 4);
            out.append(reinterpret_cast<const char*>(t.bytes.data()), t.bytes.size());
            break;
        case Nbt::String: putString(out, t.str); break;
        case Nbt::List:
            putBe(out, t.list.empty() && t.listType == Nbt::End ? Nbt::End : t.listType, 1);
            putBe(out, t.list.size(), 4);
            for (auto& e : t.list) writePayload(out, e);
            break;
        case Nbt::Compound:
            for (auto& [name, v] : t.items) {
                putBe(out, v.type, 1);
                putString(out, name);
                writePayload(out, v);
            }
            putBe(out, Nbt::End, 1);
            break;
        case Nbt::IntArray:
            putBe(out, t.ints.size(), 4);
            for (auto v : t.ints) putBe(out, static_cast<uint32_t>(v), 4);
            break;
        case Nbt::LongArray:
            putBe(out, t.longs.size(), 4);
            for (auto v : t.longs) putBe(out, static_cast<uint64_t>(v), 8);
            break;
    }
}
}  // namespace

Nbt* Nbt::find(const std::string& name) {
    for (auto& [n, v] : items)
        if (n == name) return &v;
    return nullptr;
}
const Nbt* Nbt::find(const std::string& name) const {
    for (auto& [n, v] : items)
        if (n == name) return &v;
    return nullptr;
}
Nbt Nbt::makeString(const std::string& s) {
    Nbt t;
    t.type = String;
    t.str = s;
    return t;
}
void Nbt::setString(const std::string& name, const std::string& value) {
    if (Nbt* v = find(name)) {
        v->type = String;
        v->str = value;
    } else {
        items.emplace_back(name, makeString(value));
    }
}
std::string Nbt::getString(const std::string& name, const std::string& def) const {
    const Nbt* v = find(name);
    return v && v->type == String ? v->str : def;
}
int64_t Nbt::getNum(const std::string& name, int64_t def) const {
    const Nbt* v = find(name);
    return v && v->type >= Byte && v->type <= Long ? v->num : def;
}

Nbt nbtParse(const std::string& data, std::string* rootName) {
    Reader r{data};
    const auto type = static_cast<uint8_t>(r.be(1));
    if (type != Nbt::Compound) throw std::runtime_error("NBT: root is not a compound");
    std::string name = r.string();
    if (rootName) *rootName = name;
    return readPayload(r, type, 0);
}

std::string nbtWrite(const Nbt& root, const std::string& rootName) {
    std::string out;
    putBe(out, root.type, 1);
    putString(out, rootName);
    writePayload(out, root);
    return out;
}

std::string gzipDecompress(const std::string& data) {
    if (data.size() < 18 || static_cast<unsigned char>(data[0]) != 0x1f || static_cast<unsigned char>(data[1]) != 0x8b)
        throw std::runtime_error("gzip: bad header");
    const auto flags = static_cast<unsigned char>(data[3]);
    size_t p = 10;
    if (flags & 4) {  // FEXTRA
        const size_t xlen = static_cast<unsigned char>(data[p]) | (static_cast<unsigned char>(data[p + 1]) << 8);
        p += 2 + xlen;
    }
    if (flags & 8) p = data.find('\0', p) + 1;   // FNAME
    if (flags & 16) p = data.find('\0', p) + 1;  // FCOMMENT
    if (flags & 2) p += 2;                       // FHCRC
    if (p == 0 || p >= data.size()) throw std::runtime_error("gzip: bad header");
    size_t outLen = 0;
    void* out = tinfl_decompress_mem_to_heap(data.data() + p, data.size() - p, &outLen, 0);
    if (!out) throw std::runtime_error("gzip: corrupted data");
    std::string s(static_cast<const char*>(out), outLen);
    mz_free(out);
    return s;
}

std::string gzipCompress(const std::string& data) {
    size_t outLen = 0;
    void* comp = tdefl_compress_mem_to_heap(data.data(), data.size(), &outLen, TDEFL_DEFAULT_MAX_PROBES);
    if (!comp) throw std::runtime_error("gzip: compression failed");
    std::string out("\x1f\x8b\x08\x00\x00\x00\x00\x00\x00\xff", 10);
    out.append(static_cast<const char*>(comp), outLen);
    mz_free(comp);
    const auto crc = static_cast<uint32_t>(mz_crc32(MZ_CRC32_INIT, reinterpret_cast<const unsigned char*>(data.data()), data.size()));
    const auto size = static_cast<uint32_t>(data.size());
    for (int i = 0; i < 4; i++) out += static_cast<char>((crc >> (i * 8)) & 0xFF);
    for (int i = 0; i < 4; i++) out += static_cast<char>((size >> (i * 8)) & 0xFF);
    return out;
}
