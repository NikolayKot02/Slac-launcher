#pragma once
#include <string>
#include <vector>
#include "util.hpp"

// Переводы из отдельного GitHub-репозитория.
//
// Устройство репозитория переводов (ветка задаётся в updater.hpp, по умолчанию main):
//   languages.json            — список языков: {"languages": [{"code": "en", "name": "English"}, ...]}
//   en.json, ru.json, uk.json — переводы: {"English text (ключ)": "перевод", ...}
// Пустой или отсутствующий перевод = берётся встроенный (или русский текст).
//
// Лаунчер кладёт скачанные файлы в <data>/translations и при запуске берёт их оттуда,
// а в фоне обновляет из репозитория.

struct LanguageInfo {
    std::string code;  // "en"
    std::string name;  // "English" — на самом языке
};

// Встроенные языки + языки из скачанного languages.json (без повторов)
std::vector<LanguageInfo> availableLanguages(const fs::path& cacheDir);

// Подключает перевод текущего языка из cacheDir/<язык>.json (если файл есть).
// Возвращает true, если перевод из файла подключён.
bool applyCachedTranslation(const fs::path& cacheDir);

// Скачивает languages.json и файлы всех языков из репозитория в cacheDir.
// Возвращает true, если какой-то файл изменился. Ошибки сети — исключением.
bool refreshTranslations(const std::string& repo, const std::string& branch, const fs::path& cacheDir);

// Выгружает встроенные переводы в файлы для репозитория переводов
// (languages.json, en.json, ru.json, uk.json, template.json, README.md). Ключи — английский текст.
void exportTranslations(const fs::path& outDir);

// Дописывает в файлы репозитория переводов (папка dir) ключи, которых там ещё нет.
// Уже переведённое не трогает. en/ru/uk получают встроенный перевод, остальные языки и
// template.json — пустое значение. Ключи, которых больше нет в лаунчере, не удаляются (только в отчёте).
struct TranslationFileUpdate {
    std::string file;
    std::vector<std::string> added;
    std::vector<std::string> obsolete;
};
std::vector<TranslationFileUpdate> updateTranslationFiles(const fs::path& dir);
