#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <vector>
#include "util.hpp"

enum class AccType { Offline, ElyBy, Microsoft };

struct Account {
    AccType type = AccType::Offline;
    std::string username;
    std::string uuid;          // 32 hex без дефисов
    std::string accessToken;   // офлайн: "0"
    std::string refreshToken;  // Microsoft
    std::string clientToken;   // Ely.by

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