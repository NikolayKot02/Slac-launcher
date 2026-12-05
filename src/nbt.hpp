#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

struct Nbt {
    enum Type : uint8_t {
        End = 0, Byte, Short, Int, Long, Float, Double, ByteArray, String, List, Compound, IntArray, LongArray
    };
    uint8_t type = Compound;
    int64_t num = 0;
    std::string str;
    std::vector<int8_t> bytes;
    std::vector<int32_t> ints;
    std::vector<int64_t> longs;
    uint8_t listType = End;
    std::vector<Nbt> list;
    std::vector<std::pair<std::string, Nbt>> items;

    Nbt* find(const std::string& name);
    const Nbt* find(const std::string& name) const;
    void setString(const std::string& name, const std::string& value);
    std::string getString(const std::string& name, const std::string& def = {}) const;
    int64_t getNum(const std::string& name, int64_t def = 0) const;

    static Nbt makeString(const std::string& s);
};

Nbt nbtParse(const std::string& data, std::string* rootName = nullptr);
std::string nbtWrite(const Nbt& root, const std::string& rootName = {});

std::string gzipDecompress(const std::string& data);
std::string gzipCompress(const std::string& data);
