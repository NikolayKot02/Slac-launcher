#pragma once
#include <string>
#include <unordered_map>
#include <vector>

// Локализация. Тексты в коде пишутся по-русски; tl("…") возвращает перевод на текущий язык.
// Откуда берётся перевод (по порядку):
//   1) файл <язык>.json из репозитория переводов (скачивается в data/translations, см. translations.hpp);
//   2) встроенная таблица i18n_table.inc (английский и украинский);
//   3) сам русский текст.

// Код языка: "ru", "en", "uk" или любой другой из репозитория переводов ("de", "pl"...)
void setLanguage(const std::string& code);
const std::string& currentLanguage();
// Язык системы: uk для украинской, ru для русской/белорусской, иначе en
std::string systemLanguage();

// Перевод текста. Указатель живёт всё время работы программы.
const char* tl(const char* ru);
// Перевод на указанный язык (не меняя текущий)
const char* tl(const char* ru, const std::string& lang);

// Подключить перевод из файла для языка lang (русский текст -> перевод). Можно вызывать повторно.
void setTranslationOverlay(const std::string& lang, std::unordered_map<std::string, std::string> map);
void clearTranslationOverlay();

// Встроенная таблица целиком — для выгрузки в репозиторий переводов
struct BuiltinTranslation {
    const char* ru;
    const char* en;
    const char* uk;
};
std::vector<BuiltinTranslation> builtinTranslations();
