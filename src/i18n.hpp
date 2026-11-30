#pragma once
#include <string>

// Локализация: русский (исходный язык текстов), английский, украинский.
// Тексты в коде пишутся по-русски; tl("…") возвращает перевод на текущий язык
// (или сам текст, если перевода нет). Словарь — в i18n_table.inc.

// "ru" | "en" | "uk"
void setLanguage(const std::string& code);
const std::string& currentLanguage();
// Язык системы: uk для украинской, ru для русской/белорусской, иначе en
std::string systemLanguage();

// Перевод текста. Указатель живёт всё время работы программы.
const char* tl(const char* ru);
// Перевод на указанный язык (не меняя текущий)
const char* tl(const char* ru, const std::string& lang);
