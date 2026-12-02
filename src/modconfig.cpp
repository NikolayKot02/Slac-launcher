#include "modconfig.hpp"

#include <algorithm>
#include <cctype>
#include <regex>

namespace {
std::string lower(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) a++;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) b--;
    return s.substr(a, b - a);
}
bool startsWith(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }

const char* kExts[] = {".json", ".json5", ".toml", ".properties", ".cfg", ".ini", ".yml", ".yaml"};

// Конец строки в кавычках, начиная с позиции открывающей кавычки; npos — не закрыта
size_t closingQuote(const std::string& s, size_t open) {
    const char q = s[open];
    for (size_t i = open + 1; i < s.size(); i++) {
        if (s[i] == '\\') {
            i++;
            continue;
        }
        if (s[i] == q) return i;
    }
    return std::string::npos;
}

std::string unescape(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            const char n = s[++i];
            out += n == 'n' ? '\n' : n == 't' ? '\t' : n;
        } else {
            out += s[i];
        }
    }
    return out;
}

std::string escape(const std::string& s, char q) {
    std::string out;
    for (char c : s) {
        if (c == '\\' || c == q) out += '\\';
        out += c;
    }
    return out;
}

bool isInt(const std::string& v) { return std::regex_match(v, std::regex(R"([-+]?\d+)")); }
bool isFloat(const std::string& v) {
    return std::regex_match(v, std::regex(R"([-+]?(\d+\.\d*|\.\d+|\d+)([eE][-+]?\d+)?[fFdD]?)")) && !isInt(v);
}
}  // namespace

fs::path configDir(const Instance& inst) { return inst.gameDir() / "config"; }

std::vector<fs::path> listConfigFiles(const Instance& inst) {
    std::vector<fs::path> out;
    const fs::path dir = configDir(inst);
    std::error_code ec;
    if (!fs::exists(dir, ec)) return out;
    for (auto it = fs::recursive_directory_iterator(dir, fs::directory_options::skip_permission_denied, ec);
         it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) break;
        if (it.depth() > 4) {
            it.disable_recursion_pending();
            continue;
        }
        if (!it->is_regular_file(ec)) continue;
        const std::string ext = lower(it->path().extension().string());
        if (std::find(std::begin(kExts), std::end(kExts), ext) == std::end(kExts)) continue;
        if (it->file_size(ec) > 512 * 1024) continue;
        out.push_back(fs::relative(it->path(), dir, ec));
    }
    std::sort(out.begin(), out.end(), [](const fs::path& a, const fs::path& b) {
        return lower(a.generic_string()) < lower(b.generic_string());
    });
    return out;
}

ConfigFile parseConfigFile(const fs::path& path) {
    ConfigFile f;
    f.path = path;
    const std::string text = readFile(path);
    if (text.find("\r\n") != std::string::npos) f.eol = "\r\n";
    f.finalNewline = !text.empty() && text.back() == '\n';
    {
        size_t start = 0;
        while (start < text.size()) {
            size_t nl = text.find('\n', start);
            std::string ln = text.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
            if (!ln.empty() && ln.back() == '\r') ln.pop_back();
            f.lines.push_back(ln);
            if (nl == std::string::npos) break;
            start = nl + 1;
        }
    }

    const std::string ext = lower(path.extension().string());
    const bool yaml = ext == ".yml" || ext == ".yaml";
    const bool json = ext == ".json" || ext == ".json5";
    const bool hashComments = !json;  // в toml/yaml/properties/cfg после значения может идти # комментарий

    std::string tomlSection;
    std::vector<std::string> braces;                  // json / cfg: имена вложенных объектов ("" — безымянный)
    std::vector<std::pair<size_t, std::string>> yamlStack;  // yaml: отступ и имя
    std::string pendingComment;
    bool inBlockComment = false;
    int arrayDepth = 0;

    auto sectionName = [&] {
        std::string s = tomlSection;
        for (auto& b : braces)
            if (!b.empty()) s += (s.empty() ? "" : ".") + b;
        for (auto& y : yamlStack) s += (s.empty() ? "" : ".") + y.second;
        return s;
    };
    bool sawContent = false;  // уже были секции или настройки (для комментария-шапки файла)
    // Начало секции: комментарий над ней становится её описанием
    auto beginSection = [&] {
        sawContent = true;
        if (pendingComment.empty()) return;
        std::string& sc = f.sectionComments[sectionName()];
        if (!sc.empty()) sc += "\n";
        sc += pendingComment;
        pendingComment.clear();
    };
    auto addComment = [&](const std::string& c) {
        const std::string t = trim(c);
        if (t.empty()) return;
        // декоративные разделители вроде ##### или // ------ не нужны
        if (t.find_first_not_of("-=*#/_~+.<>| ") == std::string::npos) return;
        if (!pendingComment.empty()) pendingComment += "\n";
        pendingComment += t;
    };

    for (size_t li = 0; li < f.lines.size(); li++) {
        const std::string& line = f.lines[li];
        const std::string t = trim(line);
        const size_t indent = line.find_first_not_of(" \t") == std::string::npos ? 0 : line.find_first_not_of(" \t");

        if (inBlockComment) {
            const size_t end = t.find("*/");
            addComment(end == std::string::npos ? t : t.substr(0, end));
            if (end != std::string::npos) inBlockComment = false;
            continue;
        }
        if (arrayDepth > 0) {  // многострочный массив — пропускаем до закрытия
            for (char c : t) arrayDepth += c == '[' ? 1 : c == ']' ? -1 : 0;
            if (arrayDepth < 0) arrayDepth = 0;
            continue;
        }
        if (t.empty()) {
            if (!sawContent && f.header.empty()) f.header = pendingComment;  // описание файла в самом начале
            pendingComment.clear();
            continue;
        }
        if (startsWith(t, "/*")) {
            const size_t end = t.find("*/", 2);
            addComment(t.substr(2, end == std::string::npos ? std::string::npos : end - 2));
            if (end == std::string::npos) inBlockComment = true;
            continue;
        }
        if (startsWith(t, "//") || (hashComments && (t[0] == '#' || t[0] == ';'))) {
            addComment(t.substr(t[0] == '/' ? 2 : 1));
            continue;
        }
        if (!json && !yaml && t.front() == '[' && t.back() == ']') {  // [секция] в toml / ini
            std::string s = t;
            while (!s.empty() && (s.front() == '[' || s.back() == ']')) {
                if (s.front() == '[') s.erase(0, 1);
                if (!s.empty() && s.back() == ']') s.pop_back();
            }
            tomlSection = trim(s);
            braces.clear();
            beginSection();
            continue;
        }
        if (t[0] == '}' || t[0] == ']') {
            for (char c : t) {
                if (c == '}' && !braces.empty()) braces.pop_back();
                else if (c != '}' && c != ',' && c != ']' && !std::isspace(static_cast<unsigned char>(c))) break;
            }
            pendingComment.clear();
            continue;
        }
        if (t == "{") {
            braces.push_back("");
            continue;
        }
        if (yaml) {
            while (!yamlStack.empty() && yamlStack.back().first >= indent) yamlStack.pop_back();
            if (startsWith(t, "- ")) continue;  // элемент списка yaml
        }

        // ---- ключ ----
        size_t p = indent;
        std::string key;
        bool forgeTyped = false;
        if (!json && !yaml && t.size() > 2 && std::isupper(static_cast<unsigned char>(t[0])) && t[1] == ':' &&
            t.find('=') != std::string::npos) {
            forgeTyped = true;  // cfg Forge: B:name=true
            p += 2;
        }
        if (line[p] == '"' || line[p] == '\'') {
            const size_t cq = closingQuote(line, p);
            if (cq == std::string::npos) continue;
            key = unescape(line.substr(p + 1, cq - p - 1));
            p = cq + 1;
            while (p < line.size() && (line[p] == ' ' || line[p] == '\t')) p++;
            if (p >= line.size() || (line[p] != ':' && line[p] != '=')) {
                if (p < line.size() && line[p] == '{') {  // cfg: "name" {
                    braces.push_back(key);
                    beginSection();
                }
                continue;
            }
        } else {
            size_t sep = forgeTyped ? line.find('=', p) : line.find_first_of("=:", p);
            if (sep == std::string::npos) {
                if (t.back() == '{') {  // cfg: name {
                    braces.push_back(trim(t.substr(0, t.size() - 1)));
                    beginSection();
                }
                pendingComment.clear();
                continue;
            }
            key = trim(line.substr(p, sep - p));
            p = sep;
            if (key.empty()) continue;
        }
        p++;  // за разделителем
        while (p < line.size() && (line[p] == ' ' || line[p] == '\t')) p++;

        // ---- значение ----
        const std::string rest = p < line.size() ? line.substr(p) : std::string();
        const std::string rt = trim(rest);
        if (rt.empty()) {
            if (yaml) {
                yamlStack.push_back({indent, key});
                beginSection();
            }
            pendingComment.clear();
            continue;
        }
        if (rt[0] == '{') {
            if (rt.find('}') == std::string::npos) {
                braces.push_back(key);
                beginSection();
            }
            pendingComment.clear();
            continue;
        }
        if (rt[0] == '[') {
            for (char c : rt) arrayDepth += c == '[' ? 1 : c == ']' ? -1 : 0;
            if (arrayDepth < 0) arrayDepth = 0;
            pendingComment.clear();
            continue;
        }

        ConfigEntry e;
        e.key = key;
        e.section = sectionName();
        e.comment = pendingComment;
        e.line = li;
        pendingComment.clear();
        // комментарий в той же строке после значения:  key = 5  # пояснение  /  "key": 5, // пояснение
        auto inlineComment = [&](size_t from) {
            std::string c;
            if (hashComments) {
                const size_t hc = line.find('#', from);
                if (hc != std::string::npos) c = line.substr(hc + 1);
            }
            const size_t sc = line.find("//", from);
            if (c.empty() && sc != std::string::npos && (json || !hashComments)) c = line.substr(sc + 2);
            c = trim(c);
            return c.find_first_not_of("-=*#/_~+.<>| ") == std::string::npos ? std::string() : c;
        };
        std::string inl;
        if (line[p] == '"' || line[p] == '\'') {
            const size_t cq = closingQuote(line, p);
            if (cq == std::string::npos) continue;  // многострочная строка — не трогаем
            e.quote = line[p];
            e.value = unescape(line.substr(p + 1, cq - p - 1));
            e.valueStart = p;
            e.valueLen = cq - p + 1;
            e.type = ConfigEntry::Type::String;
            inl = inlineComment(cq + 1);
        } else {
            size_t end = line.size();
            if (hashComments) {
                const size_t hc = line.find(" #", p);
                if (hc != std::string::npos) {
                    end = hc;
                    inl = inlineComment(hc);
                }
            }
            if (json) {
                const size_t c = line.find("//", p);
                if (c != std::string::npos) {
                    end = std::min(end, c);
                    inl = inlineComment(c);
                }
            }
            std::string v = line.substr(p, end - p);
            // хвост: пробелы и запятая (json)
            while (!v.empty() && (std::isspace(static_cast<unsigned char>(v.back())) || (json && v.back() == ',')))
                v.pop_back();
            if (v.empty()) continue;
            const std::string lv = lower(v);
            if (lv == "true" || lv == "false") e.type = ConfigEntry::Type::Bool;
            else if (isInt(v)) e.type = ConfigEntry::Type::Int;
            else if (isFloat(v)) e.type = ConfigEntry::Type::Float;
            else if (json || lv == "null" || lv == "~") continue;  // json без кавычек — не строка
            else e.type = ConfigEntry::Type::String;
            e.value = v;
            e.valueStart = p;
            e.valueLen = v.size();
        }
        // "_comment": "текст" — в json так пишут пояснения; это не настройка, а комментарий к следующей
        const std::string lk = lower(e.key);
        if (e.type == ConfigEntry::Type::String &&
            (lk == "_comment" || lk == "__comment" || lk == "//" || lk == "_comments" || lk == "comment_")) {
            pendingComment = e.comment;
            addComment(e.value);
            continue;
        }
        if (!inl.empty()) e.comment += (e.comment.empty() ? "" : "\n") + inl;
        sawContent = true;
        f.entries.push_back(std::move(e));
    }
    return f;
}

void setConfigValue(ConfigFile& f, size_t idx, const std::string& value) {
    if (idx >= f.entries.size()) return;
    ConfigEntry& e = f.entries[idx];
    std::string token;
    if (e.quote) {
        token = std::string(1, e.quote) + escape(value, e.quote) + std::string(1, e.quote);
    } else if (e.type == ConfigEntry::Type::Bool) {
        const bool on = lower(value) == "true";
        // сохраняем стиль записи: true / True / TRUE
        if (!e.value.empty() && std::isupper(static_cast<unsigned char>(e.value[0])))
            token = (e.value.size() > 1 && std::isupper(static_cast<unsigned char>(e.value[1]))) ? (on ? "TRUE" : "FALSE")
                                                                                                    : (on ? "True" : "False");
        else
            token = on ? "true" : "false";
    } else {
        token = value;
    }
    std::string& line = f.lines[e.line];
    line.replace(e.valueStart, e.valueLen, token);
    e.valueLen = token.size();
    e.value = value;
}

void saveConfigFile(ConfigFile& f) {
    std::string out;
    for (size_t i = 0; i < f.lines.size(); i++) {
        out += f.lines[i];
        if (i + 1 < f.lines.size() || f.finalNewline) out += f.eol;
    }
    writeFile(f.path, out);
}
