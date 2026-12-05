#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <vector>
#include "util.hpp"

enum class AccType { Offline, ElyBy, Microsoft };

inline constexpr const char* kElyClientId = "";
inline constexpr const char* kElyClientSecret = "";
inline constexpr int kElyRedirectPort = 25595;

struct Account {
    AccType type = AccType::Offline;
    std::string username;
    std::string uuid;
    std::string accessToken;
    std::string refreshToken;
    std::string clientToken;
    bool oauth = false;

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
Account loginMicrosoft(const std::string& msClientId,
    std::function<void(const std::string&, const std::string&, int)> onCode = {},
    const std::atomic<bool>* cancel = nullptr);
void refreshAccount(Account& a, const std::string& msClientId);

std::string fetchSkinPng(const Account& a);
bool elyOAuthConfigured();
std::string elyRedirectUri();
struct ElyPkce {
    std::string verifier, challenge;
};
ElyPkce elyMakePkce();
std::string elyAuthorizeUrl(const std::string& state, const std::string& codeChallenge);
Account loginElyByOAuth(const std::string& code, const std::string& codeVerifier);
