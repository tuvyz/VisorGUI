#ifndef LINEEDIT_H
#define LINEEDIT_H

#include <VisorGUI/Widgets/abstractwidget.h>
#include <VisorGUI/Widgets/popupmenu.h>
#include <VisorGUI/Tools/textvalidator.h>
#include <codecvt>
#include <locale>
#include <algorithm>
#include <cwctype>
#include <VisorGUI/Core/Core.h>


namespace vgui {

class LineEdit : public AbstractWidget
{
public:
    LineEdit(MySize<double> standardWidgetSize,
             glm::dvec2 standardWidgetPos,
             SimplePair<SIZE_POLICY> sizePolicy = {FIXED_SIZE, FIXED_SIZE},
             SimplePair<POSITIONING_POLICY> positioningPolicy = {ABSOLUTE_WINDOW_POSITION, ABSOLUTE_WINDOW_POSITION},
             glm::dvec2 nullOffset = glm::dvec2(0, 0),
             std::wstring text = std::wstring());

    // Сигналы
    class TextChanged_Event : public Event {
    public:
        TextChanged_Event(void* sender, const std::wstring& newText) : Event(sender), text(newText) {}
        std::wstring text;
    };

    // Подписи пунктов контекстного меню по порядку ContextAction (программа может заменить, например на другом языке)
    static std::vector<std::wstring> contextMenuTexts;

    // Обработка пользовательского ввода
    virtual bool handleEvent(const SDL_Event& event) override;

    // Установка валидатора для текста
    void setValidator(TextValidator*);

    // Установка текста (в поле с фокусом - шагом отмены, без фокуса история отмены сбрасывается)
    void setText(std::wstring text) override;

    // Очистить поле ввода
    void clear() {setText(L"");}

    // Получить текст
    std::wstring text() {return contextText;}

    // Обновление параметров виджета
    virtual void updateParamsAfterScale() override;

    // Создание текстуры
    void updateTexture() override;

    // Заблокировать/разблокировать поле ввода

protected:

    // Действия контекстного меню
    enum class ContextAction {Undo, Redo, Cut, Copy, Paste, Delete, SelectAll};

    // Вид правки: подряд идущий ввод, стирание символов и смены текста программой (колесо, протяжка) сливаются в один шаг отмены
    enum class EditKind {None, Typing, Erasing, Replace, Other};

    // Состояние поля для отмены: текст, каретка и начало выделения
    struct EditState {
        std::wstring text;
        int caretSymbolNum = 0;
        int selectionAnchor = 0;
    };

    // Вставка текста на место выделения или у каретки (переносы строк и табуляции - пробелами)
    void addToText(std::wstring addedText, EditKind kind = EditKind::Other);

    // Удаление выделенного, а без выделения - символа или слова (isWholeWord) слева от каретки (isFromLeft) или справа
    void eraceSymbolFromText(bool isFromLeft, bool isWholeWord = false);

    // Замена текста правкой пользователя: запоминается для отмены, каретка встаёт на newCaret, выделение снимается
    void applyEdit(std::wstring newText, int newCaret, EditKind kind);

    // Запоминание текущего состояния шагом отмены (отменённое для возврата сбрасывается)
    void rememberForUndo();

    // Отмена последней правки, isRedo - возврат отменённого
    void stepHistory(bool isRedo);

    // Выделение всего текста
    void selectAll();

    // Копирование выделенного в буфер обмена
    void copySelection();

    // Вырезание выделенного в буфер обмена
    void cutSelection();

    // Вставка из буфера обмена
    void pasteClipboard();

    // Контекстное меню у курсора: только доступные сейчас действия
    void showContextMenu();

    // Выбран пункт контекстного меню
    void contextMenuItemSelected_Slot(const PopupMenu::ItemSelected_Event &event);

    // Буква горячей клавиши: по раскладке, а в нелатинской раскладке (кириллица) - по положению клавиши
    static bool isShortcutLetter(const SDL_Keysym &keysym, char letter);

    // Сброс фокуса
    void resetFocus() override;

    // Активация фокуса
    void setFocus() override;

    // Номер символа под курсором мыши, 0..длина текста (isCaretPos - ближайшая к курсору позиция каретки между символами)
    int getSymbolNumByClick(bool isCaretPos = true);

    // Класс символа для слов: 0 - пробел, 1 - буква, цифра или _ (точка и запятая между цифрами тоже: 12.5 - одно слово), 2 - прочие знаки
    int symbolClass(int symbolNum);

    // Слово (подряд символы одного класса) с символом symbolNum: начало и конец (конец не входит)
    std::pair<int, int> wordRange(int symbolNum);

    // Куда прыгает каретка с Ctrl: влево - к началу слова, вправо - к началу следующего слова
    int wordJumpPos(int from, bool isToLeft);


    TextValidator* validator;


    // Цвета текста и фона
    Pixel backgroundColor = theme().inputBackground;
    glm::ivec3 textColor = theme().inputText;

    // Смещение текста в рабочей области
    int textOffset;
    int standardTextOffset = 3;

    // Для каретки
    int caretSymbolNum = 0; // Позиция каретки в символах, 0..длина текста
    int caretColor = 255; // Оттенок каретки
    glm::ivec2 caretAbsWidgetPos; // Первая позиция каретки в текстуре
    int caretTextureHeight; // Высота каретки на текстуре
    detail::Timer caretVisibleTimer;
    bool isCaretVisible = false;
    std::vector<int> glyphWidths; // Массив с шириной каждого символа
    std::vector<int> glyphOffsets; // Массив со смещением каждого символа
    void setCaretNum(int newNum, bool isExtendSelection = false); // Каретка в границах текста; isExtendSelection - выделение тянется до неё, иначе снимается
    void calcGlyphOffset(); // Определение смещения глифов
    int glyphPosX(int symbolNum); // Смещение в пикселях от начала текста до позиции каретки symbolNum


    // Для выделяемой области
    int selectionAnchor = 0; // Начало выделения в позициях каретки: выделено от него до каретки
    bool isSelectMode = false; // Идёт выделение протяжкой мыши
    bool isWordSelectMode = false; // Протяжка после двойного клика: выделение растёт целыми словами
    std::pair<int, int> wordSelectRange = {0, 0}; // Слово двойного клика, от которого растёт выделение
    int selectionStart() {return std::clamp((std::min)(selectionAnchor, caretSymbolNum), 0, int(contextText.size()));} // Начало выделения
    int selectionEnd() {return std::clamp((std::max)(selectionAnchor, caretSymbolNum), 0, int(contextText.size()));} // Конец выделения (не входит)
    bool hasSelection() {return selectionStart() != selectionEnd();} // Есть ли выделение


    // Для отмены
    std::vector<EditState> undoStates; // Шаги отмены, последний - самый свежий
    std::vector<EditState> redoStates; // Отменённые шаги для возврата
    EditKind lastEditKind = EditKind::None; // Вид последней правки
    int lastEditCaret = -1; // Каретка после последней правки: ввод с другого места - новый шаг отмены


    // Действия пунктов открытого контекстного меню по порядку
    std::vector<ContextAction> contextMenuActions;
};



} // namespace vgui

#endif // LINEEDIT_H
