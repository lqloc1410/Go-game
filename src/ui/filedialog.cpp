#include "ui/filedialog.hpp"
#include <filesystem>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commdlg.h>

namespace {
std::optional<std::string> runDialog(void* owner, bool save, const std::string& initialDir, const std::string& defaultName) {
    // AI-assisted: see AI174
    try {
        std::error_code ec;
        const std::wstring dir = std::filesystem::absolute(initialDir, ec).wstring();
        std::wstring buffer = std::filesystem::path(defaultName).wstring();
        buffer.resize(4096);                                  // the dialog writes the chosen path into this buffer

        OPENFILENAMEW ofn = {};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = static_cast<HWND>(owner);
        ofn.lpstrFilter = L"Go games (*.sgf)\0*.sgf\0All files (*.*)\0*.*\0";
        ofn.nFilterIndex = 1;
        ofn.lpstrFile = buffer.data();
        ofn.nMaxFile = static_cast<DWORD>(buffer.size());
        ofn.lpstrInitialDir = dir.c_str();
        ofn.lpstrTitle = save ? L"Save game" : L"Open saved game";
        ofn.lpstrDefExt = L"sgf";
        // NOCHANGEDIR matters: without it the dialog changes the working directory and "assets/..." stops loading
        ofn.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR
                  | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);

        const BOOL ok = save ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn);
        if (!ok) return std::nullopt;                         // the player cancelled
        return std::filesystem::path(buffer.c_str()).string();
    } catch (...) {
        return std::nullopt;
    }
}
}

bool fileDialogAvailable() { return true; }
std::optional<std::string> pickOpenFile(void* owner, const std::string& dir) { return runDialog(owner, false, dir, ""); }
std::optional<std::string> pickSaveFile(void* owner, const std::string& dir, const std::string& name) { return runDialog(owner, true, dir, name); }

#else
bool fileDialogAvailable() { return false; }
std::optional<std::string> pickOpenFile(void*, const std::string&) { return std::nullopt; }
std::optional<std::string> pickSaveFile(void*, const std::string&, const std::string&) { return std::nullopt; }
#endif