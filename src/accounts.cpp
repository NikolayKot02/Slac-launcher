#include "accounts.hpp"

#include <openssl/evp.h>

#include <algorithm>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>

static const char* ELY_AUTH = "https://authserver.ely.by/auth";

std::string Account::typeName() const {
    switch (type) {
    case AccType::Offline: return "offline";
    case AccType::ElyBy: return "ely.by";
    case AccType::Microsoft: return "microsoft";
    }
    return "?";
}

// ---------- хранилище ----------

static AccType typeFromName(const std::string& s) {
    if (s == "ely.by") return AccType::ElyBy;
    if (s == "microsoft") return AccType::Microsoft;
    return AccType::Offline;
}

void AccountStore::load(const fs::path& file) {
    file_ = file;
    accounts.clear();
    json j = readJson(file, json::array());
    for (auto& a : j) {
        Account acc;
        acc.type = typeFromName(a.value("type", "offline"));
        acc.username = a.value("username", "");
        acc.uuid = a.value("uuid", "");
        acc.accessToken = a.value("accessToken", "0");
        acc.refreshToken = a.value("refreshToken", "");
        acc.clientToken = a.value("clientToken", "");
        acc.oauth = a.value("oauth", false);
        accounts.push_back(acc);
    }
}

void AccountStore::save() const {
    json j = json::array();
    for (auto& a : accounts) {
        j.push_back({ {"type", a.typeName()},
                     {"username", a.username},
                     {"uuid", a.uuid},
                     {"accessToken", a.accessToken},
                     {"refreshToken", a.refreshToken},
                     {"clientToken", a.clientToken},
                     {"oauth", a.oauth} });
    }
    writeJson(file_, j);
}

// ---------- офлайн ----------

std::string offlineUuid(const std::string& name) {
    std::string in = "OfflinePlayer:" + name;
    unsigned char h[EVP_MAX_MD_SIZE];
    unsigned int len = 0;
    EVP_Digest(in.data(), in.size(), h, &len, EVP_md5(), nullptr);
    h[6] = (h[6] & 0x0f) | 0x30;  // UUID v3
    h[8] = (h[8] & 0x3f) | 0x80;
    std::string out;
    char b[3];
    for (int i = 0; i < 16; i++) {
        snprintf(b, sizeof b, "%02x", h[i]);
        out += b;
    }
    return out;
}

Account loginOffline(const std::string& nick) {
    Account a;
    a.type = AccType::Offline;
    a.username = nick;
    a.uuid = offlineUuid(nick);
    a.accessToken = "0";
    return a;
}

// ---------- Ely.by ----------

static std::string errorText(const HttpResponse& r) {
    json j = json::parse(r.body, nullptr, false);
    if (j.is_object()) {
        if (j.contains("errorMessage")) return j["errorMessage"].get<std::string>();
        if (j.contains("error_description")) return j["error_description"].get<std::string>();
    }
    return "HTTP " + std::to_string(r.status) + ": " + r.body;
}

Account loginElyBy(const std::string& login, const std::string& password) {
    std::string clientToken = randomHex(16);
    json body = { {"username", login},
                 {"password", password},
                 {"clientToken", clientToken},
                 {"requestUser", true} };
    auto r = httpPostJson(std::string(ELY_AUTH) + "/authenticate", body);
    if (r.status != 200) {
        throw std::runtime_error(
            "Ely.by: " + errorText(r) +
            tl("\n(если включена двухфакторка, вводите пароль в формате  пароль:код)"));
    }
    json j = json::parse(r.body);
    Account a;
    a.type = AccType::ElyBy;
    a.username = j["selectedProfile"]["name"].get<std::string>();
    a.uuid = j["selectedProfile"]["id"].get<std::string>();
    a.accessToken = j["accessToken"].get<std::string>();
    a.clientToken = clientToken;
    return a;
}

// ---------- Ely.by через сайт (OAuth2) ----------

namespace {
const char* ELY_OAUTH_TOKEN = "https://account.ely.by/api/oauth2/v1/token";
const char* ELY_ACCOUNT_INFO = "https://account.ely.by/api/account/v1/info";
const char* ELY_SCOPES = "account_info minecraft_server_session offline_access";

std::string form(std::initializer_list<std::pair<const char*, std::string>> kv) {
    std::string out;
    for (auto& [k, v] : kv) out += (out.empty() ? "" : "&") + std::string(k) + "=" + urlEncode(v);
    return out;
}

json elyTokenRequest(const std::string& body) {
    auto r = httpPost(ELY_OAUTH_TOKEN, body, "application/x-www-form-urlencoded");
    json j = json::parse(r.body, nullptr, false);
    if (r.status != 200 || !j.is_object() || !j.contains("access_token")) {
        std::string msg = j.is_object() ? j.value("message", j.value("error_description", j.value("error", ""))) : "";
        if (msg.empty()) msg = "HTTP " + std::to_string(r.status);
        throw std::runtime_error("Ely.by: " + msg);
    }
    return j;
}

// Ник и UUID владельца токена
void elyFillProfile(Account& a) {
    auto r = httpGet(ELY_ACCOUNT_INFO, {"Authorization: Bearer " + a.accessToken, "Accept: application/json"});
    json j = json::parse(r.body, nullptr, false);
    if (r.status != 200 || !j.is_object()) throw std::runtime_error("Ely.by: HTTP " + std::to_string(r.status));
    a.username = j.value("username", a.username);
    std::string uuid = j.value("uuid", a.uuid);
    uuid.erase(std::remove(uuid.begin(), uuid.end(), '-'), uuid.end());
    a.uuid = uuid;
}
}  // namespace

// Десктопному приложению Ely.by client_secret не нужен (вместо него PKCE); для «веб-сайта» он обязателен
bool elyOAuthConfigured() { return *kElyClientId != 0; }

std::string elyRedirectUri() { return "http://127.0.0.1:" + std::to_string(kElyRedirectPort) + "/ely"; }

namespace {
// base64url без '=' (RFC 7636)
std::string base64Url(const unsigned char* data, size_t len) {
    static const char* tbl = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    int val = 0, bits = -6;
    for (size_t i = 0; i < len; i++) {
        val = (val << 8) + data[i];
        bits += 8;
        while (bits >= 0) {
            out.push_back(tbl[(val >> bits) & 0x3F]);
            bits -= 6;
        }
    }
    if (bits > -6) out.push_back(tbl[((val << 8) >> (bits + 8)) & 0x3F]);
    return out;
}
}  // namespace

ElyPkce elyMakePkce() {
    ElyPkce p;
    p.verifier = randomHex(32);  // 64 символа [0-9a-f] — допустимо по RFC 7636 (43..128)
    unsigned char h[EVP_MAX_MD_SIZE];
    unsigned int len = 0;
    EVP_Digest(p.verifier.data(), p.verifier.size(), h, &len, EVP_sha256(), nullptr);
    p.challenge = base64Url(h, len);
    return p;
}

std::string elyAuthorizeUrl(const std::string& state, const std::string& codeChallenge) {
    return "https://account.ely.by/oauth2/v1?" + form({{"client_id", kElyClientId},
                                                      {"redirect_uri", elyRedirectUri()},
                                                      {"response_type", "code"},
                                                      {"scope", ELY_SCOPES},
                                                      {"state", state},
                                                      {"code_challenge", codeChallenge},
                                                      {"code_challenge_method", "S256"},
                                                      {"prompt", "select_account"}});
}

Account loginElyByOAuth(const std::string& code, const std::string& codeVerifier) {
    if (!elyOAuthConfigured()) throw std::runtime_error(tl("Вход через сайт Ely.by не настроен в этой сборке лаунчера."));
    std::string body = form({{"client_id", kElyClientId},
                             {"redirect_uri", elyRedirectUri()},
                             {"grant_type", "authorization_code"},
                             {"code", code},
                             {"code_verifier", codeVerifier}});
    if (*kElyClientSecret) body += "&client_secret=" + urlEncode(kElyClientSecret);
    json t = elyTokenRequest(body);
    Account a;
    a.type = AccType::ElyBy;
    a.oauth = true;
    a.accessToken = t["access_token"].get<std::string>();
    a.refreshToken = t.value("refresh_token", "");
    elyFillProfile(a);
    if (a.username.empty() || a.uuid.empty()) throw std::runtime_error(tl("Ely.by не вернул ник и UUID аккаунта"));
    return a;
}

// ---------- Microsoft ----------

static json postJsonOk(const std::string& url, const json& body) {
    auto r = httpPostJson(url, body);
    if (r.status / 100 != 2) {
        throw std::runtime_error("Request failed: " + url + " -> " + std::to_string(r.status) +
            "\n" + r.body);
    }
    return json::parse(r.body);
}

// MS access token -> Xbox Live -> XSTS -> Minecraft token -> профиль
static Account xboxChain(const std::string& msAccessToken) {
    json xbl = postJsonOk("https://user.auth.xboxlive.com/user/authenticate",
        { {"Properties",
          {{"AuthMethod", "RPS"},
           {"SiteName", "user.auth.xboxlive.com"},
           {"RpsTicket", "d=" + msAccessToken}}},
         {"RelyingParty", "http://auth.xboxlive.com"},
         {"TokenType", "JWT"} });
    std::string xblToken = xbl["Token"].get<std::string>();
    std::string uhs = xbl["DisplayClaims"]["xui"][0]["uhs"].get<std::string>();

    json xsts = postJsonOk("https://xsts.auth.xboxlive.com/xsts/authorize",
        { {"Properties",
          {{"SandboxId", "RETAIL"}, {"UserTokens", json::array({xblToken})}}},
         {"RelyingParty", "rp://api.minecraftservices.com/"},
         {"TokenType", "JWT"} });
    std::string xstsToken = xsts["Token"].get<std::string>();

    json mc = postJsonOk("https://api.minecraftservices.com/authentication/login_with_xbox",
        { {"identityToken", "XBL3.0 x=" + uhs + ";" + xstsToken} });
    std::string mcToken = mc["access_token"].get<std::string>();

    auto r = httpGet("https://api.minecraftservices.com/minecraft/profile",
        { "Authorization: Bearer " + mcToken });
    if (r.status == 404)
        throw std::runtime_error(tl("На этом аккаунте нет лицензии Minecraft: Java Edition"));
    if (r.status != 200)
        throw std::runtime_error("Minecraft profile: HTTP " + std::to_string(r.status));
    json p = json::parse(r.body);

    Account a;
    a.type = AccType::Microsoft;
    a.username = p["name"].get<std::string>();
    a.uuid = p["id"].get<std::string>();
    a.accessToken = mcToken;
    return a;
}

static const char* MS_BASE = "https://login.microsoftonline.com/consumers/oauth2/v2.0";
static const char* MS_SCOPE = "XboxLive.signin offline_access";

Account loginMicrosoft(const std::string& clientId,
    std::function<void(const std::string&, const std::string&, int)> onCode,
    const std::atomic<bool>* cancel) {
    if (clientId.empty())
        throw std::runtime_error(tl("Не задан msClientId в config.json (ID приложения из Azure)"));

    auto dr = httpPost(std::string(MS_BASE) + "/devicecode",
        "client_id=" + urlEncode(clientId) + "&scope=" + urlEncode(MS_SCOPE),
        "application/x-www-form-urlencoded");
    if (dr.status != 200) throw std::runtime_error("devicecode: " + errorText(dr));
    json dc = json::parse(dr.body);

    if (onCode) {
        onCode(dc.value("verification_uri_complete", dc["verification_uri"].get<std::string>()),
            dc["user_code"].get<std::string>(), dc.value("expires_in", 900));
    }
    else {
        std::cout << tl("\nОткройте ") << dc["verification_uri"].get<std::string>()
            << tl(" и введите код: ") << dc["user_code"].get<std::string>() << "\n"
            << tl("Жду подтверждения...\n");
    }

    int interval = dc.value("interval", 5);
    int expires = dc.value("expires_in", 900);
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(expires);

    while (std::chrono::steady_clock::now() < deadline) {
        // спим короткими кусками, чтобы быстро реагировать на отмену
        for (int ms = 0; ms < interval * 1000; ms += 200) {
            if (cancel && cancel->load()) throw std::runtime_error("Отменено");  // маркер отмены (= kCancelled), не переводится
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
        if (cancel && cancel->load()) throw std::runtime_error("Отменено");  // маркер отмены (= kCancelled), не переводится
        auto tr = httpPost(std::string(MS_BASE) + "/token",
            "grant_type=" + urlEncode("urn:ietf:params:oauth:grant-type:device_code") +
            "&client_id=" + urlEncode(clientId) +
            "&device_code=" + urlEncode(dc["device_code"].get<std::string>()),
            "application/x-www-form-urlencoded");
        json t = json::parse(tr.body, nullptr, false);
        if (tr.status == 200 && t.is_object()) {
            Account a = xboxChain(t["access_token"].get<std::string>());
            a.refreshToken = t.value("refresh_token", "");
            return a;
        }
        std::string err = t.is_object() ? t.value("error", "") : "";
        if (err == "authorization_pending") continue;
        if (err == "slow_down") {
            interval += 5;
            continue;
        }
        throw std::runtime_error("Microsoft: " + errorText(tr));
    }
    throw std::runtime_error(tl("Время ожидания входа истекло"));
}

// ---------- обновление токенов ----------

void refreshAccount(Account& a, const std::string& msClientId) {
    if (a.type == AccType::Offline) return;

    if (a.type == AccType::ElyBy && a.oauth) {
        // вход через сайт: обновляем токен по refresh_token (токен Ely.by живёт недолго)
        if (a.refreshToken.empty()) throw std::runtime_error(tl("Ely.by: сессия истекла, войдите заново (") + std::string("no refresh_token)"));
        json t;
        try {
            std::string body = form({{"client_id", kElyClientId},
                                     {"scope", ELY_SCOPES},
                                     {"grant_type", "refresh_token"},
                                     {"refresh_token", a.refreshToken}});
            if (*kElyClientSecret) body += "&client_secret=" + urlEncode(kElyClientSecret);
            t = elyTokenRequest(body);
        } catch (const std::exception& e) {
            throw std::runtime_error(tl("Ely.by: сессия истекла, войдите заново (") + std::string(e.what()) + ")");
        }
        a.accessToken = t["access_token"].get<std::string>();
        a.refreshToken = t.value("refresh_token", a.refreshToken);
        try {
            elyFillProfile(a);  // ник мог поменяться
        } catch (const std::exception&) {
        }
        return;
    }
    if (a.type == AccType::ElyBy) {
        auto v = httpPostJson(std::string(ELY_AUTH) + "/validate", { {"accessToken", a.accessToken} });
        if (v.status == 200 || v.status == 204) return;
        auto r = httpPostJson(std::string(ELY_AUTH) + "/refresh",
            { {"accessToken", a.accessToken}, {"clientToken", a.clientToken} });
        if (r.status != 200)
            throw std::runtime_error(tl("Ely.by: сессия истекла, войдите заново (") + errorText(r) + ")");
        a.accessToken = json::parse(r.body)["accessToken"].get<std::string>();
        return;
    }

    // Microsoft
    if (a.refreshToken.empty()) throw std::runtime_error(tl("Нет refresh_token, войдите заново"));
    auto tr = httpPost(std::string(MS_BASE) + "/token",
        "grant_type=refresh_token&client_id=" + urlEncode(msClientId) +
        "&refresh_token=" + urlEncode(a.refreshToken) +
        "&scope=" + urlEncode(MS_SCOPE),
        "application/x-www-form-urlencoded");
    if (tr.status != 200)
        throw std::runtime_error(tl("Microsoft: не удалось обновить токен, войдите заново (") +
            errorText(tr) + ")");
    json t = json::parse(tr.body);
    Account fresh = xboxChain(t["access_token"].get<std::string>());
    a.username = fresh.username;
    a.uuid = fresh.uuid;
    a.accessToken = fresh.accessToken;
    a.refreshToken = t.value("refresh_token", a.refreshToken);
}

// ---------- скины ----------

namespace {
    std::string base64Decode(const std::string& in) {
        static const std::string tbl = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string out;
        int val = 0, bits = -8;
        for (unsigned char c : in) {
            if (c == '=') break;
            auto pos = tbl.find(static_cast<char>(c));
            if (pos == std::string::npos) continue;
            val = (val << 6) + static_cast<int>(pos);
            bits += 6;
            if (bits >= 0) {
                out.push_back(static_cast<char>((val >> bits) & 0xFF));
                bits -= 8;
            }
        }
        return out;
    }

    bool looksLikePng(const std::string& b) { return b.size() > 8 && b.compare(1, 3, "PNG") == 0; }
}  // namespace

std::string fetchSkinPng(const Account& a) {
    try {
        if (a.type == AccType::ElyBy) {
            auto r = httpGet("https://skinsystem.ely.by/skins/" + urlEncode(a.username) + ".png");
            return (r.status == 200 && looksLikePng(r.body)) ? r.body : std::string();
        }
        if (a.type == AccType::Microsoft) {
            auto r = httpGet("https://sessionserver.mojang.com/session/minecraft/profile/" + a.uuid);
            if (r.status != 200) return {};
            json prof = json::parse(r.body);
            for (auto& prop : prof.value("properties", json::array())) {
                if (prop.value("name", "") != "textures") continue;
                json tex = json::parse(base64Decode(prop.value("value", "")));
                std::string url = tex["textures"]["SKIN"]["url"].get<std::string>();
                // Mojang отдаёт http://textures.minecraft.net/..., берём https
                if (url.rfind("http://", 0) == 0) url = "https://" + url.substr(7);
                auto sk = httpGet(url);
                return (sk.status == 200 && looksLikePng(sk.body)) ? sk.body : std::string();
            }
        }
    }
    catch (...) {
    }
    return {};
}