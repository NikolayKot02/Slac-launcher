#pragma once
#include <atomic>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>
#include <vector>
#include <nlohmann/json.hpp>
#include "i18n.hpp"

namespace fs = std::filesystem;
using json = nlohmann::json;

struct HttpResponse {
    long status = 0;
    std::string body;
};

void httpInit();
HttpResponse httpGet(const std::string& url, const std::vector<std::string>& headers = {});
HttpResponse httpPost(const std::string& url, const std::string& body,
                      const std::string& contentType,
                      const std::vector<std::string>& headers = {});
HttpResponse httpPostJson(const std::string& url, const json& body,
                          const std::vector<std::string>& headers = {});
void downloadFile(const std::string& url, const fs::path& dst,
                  const std::function<void(long long)>& onBytes = {},
                  const std::atomic<bool>* cancel = nullptr);

std::string urlEncode(const std::string& s);
std::string sha1File(const fs::path& p);
std::string readFile(const fs::path& p);
void writeFile(const fs::path& p, const std::string& data);
json readJson(const fs::path& p, const json& fallback = json::object());
void writeJson(const fs::path& p, const json& j);
std::string randomHex(size_t bytes);
std::string readPassword(const std::string& prompt);
int runProcess(const std::vector<std::string>& args, const fs::path& cwd,
               const std::atomic<bool>* stop = nullptr,
               const std::function<void(const std::string&)>& onLine = {});

template <class F>
void parallelFor(size_t n, int threads, F f) {
    std::atomic<size_t> next{0};
    std::vector<std::thread> ts;
    for (int t = 0; t < threads; t++) {
        ts.emplace_back([&] {
            for (;;) {
                size_t i = next++;
                if (i >= n) break;
                f(i);
            }
        });
    }
    for (auto& t : ts) t.join();
}
