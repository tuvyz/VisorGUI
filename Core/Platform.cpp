#include <VisorGUI/Core/Platform.h>
#include <fstream>
#include <iostream>
#include <iterator>
#include <filesystem>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

// Папка ресурсов библиотеки задаётся CMake
#ifndef VGUI_RESOURCE_DIR
#define VGUI_RESOURCE_DIR "Resources"
#endif


namespace vgui {


namespace {

detail::DefaultCursorState defaultCursorState;

// Крючки по умолчанию: ресурсы - файлами, мышь и курсор - через SDL, лог - в std::cerr
Platform makeDefaultPlatform() {
    Platform defaults;

    defaults.loadResource = [](const std::wstring &resourceName) {
        // Свои ресурсы библиотеки (шрифт и картинки виджетов) лежат в её папке Resources, остальное - путь к файлу
        static const std::map<std::wstring, std::wstring> libraryResources = {
            {L"IDR_BasicFont", L"Fonts/Covid19.ttf"},
            {L"IDR_Up", L"Images/Up.png"},
            {L"IDR_Down", L"Images/Down.png"},
            {L"IDR_CloseButton", L"Images/CloseButton.png"},
            {L"IDR_CheckBoxOn", L"Images/CheckBoxOn.png"},
            {L"IDR_CheckBoxOff", L"Images/CheckBoxOff.png"},
            {L"IDR_CircleSlider", L"Images/CircleSlider.png"},
        };
        std::filesystem::path path(resourceName);
        auto libraryResource = libraryResources.find(resourceName);
        if (libraryResource != libraryResources.end()) {
            std::filesystem::path resourceDirectory = platform().resourceDirectory.empty() ? std::filesystem::u8path(VGUI_RESOURCE_DIR)
                                                                                           : std::filesystem::path(platform().resourceDirectory);
            path = resourceDirectory / libraryResource->second;
        }

        std::ifstream file(path, std::ios::binary);
        std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        if (bytes.empty()) {
            std::u8string name = path.u8string();
            platform().log("Не загрузился ресурс " + std::string(name.begin(), name.end()));
        }
        return bytes;
    };

    defaults.cursorPosition = []() {
        glm::ivec2 cursorPos;
        SDL_GetMouseState(&cursorPos.x, &cursorPos.y);
        return cursorPos;
    };

    defaults.requestCursor = [](SDL_SystemCursor cursor) {
        defaultCursorState.requested = cursor;
        defaultCursorState.wasRequested = true;
    };

    defaults.applyCursor = []() {
        // Если никто не запрашивал курсор, то ставится стандартный (если он уже не стоит)
        if (!defaultCursorState.wasRequested && defaultCursorState.current != SDL_SYSTEM_CURSOR_ARROW)
            defaultCursorState.requested = SDL_SYSTEM_CURSOR_ARROW;

        if (defaultCursorState.requested != defaultCursorState.current) {
            if (defaultCursorState.cursors.find(defaultCursorState.requested) == defaultCursorState.cursors.end())
                defaultCursorState.cursors[defaultCursorState.requested] = SDL_CreateSystemCursor(defaultCursorState.requested);
            SDL_SetCursor(defaultCursorState.cursors[defaultCursorState.requested]);
            defaultCursorState.current = defaultCursorState.requested;
        }

        defaultCursorState.wasRequested = false;
    };

    defaults.log = [](const std::string &message) {
        std::cerr << "VisorGUI: " << message << std::endl;
    };

    return defaults;
}


#ifdef _WIN32
// Сообщение Windows до разбора в SDL. Выбранное в журнале буфера обмена приходит подставным Ctrl+V без кода клавиши, и SDL до 2.30.3 его
// выбрасывает: нажатие V добавляется в очередь событий само
void SDLCALL onWindowsMessage(void *, void *, unsigned int message, Uint64 wParam, Sint64 lParam) {
    bool hasScanCode = ((lParam >> 16) & 0xFF) != 0;
    if (message != WM_KEYDOWN || wParam != 'V' || hasScanCode || (GetKeyState(VK_CONTROL) & 0x8000) == 0)
        return;

    SDL_Event event = {};
    event.type = SDL_KEYDOWN;
    event.key.windowID = SDL_GetWindowID(SDL_GetKeyboardFocus());
    event.key.state = SDL_PRESSED;
    event.key.keysym.scancode = SDL_SCANCODE_V;
    event.key.keysym.sym = SDLK_v;
    event.key.keysym.mod = KMOD_LCTRL;
    SDL_PushEvent(&event);
    event.type = SDL_KEYUP;
    event.key.state = SDL_RELEASED;
    SDL_PushEvent(&event);
}
#endif

} // namespace


namespace detail {

// Вставка из журнала буфера обмена Windows (Win+V) для старых SDL; зовёт GuiEngine, повторный вызов ничего не делает
void installClipboardHistoryPaste() {
#ifdef _WIN32
    static bool isInstalled = false;
    if (isInstalled)
        return;
    isInstalled = true;
    // С 2.30.3 SDL разбирает такие нажатия сама: вставилось бы дважды
    SDL_version version;
    SDL_GetVersion(&version);
    if (SDL_VERSIONNUM(version.major, version.minor, version.patch) < SDL_VERSIONNUM(2, 30, 3))
        SDL_SetWindowsMessageHook(onWindowsMessage, nullptr);
#endif
}

} // namespace detail


// Крючки библиотеки: одни на всю программу
Platform &platform() {
    static Platform currentPlatform = makeDefaultPlatform();
    return currentPlatform;
}


} // namespace vgui
