#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <memory>
#include <string>
#include <vector>
#include <set>
#include <stdexcept>
#include "launcher.hpp"
#include "modrinth.hpp"

namespace {
    constexpr COLORREF BG = RGB(18, 20, 28), PANEL = RGB(27, 31, 43), TEXT = RGB(235, 239, 248), MUTED = RGB(151, 162, 183), ACCENT = RGB(91, 110, 255);
    enum {
        ID_CREATE = 101, ID_EDIT = 102, ID_MODS = 103, ID_PLAY = 104, ID_REFRESH = 105, ID_LIST = 106, ID_ACCOUNT = 107, ID_NICK = 108,
        C_NAME = 201, C_VERSION = 202, C_LOADER = 203, C_CREATE = 204,
        P_NAME = 301, P_MEMORY = 302, P_JVM = 303, P_SAVE = 304,
        M_QUERY = 401, M_SEARCH = 402, M_RESULTS = 403, M_INSTALL = 404
    };
    std::unique_ptr<Launcher> app;
    std::vector<Instance> instances;
    std::vector<ModrinthProject> modResults;
    HWND mainWnd{}, listWnd{}, statusWnd{}, createWnd{}, profileWnd{}, modsWnd{};
    HFONT fontNormal{}, fontTitle{};
    Instance editing;

    std::wstring wide(const std::string& s) { if (s.empty()) return {}; int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0); std::wstring r(n, L'\0'); MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, r.data(), n); r.pop_back(); return r; }
    std::string utf8(const std::wstring& s) { if (s.empty()) return {}; int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, nullptr, 0, nullptr, nullptr); std::string r(n, '\0'); WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, r.data(), n, nullptr, nullptr); r.pop_back(); return r; }
    std::wstring text(HWND w, int id) { HWND c = GetDlgItem(w, id); int n = GetWindowTextLengthW(c); std::wstring s(n + 1, L'\0'); GetWindowTextW(c, s.data(), n + 1); s.resize(n); return s; }
    void setStatus(const std::wstring& s) { if (statusWnd) SetWindowTextW(statusWnd, s.c_str()); }
    HWND control(HWND parent, const wchar_t* cls, const wchar_t* caption, DWORD style, int x, int y, int w, int h, int id = 0) {
        HWND c = CreateWindowExW(0, cls, caption, WS_CHILD | WS_VISIBLE | style, x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(fontNormal), TRUE); return c;
    }
    void label(HWND p, const wchar_t* t, int x, int y, int w = 180) { control(p, L"STATIC", t, 0, x, y, w, 22); }
    void button(HWND p, const wchar_t* t, int id, int x, int y, int w = 130) { control(p, L"BUTTON", t, BS_PUSHBUTTON | WS_TABSTOP, x, y, w, 34, id); }
    void refresh() {
        instances = app->listInstances(); SendMessageW(listWnd, LB_RESETCONTENT, 0, 0);
        for (auto& i : instances) { std::wstring row = wide(i.name) + L"     " + wide(i.mcVersion) + L"     " + (i.loader == "fabric" ? L"FABRIC" : L"VANILLA"); SendMessageW(listWnd, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(row.c_str())); }
        setStatus(L"Библиотека обновлена  •  сборок: " + std::to_wstring(instances.size()));
    }
    void errorBox(HWND w, const std::exception& e) { auto msg = wide(e.what()); MessageBoxW(w, msg.c_str(), L"Slac Launcher", MB_OK | MB_ICONERROR); }
    LRESULT CALLBACK ChildProc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
        switch (m) {
        case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: { HDC dc = (HDC)wp; SetTextColor(dc, TEXT); SetBkColor(dc, PANEL); static HBRUSH b = CreateSolidBrush(PANEL); return (LRESULT)b; }
        case WM_COMMAND: try {
            switch (LOWORD(wp)) {
            case C_CREATE: { auto name = utf8(text(w, C_NAME)), ver = utf8(text(w, C_VERSION)); int sel = (int)SendMessageW(GetDlgItem(w, C_LOADER), CB_GETCURSEL, 0, 0); std::string loader = sel == 1 ? "fabric" : "vanilla"; if (name.empty() || ver.empty()) throw std::runtime_error("Заполните название и версию Minecraft."); setStatus(L"Устанавливаю сборку..."); app->createInstance(name, ver, loader); refresh(); DestroyWindow(w); createWnd = nullptr; break; }
            case P_SAVE: { editing.name = utf8(text(w, P_NAME)); editing.memoryMb = std::stoi(utf8(text(w, P_MEMORY))); editing.extraJvmArgs = utf8(text(w, P_JVM)); if (editing.memoryMb < 512 || editing.memoryMb>65536) throw std::runtime_error("Память должна быть от 512 до 65536 МБ."); app->updateInstance(editing); refresh(); DestroyWindow(w); profileWnd = nullptr; break; }
            case M_SEARCH: { int ix = (int)SendMessageW(listWnd, LB_GETCURSEL, 0, 0); if (ix == LB_ERR) throw std::runtime_error("Сначала выберите сборку в главном окне."); auto q = utf8(text(w, M_QUERY)); modResults = modrinthSearch(instances[(size_t)ix], q); HWND lb = GetDlgItem(w, M_RESULTS); SendMessageW(lb, LB_RESETCONTENT, 0, 0); for (auto& p : modResults) { auto line = wide(p.title) + L"  •  " + std::to_wstring(p.downloads) + L" загрузок"; SendMessageW(lb, LB_ADDSTRING, 0, (LPARAM)line.c_str()); } SetWindowTextW(GetDlgItem(w, 0), L""); break; }
            case M_INSTALL: { int ix = (int)SendMessageW(listWnd, LB_GETCURSEL, 0, 0), ri = (int)SendMessageW(GetDlgItem(w, M_RESULTS), LB_GETCURSEL, 0, 0); if (ix == LB_ERR || ri == LB_ERR) throw std::runtime_error("Выберите сборку и мод."); std::set<std::string> seen; modrinthAdd(instances[(size_t)ix], modResults[(size_t)ri].slug, seen); MessageBoxW(w, L"Мод и обязательные зависимости установлены.", L"Modrinth", MB_OK | MB_ICONINFORMATION); break; }
            }
        }
                       catch (const std::exception& e) { errorBox(w, e); setStatus(L"Операция завершилась с ошибкой."); } return 0;
        case WM_DESTROY: if (w == createWnd)createWnd = nullptr; if (w == profileWnd)profileWnd = nullptr; if (w == modsWnd)modsWnd = nullptr; return 0;
        }
        return DefWindowProcW(w, m, wp, lp);
    }
    HWND makeChild(const wchar_t* title, int width, int height) { HWND w = CreateWindowExW(WS_EX_TOOLWINDOW, L"SlacChild", title, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, width, height, mainWnd, nullptr, GetModuleHandleW(nullptr), nullptr); ShowWindow(w, SW_SHOW); return w; }
    void openCreate() { if (createWnd) { SetForegroundWindow(createWnd); return; } createWnd = makeChild(L"Новая сборка", 520, 340); label(createWnd, L"СОЗДАНИЕ СБОРКИ", 24, 20, 300); label(createWnd, L"Название профиля", 24, 62); control(createWnd, L"EDIT", L"My Minecraft", WS_BORDER | ES_AUTOHSCROLL, 24, 85, 440, 30, C_NAME); label(createWnd, L"Версия Minecraft", 24, 128); control(createWnd, L"EDIT", L"1.20.1", WS_BORDER | ES_AUTOHSCROLL, 24, 151, 210, 30, C_VERSION); label(createWnd, L"Загрузчик", 260, 128); HWND cb = control(createWnd, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, 260, 151, 204, 150, C_LOADER); SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)L"Vanilla"); SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)L"Fabric"); SendMessageW(cb, CB_SETCURSEL, 0, 0); button(createWnd, L"Создать сборку", C_CREATE, 334, 235, 130); }
    void openProfile() { int ix = (int)SendMessageW(listWnd, LB_GETCURSEL, 0, 0); if (ix == LB_ERR) { MessageBoxW(mainWnd, L"Выберите профиль.", L"Slac Launcher", MB_OK | MB_ICONINFORMATION); return; } if (profileWnd) { SetForegroundWindow(profileWnd); return; } editing = instances[(size_t)ix]; profileWnd = makeChild(L"Настройки профиля", 520, 390); label(profileWnd, L"НАСТРОЙКИ ПРОФИЛЯ", 24, 20, 300); label(profileWnd, L"Название", 24, 62); control(profileWnd, L"EDIT", wide(editing.name).c_str(), WS_BORDER | ES_AUTOHSCROLL, 24, 85, 440, 30, P_NAME); label(profileWnd, L"Выделенная память (МБ)", 24, 132); control(profileWnd, L"EDIT", std::to_wstring(editing.memoryMb).c_str(), WS_BORDER | ES_NUMBER, 24, 155, 200, 30, P_MEMORY); label(profileWnd, L"Дополнительные аргументы JVM", 24, 202); control(profileWnd, L"EDIT", wide(editing.extraJvmArgs).c_str(), WS_BORDER | ES_AUTOHSCROLL, 24, 225, 440, 30, P_JVM); button(profileWnd, L"Сохранить", P_SAVE, 334, 290, 130); }
    void openMods() { if (modsWnd) { SetForegroundWindow(modsWnd); return; } int ix = (int)SendMessageW(listWnd, LB_GETCURSEL, 0, 0); if (ix == LB_ERR) { MessageBoxW(mainWnd, L"Выберите Fabric-сборку.", L"Modrinth", MB_OK | MB_ICONINFORMATION); return; } modsWnd = makeChild(L"Каталог модов — Modrinth", 650, 510); label(modsWnd, L"MODRINTH  /  ПОИСК МОДОВ", 24, 18, 350); control(modsWnd, L"EDIT", L"Sodium, minimap...", WS_BORDER | ES_AUTOHSCROLL, 24, 55, 440, 32, M_QUERY); button(modsWnd, L"Найти", M_SEARCH, 480, 54, 120); HWND lb = control(modsWnd, L"LISTBOX", L"", WS_BORDER | LBS_NOTIFY | WS_VSCROLL, 24, 105, 576, 290, M_RESULTS); button(modsWnd, L"Установить выбранный", M_INSTALL, 420, 414, 180); }
    LRESULT CALLBACK MainProc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
        switch (m) {
        case WM_CREATE: { label(w, L"SLAC", 28, 20, 200); label(w, L"MINECRAFT  •  GAME LIBRARY", 28, 52, 300); listWnd = control(w, L"LISTBOX", L"", WS_BORDER | LBS_NOTIFY | WS_VSCROLL, 28, 105, 700, 320, ID_LIST); button(w, L"Создать сборку", ID_CREATE, 28, 450, 150); button(w, L"Изменить профиль", ID_EDIT, 190, 450, 160); button(w, L"Моды Modrinth", ID_MODS, 362, 450, 150); button(w, L"Играть", ID_PLAY, 598, 450, 130); button(w, L"Обновить", ID_REFRESH, 28, 500, 110); label(w, L"Офлайн-ник", 160, 503, 100); control(w, L"EDIT", L"Player", WS_BORDER | ES_AUTOHSCROLL, 260, 500, 170, 30, ID_NICK); button(w, L"Добавить аккаунт", ID_ACCOUNT, 445, 498, 160); statusWnd = control(w, L"STATIC", L"Запуск...", SS_LEFT, 28, 550, 700, 24); refresh(); return 0; }
        case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: { HDC dc = (HDC)wp; SetTextColor(dc, TEXT); SetBkColor(dc, PANEL); static HBRUSH b = CreateSolidBrush(PANEL); return(LRESULT)b; }
        case WM_ERASEBKGND: { RECT r; GetClientRect(w, &r); FillRect((HDC)wp, &r, CreateSolidBrush(BG)); return 1; }
        case WM_COMMAND: try {
            switch (LOWORD(wp)) {
            case ID_ACCOUNT: { auto nick = utf8(text(w, ID_NICK)); if (nick.empty()) throw std::runtime_error("Введите игровой ник."); app->accounts.accounts.push_back(loginOffline(nick)); app->accounts.save(); setStatus(L"Офлайн-аккаунт добавлен: " + wide(nick)); break; }
            case ID_CREATE:openCreate(); break; case ID_EDIT:openProfile(); break; case ID_MODS:openMods(); break; case ID_REFRESH:refresh(); break;
            case ID_PLAY: { int ix = (int)SendMessageW(listWnd, LB_GETCURSEL, 0, 0); if (ix == LB_ERR)throw std::runtime_error("Выберите сборку."); if (app->accounts.accounts.empty())throw std::runtime_error("Добавьте аккаунт через accounts.json или существующий способ авторизации."); auto& a = app->accounts.accounts.front(); refreshAccount(a, app->cfg.msClientId); app->accounts.save(); setStatus(L"Подготовка Minecraft..."); int code = app->play(instances[(size_t)ix], a); setStatus(L"Игра завершилась. Код: " + std::to_wstring(code)); break; }
            }
        }
                       catch (const std::exception& e) { errorBox(w, e); setStatus(L"Ошибка"); }return 0;
        case WM_DESTROY:PostQuitMessage(0); return 0;
        }return DefWindowProcW(w, m, wp, lp);
    }
}
int WINAPI wWinMain(HINSTANCE h, HINSTANCE, PWSTR, int show) {
    try { httpInit(); app = std::make_unique<Launcher>("data"); }
    catch (const std::exception& e) { MessageBoxA(nullptr, e.what(), "Slac Launcher", MB_ICONERROR); return 1; }
    INITCOMMONCONTROLSEX ic{ sizeof(ic),ICC_STANDARD_CLASSES }; InitCommonControlsEx(&ic); fontNormal = CreateFontW(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI"); fontTitle = CreateFontW(30, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    WNDCLASSW c{}; c.lpfnWndProc = MainProc; c.hInstance = h; c.lpszClassName = L"SlacMain"; c.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)); c.hbrBackground = CreateSolidBrush(BG); RegisterClassW(&c); WNDCLASSW d{}; d.lpfnWndProc = ChildProc; d.hInstance = h; d.lpszClassName = L"SlacChild"; d.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)); d.hbrBackground = CreateSolidBrush(BG); RegisterClassW(&d);
    mainWnd = CreateWindowExW(0, L"SlacMain", L"Slac Launcher", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 780, 650, nullptr, nullptr, h, nullptr); if (!mainWnd)return 1; ShowWindow(mainWnd, show); UpdateWindow(mainWnd); MSG msg{}; while (GetMessageW(&msg, nullptr, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }return(int)msg.wParam;
}
