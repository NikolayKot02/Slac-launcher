#include "zipfile.hpp"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <stdexcept>

#include <miniz/miniz.h>

namespace {
FILE* openFile(const fs::path& p, const char* mode) {
#ifdef _WIN32
    std::wstring wmode(mode, mode + std::strlen(mode));
    return _wfopen(p.wstring().c_str(), wmode.c_str());
#else
    return std::fopen(p.string().c_str(), mode);
#endif
}

std::string zipError(mz_zip_archive& z) { return mz_zip_get_error_string(mz_zip_get_last_error(&z)); }
}  // namespace

std::string safeZipPath(const std::string& name) {
    std::string s = name;
    for (auto& c : s)
        if (c == '\\') c = '/';
    while (!s.empty() && s.front() == '/') s.erase(0, 1);
    if (s.empty() || s.find(':') != std::string::npos) return {};
    // запрещаем выход за папку назначения
    size_t start = 0;
    while (start <= s.size()) {
        size_t end = s.find('/', start);
        const std::string part = s.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (part == "..") return {};
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return s;
}

// ---------------- запись ----------------

struct ZipWriter::Impl {
    mz_zip_archive z{};
    FILE* f = nullptr;
    bool open = false;
};

ZipWriter::ZipWriter(const fs::path& file) : d(std::make_unique<Impl>()) {
    if (file.has_parent_path()) fs::create_directories(file.parent_path());
    d->f = openFile(file, "wb");
    if (!d->f) throw std::runtime_error(tl("Не удалось создать файл: ") + file.string());
    if (!mz_zip_writer_init_cfile(&d->z, d->f, 0)) {
        std::fclose(d->f);
        throw std::runtime_error("zip: " + zipError(d->z));
    }
    d->open = true;
}

ZipWriter::~ZipWriter() {
    if (d->open) mz_zip_writer_end(&d->z);
    if (d->f) std::fclose(d->f);
}

void ZipWriter::addFile(const fs::path& src, const std::string& nameInZip) {
    FILE* in = openFile(src, "rb");
    if (!in) throw std::runtime_error(tl("Не удалось прочитать файл: ") + src.string());
    const auto size = static_cast<mz_uint64>(fs::file_size(src));
    const mz_bool ok = mz_zip_writer_add_cfile(&d->z, nameInZip.c_str(), in, size, nullptr, nullptr, 0,
                                               MZ_DEFAULT_COMPRESSION, nullptr, 0, nullptr, 0);
    std::fclose(in);
    if (!ok) throw std::runtime_error("zip: " + nameInZip + ": " + zipError(d->z));
}

void ZipWriter::addText(const std::string& nameInZip, const std::string& data) {
    if (!mz_zip_writer_add_mem(&d->z, nameInZip.c_str(), data.data(), data.size(), MZ_DEFAULT_COMPRESSION))
        throw std::runtime_error("zip: " + nameInZip + ": " + zipError(d->z));
}

void ZipWriter::close() {
    if (!d->open) return;
    const bool ok = mz_zip_writer_finalize_archive(&d->z);
    mz_zip_writer_end(&d->z);
    d->open = false;
    std::fclose(d->f);
    d->f = nullptr;
    if (!ok) throw std::runtime_error(tl("Не удалось записать архив"));
}

// ---------------- чтение ----------------

struct ZipReader::Impl {
    mz_zip_archive z{};
    FILE* f = nullptr;
    bool open = false;
    std::vector<ZipEntry> entries;
    std::vector<mz_uint> index;  // номер в архиве для entries[i]
};

ZipReader::ZipReader(const fs::path& file) : d(std::make_unique<Impl>()) {
    d->f = openFile(file, "rb");
    if (!d->f) throw std::runtime_error(tl("Не удалось открыть файл: ") + file.string());
    if (!mz_zip_reader_init_cfile(&d->z, d->f, static_cast<mz_uint64>(fs::file_size(file)), 0)) {
        std::fclose(d->f);
        d->f = nullptr;
        throw std::runtime_error(tl("Это не zip-архив или он повреждён"));
    }
    d->open = true;
    const mz_uint n = mz_zip_reader_get_num_files(&d->z);
    for (mz_uint i = 0; i < n; i++) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&d->z, i, &st)) continue;
        ZipEntry e;
        e.name = st.m_filename;
        for (auto& c : e.name)
            if (c == '\\') c = '/';
        e.isDir = mz_zip_reader_is_file_a_directory(&d->z, i);
        e.size = st.m_uncomp_size;
        d->entries.push_back(e);
        d->index.push_back(i);
    }
}

ZipReader::~ZipReader() {
    if (d->open) mz_zip_reader_end(&d->z);
    if (d->f) std::fclose(d->f);
}

const std::vector<ZipEntry>& ZipReader::entries() const { return d->entries; }

bool ZipReader::has(const std::string& name) const {
    for (auto& e : d->entries)
        if (e.name == name) return true;
    return false;
}

std::string ZipReader::read(const std::string& name) {
    for (size_t i = 0; i < d->entries.size(); i++) {
        if (d->entries[i].name != name) continue;
        size_t size = 0;
        void* p = mz_zip_reader_extract_to_heap(&d->z, d->index[i], &size, 0);
        if (!p) throw std::runtime_error("zip: " + name + ": " + zipError(d->z));
        std::string out(static_cast<const char*>(p), size);
        mz_free(p);
        return out;
    }
    throw std::runtime_error(tl("В архиве нет файла ") + name);
}

void ZipReader::extract(const std::string& name, const fs::path& dst) {
    for (size_t i = 0; i < d->entries.size(); i++) {
        if (d->entries[i].name != name) continue;
        if (dst.has_parent_path()) fs::create_directories(dst.parent_path());
        std::ofstream out(dst, std::ios::binary | std::ios::trunc);
        if (!out) throw std::runtime_error(tl("Не удалось создать файл: ") + dst.string());
        auto write = [](void* opaque, mz_uint64, const void* buf, size_t n) -> size_t {
            static_cast<std::ofstream*>(opaque)->write(static_cast<const char*>(buf), static_cast<std::streamsize>(n));
            return n;
        };
        if (!mz_zip_reader_extract_to_callback(&d->z, d->index[i], write, &out, 0))
            throw std::runtime_error("zip: " + name + ": " + zipError(d->z));
        return;
    }
    throw std::runtime_error(tl("В архиве нет файла ") + name);
}
