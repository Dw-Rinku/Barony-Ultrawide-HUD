#define _WIN32_WINNT 0x0A00
#include "version.hpp"
#include <shellapi.h>
#include <cwchar>
#include <string>

namespace {
using std::wstring;
constexpr wchar_t title[] = L"Barony | Ultrawide HUD";
constexpr wchar_t dllName[] = L"UltrawideHUD.dll";
constexpr char moduleSha[] = HUD_DIGEST;
constexpr wchar_t appKey[] =
    LR"(SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 371970)";
constexpr wchar_t steamKey[] = LR"(SOFTWARE\Valve\Steam)";
constexpr wchar_t gameSuffix[] = LR"(\steamapps\common\Barony\barony.exe)";

wstring readLocation(const wchar_t* key, const wchar_t* value, DWORD view) {
    wchar_t buffer[MAX_PATH]{};
    DWORD bytes = sizeof(buffer);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, key, value, RRF_RT_REG_SZ | view,
                     nullptr, buffer, &bytes) != ERROR_SUCCESS) return {};
    wstring path(buffer);
    while (!path.empty() && (path.back() == L'\\' || path.back() == L'/'))
        path.pop_back();
    return path;
}

// Accept only a fully qualified drive path to the original game.
bool gamePath(const wstring& path) {
    if (path.size() < 4 || path.size() >= MAX_PATH || path[1] != L':' ||
        path[2] != L'\\' || !((path[0] >= L'A' && path[0] <= L'Z') ||
        (path[0] >= L'a' && path[0] <= L'z'))) return false;
    return _wcsicmp(path.c_str() + path.find_last_of(L'\\') + 1, L"barony.exe") == 0;
}

bool exists(const wstring& file) {
    DWORD attr = GetFileAttributesW(file.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

wstring findGame() {
    // First use the app-specific registration. The library may be on another drive.
    for (DWORD view : {RRF_SUBKEY_WOW6464KEY, RRF_SUBKEY_WOW6432KEY}) {
        auto dir = readLocation(appKey, L"InstallLocation", view);
        if (dir.empty()) continue;
        auto exe = dir + L"\\barony.exe";
        if (gamePath(exe) && exists(exe)) return exe;
    }
    for (DWORD view : {RRF_SUBKEY_WOW6432KEY, RRF_SUBKEY_WOW6464KEY}) {
        auto steam = readLocation(steamKey, L"InstallPath", view);
        if (steam.empty()) continue;
        auto exe = steam + gameSuffix;
        if (gamePath(exe) && exists(exe)) return exe;
    }
    wstring fallback = wstring(LR"(C:\Program Files (x86)\Steam)") + gameSuffix;
    return exists(fallback) ? fallback : wstring{};
}
} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
    int argc = 0;
    auto argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return 1;
    const bool verify = argc > 1 && wcscmp(argv[1], L"--verify") == 0;
    const int first = verify ? 2 : 1;
    const bool manual = argc > first;
    const wstring requested = manual ? argv[first] : L"";
    LocalFree(argv);
    auto error = [&](int code, const wchar_t* message) {
        if (!verify) MessageBoxW(nullptr, message, title, MB_ICONWARNING | MB_OK);
        return code;
    };
    if (argc > first + 1 || (manual && !gamePath(requested)))
        return error(8, L"Select the original barony.exe from your Steam installation.\n\n"
                        L"Drop that file onto Play-Barony.exe or run the launcher without arguments.");
    wchar_t self[MAX_PATH]{};
    DWORD n = GetModuleFileNameW(nullptr, self, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return error(1, L"The launcher's path is too long. Extract the mod to a shorter path.");
    const wstring path(self);
    const auto dll = path.substr(0, path.find_last_of(L'\\') + 1) + dllName;
    const wstring exe = manual ? requested : findGame();
    if (exe.empty() || !exists(exe))
        return error(9, L"Could not find Barony.\n\nIn Steam, open Barony's local files. "
                        L"Drag barony.exe onto Play-Barony.exe to select it manually.");
    const auto dir = exe.substr(0, exe.find_last_of(L'\\'));
    if (!checked(exe.c_str(), gameSha) ||
        !checked((dir + L"\\SDL2.dll").c_str(), sdlSha) ||
        !checked((dir + L"\\glew32.dll").c_str(), glewSha))
        return error(2, L"This installation does not match the supported Steam build of Barony 5.0.2.\n\n"
                        L"Launch the game normally through Steam until a compatible mod is available.");
    if (!checked(dll.c_str(), moduleSha))
        return error(3, L"UltrawideHUD.dll is missing or does not match the launcher.\n\n"
                        L"Extract both files from the same ZIP into one folder.");
    if (GetEnvironmentVariableW(L"SDL_DYNAMIC_API", nullptr, 0))
        return error(4, L"SDL_DYNAMIC_API is already in use. This launcher will not override it.");
    if (!exists(dir + L"\\steam_appid.txt"))
        return error(5, L"steam_appid.txt is missing from the selected Barony folder. "
                        L"Check your Steam installation.");
    if (verify) return 0;

    // Only this launcher and its child see the override. Steam files stay in place.
    if (!SetEnvironmentVariableW(L"SDL_DYNAMIC_API", dll.c_str()))
        return error(6, L"Windows could not prepare the HUD module. Try a shorter folder path.");
    STARTUPINFOW start{};
    start.cb = sizeof(start);
    PROCESS_INFORMATION child{};
    wstring command = L"\"" + exe + L"\"";
    BOOL launched = CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE,
                                   0, nullptr, dir.c_str(), &start, &child);
    SetEnvironmentVariableW(L"SDL_DYNAMIC_API", nullptr);
    if (!launched)
        return error(7, L"Could not start Barony. Open Steam and close any running copy of the game, then try again.");
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
    return 0;
}
