#include <VisorGUI/Tools/filedialog.h>
#include <filesystem>
#include <algorithm>
#include <iterator>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#endif


namespace vgui {


#ifdef _WIN32
// Диалог Windows: папка и имя файла по умолчанию из defaultPath, фильтры подряд через нуль с двойным нулём в конце; isMultiple - выбор
// нескольких файлов (ответ Windows - «папка, нуль, имена через нуль, двойной нуль», а при одном файле - его полный путь); пусто - не выбран
static std::vector<std::wstring> runFileDialog(bool isSave, bool isMultiple, const std::wstring& title, const std::wstring& defaultPath,
                                               const std::vector<std::wstring>& filters) {
    std::vector<wchar_t> fileName(isMultiple ? 65536 : MAX_PATH, L'\0');
    std::wstring initialDir;
    if (!defaultPath.empty()) {
        std::filesystem::path path(defaultPath);
        std::error_code errorCode;
        if (std::filesystem::is_directory(path, errorCode)) {
            initialDir = path.wstring();
        } else {
            initialDir = path.parent_path().wstring();
            wcsncpy_s(fileName.data(), fileName.size(), path.filename().wstring().c_str(), _TRUNCATE);
        }
        std::replace(initialDir.begin(), initialDir.end(), L'/', L'\\');
    }

    std::wstring filterText;
    for (const std::wstring& filter : filters)
        filterText += filter + L'\0';
    filterText += L'\0';

    OPENFILENAMEW dialog;
    ZeroMemory(&dialog, sizeof(dialog));
    dialog.lStructSize = sizeof(dialog);
    dialog.lpstrFile = fileName.data();
    dialog.nMaxFile = DWORD(fileName.size());
    dialog.lpstrFilter = filterText.c_str();
    dialog.nFilterIndex = 1;
    dialog.lpstrInitialDir = initialDir.empty() ? NULL : initialDir.c_str();
    dialog.lpstrTitle = title.c_str();
    dialog.Flags = isSave ? OFN_PATHMUSTEXIST : OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;
    if (isMultiple)
        dialog.Flags |= OFN_ALLOWMULTISELECT | OFN_EXPLORER;
    BOOL isChosen = isSave ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog);
    std::vector<std::wstring> paths;
    if (!isChosen)
        return paths;

    std::wstring first(fileName.data());
    const wchar_t* name = fileName.data() + first.size() + 1;
    if (!isMultiple || *name == L'\0') {
        paths.push_back(first);
        return paths;
    }
    for (; *name != L'\0'; name += wcslen(name) + 1)
        paths.push_back((std::filesystem::path(first) / name).wstring());
    return paths;
}
#endif


// Диалог открытия: defaultPath - папка или файл, который будет выбран сразу; filters - пары «подпись, маска»; пусто - не выбран
std::wstring FileDialog::openFileName(const std::wstring& title, const std::wstring& defaultPath, const std::vector<std::wstring>& filters) {
#ifdef _WIN32
    std::vector<std::wstring> paths = runFileDialog(false, false, title, defaultPath, filters);
    return paths.empty() ? std::wstring() : paths.front();
#else
    return std::wstring();
#endif
}

// Диалог открытия нескольких файлов (Ctrl и Shift в списке): полные пути выбранных; пусто - не выбраны
std::vector<std::wstring> FileDialog::openFileNames(const std::wstring& title, const std::wstring& defaultPath, const std::vector<std::wstring>& filters) {
#ifdef _WIN32
    return runFileDialog(false, true, title, defaultPath, filters);
#else
    return std::vector<std::wstring>();
#endif
}

// Диалог сохранения: существующий файл перезаписывается молча, без подтверждения
std::wstring FileDialog::saveFileName(const std::wstring& title, const std::wstring& defaultPath, const std::vector<std::wstring>& filters) {
#ifdef _WIN32
    std::vector<std::wstring> paths = runFileDialog(true, false, title, defaultPath, filters);
    return paths.empty() ? std::wstring() : paths.front();
#else
    return std::wstring();
#endif
}


} // namespace vgui
