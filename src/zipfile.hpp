#pragma once
#include <memory>
#include <string>
#include <vector>
#include "util.hpp"

// Простые обёртки над miniz для экспорта/импорта сборок. Пути на диске — fs::path (кириллица работает),
// имена внутри архива — UTF-8 с прямыми слешами.

class ZipWriter {
public:
    explicit ZipWriter(const fs::path& file);  // создаёт архив, бросает исключение при ошибке
    ~ZipWriter();
    void addFile(const fs::path& src, const std::string& nameInZip);
    void addText(const std::string& nameInZip, const std::string& data);
    void close();  // дописывает оглавление; без close() архив будет битым

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};

struct ZipEntry {
    std::string name;  // путь внутри архива
    bool isDir = false;
    unsigned long long size = 0;
};

class ZipReader {
public:
    explicit ZipReader(const fs::path& file);
    ~ZipReader();
    const std::vector<ZipEntry>& entries() const;
    bool has(const std::string& name) const;
    std::string read(const std::string& name);                // весь файл в память
    void extract(const std::string& name, const fs::path& dst);  // в файл (папки создаются)

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};

// Безопасный относительный путь из архива (без .., абсолютных путей и т.п.); пусто — путь не годится
std::string safeZipPath(const std::string& name);
