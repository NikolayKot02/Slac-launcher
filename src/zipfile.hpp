#pragma once
#include <memory>
#include <string>
#include <vector>
#include "util.hpp"

class ZipWriter {
public:
    explicit ZipWriter(const fs::path& file);
    ~ZipWriter();
    void addFile(const fs::path& src, const std::string& nameInZip);
    void addText(const std::string& nameInZip, const std::string& data);
    void close();

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};

struct ZipEntry {
    std::string name;
    bool isDir = false;
    unsigned long long size = 0;
};

class ZipReader {
public:
    explicit ZipReader(const fs::path& file);
    ~ZipReader();
    const std::vector<ZipEntry>& entries() const;
    bool has(const std::string& name) const;
    std::string read(const std::string& name);
    void extract(const std::string& name, const fs::path& dst);

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};

std::string safeZipPath(const std::string& name);
