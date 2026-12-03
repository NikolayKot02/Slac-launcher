#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <vector>
#include "util.hpp"

enum class AccType { Offline, ElyBy, Microsoft };

// Вход в Ely.by через сайт (OAuth2), как в других лаунчерах: открывается страница Ely.by,
// после «Войти» браузер возвращается на http://127.0.0.1:<порт>/ely, и лаунчер получает код.
// Приложение регистрируется на https://account.ely.by/dev/applications с типом «Десктопное приложение»:
// у «Веб-сайта» Ely.by запрещает адреса localhost/127.0.0.1, а десктопному разрешает возврат на 127.0.0.1
// с любым портом и не требует client_secret (вместо него PKCE). В репозитории client_id пустой —
// сборка на GitHub вписывает его из секрета ELY_CLIENT_ID (и ELY_CLIENT_SECRET, если он есть), см. build.yml.
// Строки с пустыми кавычками ниже не меняйте: сборка ищет их как есть.
inline constexpr const char* kElyClientId = "";
inline constexpr const char* kElyClientSecret = "";
inline constexpr int kElyRedirectPort = 25595;

struct Account {
    AccType type = AccType::Offline;
    std::string username;
    std::string uuid;          // 32 hex без дефисов
    std::string accessToken;   // офлайн: "0"
    std::string refreshToken;  // Microsoft
    std::string clientToken;   // Ely.by (вход по паролю)
    bool oauth = false;        // Ely.by: вход через сайт (OAuth2), refreshToken — от Ely.by

    std::string typeName() const;
};

class AccountStore {
public:
    std::vector<Account> accounts;
    void load(const fs::path& file);
    void save() const;

private:
    fs::path file_;
};

std::string offlineUuid(const std::string& name);
Account loginOffline(const std::string& nick);
Account loginElyBy(const std::string& login, const std::string& password);
// Device code flow: msClientId = ID вашего приложения из Azure (Entra ID)
// onCode(url, code, expiresInSec) вызывается, когда нужно показать пользователю код входа.
// Если не задан, код печатается в консоль.
// Если *cancel станет true, ожидание входа прерывается с исключением "Отменено".
Account loginMicrosoft(const std::string& msClientId,
    std::function<void(const std::string&, const std::string&, int)> onCode = {},
    const std::atomic<bool>* cancel = nullptr);
// Обновляет токены перед запуском (Ely.by: validate/refresh, Microsoft: refresh_token)
void refreshAccount(Account& a, const std::string& msClientId);

// Скачивает PNG-скин аккаунта (Ely.by: skinsystem, Microsoft: sessionserver Mojang).
// Для офлайн-аккаунтов и при любой ошибке возвращает пустую строку (исключений не бросает).
std::string fetchSkinPng(const Account& a);
// ---------- Ely.by через сайт (OAuth2) ----------
bool elyOAuthConfigured();     // задан ли client_id
std::string elyRedirectUri();  // http://127.0.0.1:25595/ely
// PKCE (RFC 7636): verifier хранится у лаунчера, challenge уходит на страницу входа
struct ElyPkce {
    std::string verifier, challenge;
};
ElyPkce elyMakePkce();
// Страница входа Ely.by
std::string elyAuthorizeUrl(const std::string& state, const std::string& codeChallenge);
// Обменивает код из адреса возврата на токены и получает профиль (ник, UUID)
Account loginElyByOAuth(const std::string& code, const std::string& codeVerifier);
