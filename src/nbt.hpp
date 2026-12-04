#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// Минимальный NBT (формат файлов Minecraft: level.dat, servers.dat) — чтение и запись без потерь.
// Float/Double хранятся «как есть» (биты в num), чтобы при сохранении ничего не менялось.

struct Nbt {
    enum Type : uint8_t {
        End = 0, Byte, Short, Int, Long, Float, Double, ByteArray, String, List, Compound, IntArray, LongArray
    };
    uint8_t type = Compound;
    int64_t num = 0;              // Byte/Short/Int/Long; у Float/Double — биты значения
    std::string str;              // String
    std::vector<int8_t> bytes;    // ByteArray
    std::vector<int32_t> ints;    // IntArray
    std::vector<int64_t> longs;   // LongArray
    uint8_t listType = End;       // List: тип элементов
    std::vector<Nbt> list;        // List
    std::vector<std::pair<std::string, Nbt>> items;  // Compound

    Nbt* find(const std::string& name);
    const Nbt* find(const std::string& name) const;
    // Для Compound: строковое поле (создаётся, если нет)
    void setString(const std::string& name, const std::string& value);
    std::string getString(const std::string& name, const std::string& def = {}) const;
    int64_t getNum(const std::string& name, int64_t def = 0) const;

    static Nbt makeString(const std::string& s);
};

// Разбор несжатого NBT; rootName — имя корневого тега (обычно пустое)
Nbt nbtParse(const std::string& data, std::string* rootName = nullptr);
std::string nbtWrite(const Nbt& root, const std::string& rootName = {});

std::string gzipDecompress(const std::string& data);
std::string gzipCompress(const std::string& data);
