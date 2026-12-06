#include "Config.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

std::wstring AppConfig::GetConfigPath() {
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring exePath(path);
    size_t pos = exePath.find_last_of(L"\\/");
    return (pos != std::wstring::npos ? exePath.substr(0, pos + 1) : L"") + L"config.json";
}

static bool ExtractInt(const std::string& json, const std::string& key, int& out) {
    std::string pattern = "\"" + key + "\"";
    size_t pos = json.find(pattern);
    if (pos == std::string::npos) return false;
    pos = json.find(':', pos + pattern.size());
    if (pos == std::string::npos) return false;
    try {
        out = std::stoi(json.substr(pos + 1));
        return true;
    } catch (...) { return false; }
}

static bool ExtractBool(const std::string& json, const std::string& key, bool& out) {
    std::string pattern = "\"" + key + "\"";
    size_t pos = json.find(pattern);
    if (pos == std::string::npos) return false;
    pos = json.find(':', pos + pattern.size());
    if (pos == std::string::npos) return false;
    size_t tPos = json.find("true", pos);
    size_t fPos = json.find("false", pos);
    size_t endLine = json.find_first_of(",}\n", pos);
    if (tPos != std::string::npos && tPos < endLine) { out = true; return true; }
    if (fPos != std::string::npos && fPos < endLine) { out = false; return true; }
    return false;
}

AppConfig AppConfig::Load() {
    AppConfig cfg;
    std::ifstream file{ std::filesystem::path(GetConfigPath()) };
    if (!file.is_open()) return cfg;
    std::stringstream ss;
    ss << file.rdbuf();
    std::string json = ss.str();

    int val = 0;
    if (ExtractInt(json, "style", val)) cfg.style = (val == 1) ? BarStyle::IPhonePill : BarStyle::MacBookNotch;
    if (ExtractInt(json, "hotkeyMods", val)) cfg.hotkeyMods = static_cast<UINT>(val);
    if (ExtractInt(json, "hotkeyVk", val)) cfg.hotkeyVk = static_cast<UINT>(val);
    if (ExtractInt(json, "monitorIndex", val)) cfg.monitorIndex = val;
    ExtractBool(json, "autoHideMaximized", cfg.autoHideMaximized);
    ExtractBool(json, "hideWhenIdle", cfg.hideWhenIdle);
    ExtractBool(json, "oledPixelShift", cfg.oledPixelShift);
    ExtractBool(json, "startWithWindows", cfg.startWithWindows);
    return cfg;
}

void AppConfig::Save() const {
    std::ofstream file{ std::filesystem::path(GetConfigPath()), std::ios::trunc };
    if (!file.is_open()) return;
    file << "{\n"
         << "  \"style\": " << static_cast<int>(style) << ",\n"
         << "  \"hotkeyMods\": " << hotkeyMods << ",\n"
         << "  \"hotkeyVk\": " << hotkeyVk << ",\n"
         << "  \"autoHideMaximized\": " << (autoHideMaximized ? "true" : "false") << ",\n"
         << "  \"hideWhenIdle\": " << (hideWhenIdle ? "true" : "false") << ",\n"
         << "  \"oledPixelShift\": " << (oledPixelShift ? "true" : "false") << ",\n"
         << "  \"startWithWindows\": " << (startWithWindows ? "true" : "false") << ",\n"
         << "  \"monitorIndex\": " << monitorIndex << "\n"
         << "}\n";
}

void AppConfig::ApplyStartupRegistry() const {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                      0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
        if (startWithWindows) {
            wchar_t path[MAX_PATH]{};
            GetModuleFileNameW(nullptr, path, MAX_PATH);
            std::wstring quoted = std::wstring(L"\"") + path + L"\"";
            RegSetValueExW(hKey, L"AuraBar", 0, REG_SZ,
                           reinterpret_cast<const BYTE*>(quoted.c_str()),
                           static_cast<DWORD>((quoted.size() + 1) * sizeof(wchar_t)));
        } else {
            RegDeleteValueW(hKey, L"AuraBar");
        }
        RegCloseKey(hKey);
    }
}

std::wstring AppConfig::FormatHotkey(UINT mods, UINT vk) {
    std::wstring res;
    if (mods & MOD_CONTROL) res += L"Ctrl + ";
    if (mods & MOD_ALT)     res += L"Alt + ";
    if (mods & MOD_SHIFT)   res += L"Shift + ";
    if (mods & MOD_WIN)     res += L"Win + ";

    UINT scan = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    wchar_t keyName[64]{};
    if (GetKeyNameTextW(static_cast<LONG>(scan << 16), keyName, 64) > 0) {
        res += keyName;
    } else if (vk >= 'A' && vk <= 'Z') {
        res += static_cast<wchar_t>(vk);
    } else {
        res += L"Key(" + std::to_wstring(vk) + L")";
    }
    return res;
}
