#include "updater.hpp"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <vector>

namespace {
std::string str(const json& j, const char* k) {
    auto it = j.find(k);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}

bool endsWith(const std::string& s, const std::string& suf) {
    return s.size() >= suf.size() && s.compare(s.size() - suf.size(), suf.size(), suf) == 0;
}

std::string lower(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

struct Ver {
    std::vector<long long> nums;
    std::string pre;  // всё после '-'
};

Ver parse(std::string v) {
    if (!v.empty() && (v[0] == 'v' || v[0] == 'V')) v.erase(0, 1);
    Ver r;
    const auto dash = v.find('-');
    if (dash != std::string::npos) {
        r.pre = v.substr(dash + 1);
        v = v.substr(0, dash);
    }
    long long cur = 0;
    bool any = false;
    for (char c : v) {
        if (std::isdigit(static_cast<unsigned char>(c))) {
            cur = cur * 10 + (c - '0');
            any = true;
        } else if (c == '.') {
            r.nums.push_back(cur);
            cur = 0;
            any = false;
        } else {
            break;
        }
    }
    if (any || r.nums.empty()) r.nums.push_back(cur);
    while (r.nums.size() < 3) r.nums.push_back(0);
    return r;
}

// Сравнение суффиксов по частям через точку: числа как числа, остальное как строки
int comparePre(const std::string& a, const std::string& b) {
    size_t i = 0, j = 0;
    while (i < a.size() || j < b.size()) {
        if (i >= a.size()) return -1;
        if (j >= b.size()) return 1;
        const size_t ie = a.find('.', i), je = b.find('.', j);
        const std::string pa = a.substr(i, ie == std::string::npos ? std::string::npos : ie - i);
        const std::string pb = b.substr(j, je == std::string::npos ? std::string::npos : je - j);
        const bool na = !pa.empty() && pa.find_first_not_of("0123456789") == std::string::npos;
        const bool nb = !pb.empty() && pb.find_first_not_of("0123456789") == std::string::npos;
        int c = 0;
        if (na && nb) c = std::stoll(pa) < std::stoll(pb) ? -1 : std::stoll(pa) > std::stoll(pb) ? 1 : 0;
        else if (na) c = -1;
        else if (nb) c = 1;
        else c = pa < pb ? -1 : pa > pb ? 1 : 0;
        if (c != 0) return c;
        i = ie == std::string::npos ? a.size() : ie + 1;
        j = je == std::string::npos ? b.size() : je + 1;
    }
    return 0;
}
}  // namespace

bool isNewerVersion(const std::string& a, const std::string& b) {
    const Ver va = parse(a), vb = parse(b);
    const size_t n = std::max(va.nums.size(), vb.nums.size());
    for (size_t i = 0; i < n; i++) {
        const long long x = i < va.nums.size() ? va.nums[i] : 0;
        const long long y = i < vb.nums.size() ? vb.nums[i] : 0;
        if (x != y) return x > y;
    }
    if (va.pre.empty() != vb.pre.empty()) return va.pre.empty();  // 1.0.0 новее 1.0.0-dev
    return comparePre(va.pre, vb.pre) > 0;
}

// "https://github.com/owner/name(.git)(/)" или "owner/name" -> "owner/name"
std::string normalizeGithubRepo(std::string r) {
    for (const char* p : {"https://", "http://"})
        if (r.rfind(p, 0) == 0) r.erase(0, std::string(p).size());
    if (r.rfind("www.", 0) == 0) r.erase(0, 4);
    if (r.rfind("github.com/", 0) == 0) r.erase(0, 11);
    while (!r.empty() && (r.back() == '/' || r.back() == ' ')) r.pop_back();
    if (endsWith(r, ".git")) r.resize(r.size() - 4);
    return r;
}

ReleaseInfo fetchLatestRelease(const std::string& repoIn) {
    const std::string repo = normalizeGithubRepo(repoIn);
    if (repo.empty()) throw std::runtime_error(tl("Репозиторий для обновлений не задан в этой сборке лаунчера."));
    const auto r = httpGet("https://api.github.com/repos/" + repo + "/releases/latest",
                           {"Accept: application/vnd.github+json", "X-GitHub-Api-Version: 2022-11-28"});
    if (r.status == 404) throw std::runtime_error(tl("На GitHub пока нет ни одного релиза."));
    if (r.status == 403 || r.status == 429)
        throw std::runtime_error(tl("GitHub временно ограничил запросы. Попробуйте позже."));
    if (r.status != 200) throw std::runtime_error("GitHub: HTTP " + std::to_string(r.status));
    const json j = json::parse(r.body, nullptr, false);
    if (!j.is_object()) throw std::runtime_error(tl("GitHub вернул непонятный ответ."));

    ReleaseInfo info;
    info.tag = str(j, "tag_name");
    info.version = info.tag;
    if (!info.version.empty() && (info.version[0] == 'v' || info.version[0] == 'V')) info.version.erase(0, 1);
    info.name = str(j, "name");
    if (info.name.empty()) info.name = info.tag;
    info.notes = str(j, "body");
    info.pageUrl = str(j, "html_url");
    info.publishedAt = str(j, "published_at");
    for (const auto& a : j.value("assets", json::array())) {
        const std::string name = str(a, "name");
        const std::string l = lower(name);
        const long long size = a.value("size", 0LL);
        if (l.find("arm64") != std::string::npos || l.find("aarch64") != std::string::npos) continue;  // нужен x64
        if (info.setupUrl.empty() && l.find("setup") != std::string::npos && endsWith(l, ".exe")) {
            info.setupUrl = str(a, "browser_download_url");
            info.setupName = name;
            info.setupSize = size;
        } else if (info.portableUrl.empty() && l.find("portable") != std::string::npos && endsWith(l, ".zip")) {
            info.portableUrl = str(a, "browser_download_url");
            info.portableName = name;
            info.portableSize = size;
        }
    }
    return info;
}
