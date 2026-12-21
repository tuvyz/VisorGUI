#include <VisorGUI/Widgets/lineedit.h>


namespace vgui {


// Подписи пунктов контекстного меню по порядку ContextAction (программа может заменить, например на другом языке)
std::vector<std::wstring> LineEdit::contextMenuTexts = {L"Отменить", L"Вернуть", L"Вырезать", L"Копировать",
                                                        L"Вставить", L"Удалить", L"Выделить всё"};




LineEdit::LineEdit(MySize<double> standardWidgetSize,
                   glm::dvec2 standardWidgetPos,
                   SimplePair<SIZE_POLICY> sizePolicy,
                   SimplePair<POSITIONING_POLICY> positioningPolicy,
                   glm::dvec2 nullOffset,
                   std::wstring text) {

    cursorType = SDL_SYSTEM_CURSOR_IBEAM;
    validator = &TEXT_Validator;

    initWidget(standardWidgetSize, standardWidgetPos, sizePolicy, positioningPolicy, nullOffset, text);
}




// Установка валидатора для текста
void LineEdit::setValidator(TextValidator* textValidator) {
    validator = textValidator;
    contextText = validator->validate(contextText);
}




// Установка текста (в поле с фокусом - шагом отмены, без фокуса история отмены сбрасывается)
void LineEdit::setText(std::wstring text) {
    std::wstring newText = validator->validate(text);
    bool isFocusedNow = guiContext != nullptr && isFocused();

    if (newText != contextText) {
        if (isFocusedNow) {
            if (lastEditKind != EditKind::Replace)
                rememberForUndo();
            else
                redoStates.clear();
            lastEditKind = EditKind::Replace;
        } else {
            undoStates.clear();
            redoStates.clear();
            lastEditKind = EditKind::None;
        }
    }

    // В поле с фокусом каретка с конца текста остаётся в конце, выделение снимается
    bool isCaretAtEnd = isFocusedNow && caretSymbolNum >= int(contextText.size());
    contextText = newText;
    caretSymbolNum = isCaretAtEnd ? int(contextText.size()) : (std::min)(caretSymbolNum, int(contextText.size()));
    selectionAnchor = caretSymbolNum;

    if (texture.isInitialized())
        update();
}









// Обработка пользовательского ввода
bool LineEdit::handleEvent(const SDL_Event& event) {

    if (!isVisible)
        return false;

    // Проверка на нахождения курсора в виджете если нет фокуса
    bool isCursorInWidget = cursorInWidget();
    if (isBlocked)
        return false;
    if (!isFocused()) {
        if (!isCursorInWidget) {
            return false;
        }
    }


    // Отправка события в дочерние виджеты
    for (auto child : children) {
        if (child->handleEvent(event))
            return true;
    }


    bool isEventProcessed = true;


    // Обработка событий
    switch (event.type) {


    case SDL_MOUSEBUTTONDOWN: {  // Клик

        if (event.button.button == SDL_BUTTON_LEFT || event.button.button == SDL_BUTTON_RIGHT) {
            if (isFocused()) {
                // Сброс фокуса при щелчке не на виджите
                if (!isCursorInWidget) {
                    resetFocus();
                    isEventProcessed = false;
                    break;
                }
            }
        }

        if (event.button.button == SDL_BUTTON_LEFT) {

            // Shift с кликом по полю с фокусом тянет выделение от каретки до клика
            bool isShiftClick = isFocused() && (SDL_GetModState() & KMOD_SHIFT);

            // Активация фокуса
            if (!isFocused()) {
                setFocus();
            }

            isWordSelectMode = false;
            if (event.button.clicks >= 3) {
                // Тройной клик - весь текст
                selectAll();
                isSelectMode = false;
            } else if (event.button.clicks == 2) {
                // Двойной клик - слово, протяжка дальше выделяет целыми словами
                wordSelectRange = wordRange(getSymbolNumByClick(false));
                selectionAnchor = wordSelectRange.first;
                setCaretNum(wordSelectRange.second, true);
                isWordSelectMode = true;
                isSelectMode = true;
            } else {
                // Перемещение каретки по клику курсора и включение режима выделения текста
                setCaretNum(getSymbolNumByClick(), isShiftClick);
                isSelectMode = true;
            }

            updateLater();
            isEventProcessed = true;
        }

        if (event.button.button == SDL_BUTTON_RIGHT) {
            if (!isFocused()) {
                setFocus();
            }

            // Клик мимо выделения переносит туда каретку, по выделению - оставляет его для меню
            int clickedSymbol = getSymbolNumByClick();
            if (!hasSelection() || clickedSymbol < selectionStart() || clickedSymbol > selectionEnd())
                setCaretNum(clickedSymbol);
            updateLater();

            showContextMenu();
            isEventProcessed = true;
        }

        break;
    }


    case SDL_MOUSEBUTTONUP: { // Отпускание клика
        if (event.button.button == SDL_BUTTON_LEFT) {
            // Выключение режима выделения текста
            isSelectMode = false;
            isWordSelectMode = false;
            isEventProcessed = true;
        }

        break;
    }



    case SDL_MOUSEMOTION: { // Перемещение мыши

        // Кнопку отпустили там, откуда отпускание сюда не дошло - выделение протяжкой заканчивается
        if (isSelectMode && (event.motion.state & SDL_BUTTON_LMASK) == 0) {
            isSelectMode = false;
            isWordSelectMode = false;
        }

        if (isSelectMode) {
            // Перемещение выделяемой области текста: после двойного клика - целыми словами в обе стороны от первого слова
            if (isWordSelectMode) {
                std::pair<int, int> word = wordRange(getSymbolNumByClick(false));
                if (word.first < wordSelectRange.first) {
                    selectionAnchor = wordSelectRange.second;
                    setCaretNum(word.first, true);
                } else {
                    selectionAnchor = wordSelectRange.first;
                    setCaretNum((std::max)(word.second, wordSelectRange.second), true);
                }
            } else {
                setCaretNum(getSymbolNumByClick(), true);
            }
            updateLater();
            isEventProcessed = true;
        }

        break;
    }



    case SDL_KEYDOWN: { // Нажатие клавиш

        // Клавиши достаются только полю с фокусом, поле под курсором их не забирает
        if (!isFocused()) {
            isEventProcessed = false;
            break;
        }

        // AltGr приходит как Ctrl+Alt и печатает символы, горячей клавишей он не считается
        Uint16 modifiers = event.key.keysym.mod;
        bool isControl = (modifiers & KMOD_CTRL) && !(modifiers & KMOD_ALT);
        bool isShift = modifiers & KMOD_SHIFT;


        // Горячие клавиши с буквами
        if (isControl) {
            if (isShortcutLetter(event.key.keysym, 'a')) { // Выделение всего текста
                selectAll();
                break;
            }
            if (isShortcutLetter(event.key.keysym, 'c')) { // Копирование текста в буфер обмена
                copySelection();
                break;
            }
            if (isShortcutLetter(event.key.keysym, 'x')) { // Вырезание текста в буфер обмена
                cutSelection();
                break;
            }
            if (isShortcutLetter(event.key.keysym, 'v')) { // Вставка текста из буфера обмена
                pasteClipboard();
                break;
            }
            if (isShortcutLetter(event.key.keysym, 'z')) { // Отмена, с Shift - возврат
                stepHistory(isShift);
                break;
            }
            if (isShortcutLetter(event.key.keysym, 'y')) { // Возврат отменённого
                stepHistory(true);
                break;
            }
        }


        switch (event.key.keysym.sym) {



        case SDLK_INSERT: { // Ctrl+Insert - копирование, Shift+Insert - вставка
            if (isControl)
                copySelection();
            else if (isShift)
                pasteClipboard();
            break;
        }



        case SDLK_ESCAPE:
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
        { // Снятие фокуса
            resetFocus();
            isEventProcessed = false;
            break;
        }


        case SDLK_LEFT:
        case SDLK_RIGHT: { // Перемещение каретки: с Ctrl - по словам, с Shift - с выделением
            bool isToLeft = event.key.keysym.sym == SDLK_LEFT;
            int newCaret;
            if (hasSelection() && !isShift && !isControl)
                newCaret = isToLeft ? selectionStart() : selectionEnd(); // Стрелка без Shift снимает выделение, встав с его края
            else if (isControl)
                newCaret = wordJumpPos(caretSymbolNum, isToLeft);
            else
                newCaret = caretSymbolNum + (isToLeft ? -1 : 1);
            setCaretNum(newCaret, isShift);
            updateLater();
            break;
        }


        case SDLK_HOME:
        case SDLK_END: { // Каретка в начало или конец текста, с Shift - с выделением
            setCaretNum(event.key.keysym.sym == SDLK_HOME ? 0 : int(contextText.size()), isShift);
            updateLater();
            break;
        }


        case SDLK_BACKSPACE: { // Удаление текста слева, с Ctrl - слова
            eraceSymbolFromText(true, isControl);
            break;
        }


        case SDLK_DELETE: { // Удаление текста справа, с Ctrl - слова, Shift+Delete - вырезание
            if (isShift && !isControl)
                cutSelection();
            else
                eraceSymbolFromText(false, isControl);
            break;
        }


        default:
            break;
        }

        break;
    }



    case SDL_TEXTINPUT: // Ввод текста
        if (isFocused()) {
            std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>> converter;
            addToText(converter.from_bytes(event.text.text), EditKind::Typing);
            isEventProcessed = true;
        } else
            isEventProcessed = false;
        break;
    }

    if (isFocused())
        isEventProcessed = true;

    return isEventProcessed;
}






// Буква горячей клавиши: по раскладке, а в нелатинской раскладке (кириллица) - по положению клавиши
bool LineEdit::isShortcutLetter(const SDL_Keysym &keysym, char letter) {
    if (keysym.sym == SDL_Keycode(letter))
        return true;
    return keysym.sym > 127 && keysym.scancode == SDL_Scancode(SDL_SCANCODE_A + (letter - 'a'));
}






// Номер символа под курсором мыши, 0..длина текста (isCaretPos - ближайшая к курсору позиция каретки между символами)
int LineEdit::getSymbolNumByClick(bool isCaretPos) {

    glm::ivec2 mousePos = guiContext->cursorPosition();

    // Курсор в пикселях от начала текста
    double textPosX = mousePos.x - widgetPos.x - offsetWorkArea.x - textOffset - scrollOffset.x;

    // Каретка встаёт с той стороны символа, к которой клик ближе
    for (int i = 0; i < int(glyphOffsets.size()); ++i) {
        double symbolBorder = glyphOffsets[i] + (isCaretPos ? glyphWidths[i] / 2.0 : glyphWidths[i]);
        if (textPosX < symbolBorder)
            return i;
    }

    return int(glyphOffsets.size());
}






// Класс символа для слов: 0 - пробел, 1 - буква, цифра или _ (точка и запятая между цифрами тоже: 12.5 - одно слово), 2 - прочие знаки
int LineEdit::symbolClass(int symbolNum) {
    wchar_t symbol = contextText[symbolNum];
    if (std::iswspace(symbol))
        return 0;

    // Не латиница считается буквой: в стандартной локали iswalnum кириллицу не знает
    if (std::iswalnum(symbol) || symbol == L'_' || symbol > 127)
        return 1;

    bool isBetweenDigits = symbolNum > 0 && symbolNum + 1 < int(contextText.size()) &&
                           std::iswdigit(contextText[symbolNum - 1]) && std::iswdigit(contextText[symbolNum + 1]);
    if ((symbol == L'.' || symbol == L',') && isBetweenDigits)
        return 1;

    return 2;
}




// Слово (подряд символы одного класса) с символом symbolNum: начало и конец (конец не входит)
std::pair<int, int> LineEdit::wordRange(int symbolNum) {
    int textSize = contextText.size();
    if (textSize == 0)
        return {0, 0};

    symbolNum = std::clamp(symbolNum, 0, textSize - 1);
    int wordClass = symbolClass(symbolNum);

    int start = symbolNum;
    while (start > 0 && symbolClass(start - 1) == wordClass)
        --start;

    int end = symbolNum + 1;
    while (end < textSize && symbolClass(end) == wordClass)
        ++end;

    return {start, end};
}




// Куда прыгает каретка с Ctrl: влево - к началу слова, вправо - к началу следующего слова
int LineEdit::wordJumpPos(int from, bool isToLeft) {
    int textSize = contextText.size();
    int pos = std::clamp(from, 0, textSize);

    if (isToLeft) {
        while (pos > 0 && symbolClass(pos - 1) == 0)
            --pos;
        if (pos > 0)
            pos = wordRange(pos - 1).first;
    } else {
        if (pos < textSize && symbolClass(pos) != 0)
            pos = wordRange(pos).second;
        while (pos < textSize && symbolClass(pos) == 0)
            ++pos;
    }

    return pos;
}







// Выделение всего текста
void LineEdit::selectAll() {
    selectionAnchor = 0;
    setCaretNum(int(contextText.size()), true);
    updateLater();
}




// Копирование выделенного в буфер обмена
void LineEdit::copySelection() {
    if (!hasSelection())
        return;

    std::wstring selectedText = contextText.substr(selectionStart(), selectionEnd() - selectionStart());

    std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>> converter;
    std::string clipboardText = converter.to_bytes(selectedText);
    SDL_SetClipboardText(clipboardText.c_str());
}




// Вырезание выделенного в буфер обмена
void LineEdit::cutSelection() {
    if (!hasSelection())
        return;

    copySelection();
    eraceSymbolFromText(true);
}




// Вставка из буфера обмена
void LineEdit::pasteClipboard() {
    char* clipboardText = SDL_GetClipboardText();
    if (clipboardText) {
        std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>> converter;
        addToText(converter.from_bytes(clipboardText));
        SDL_free(clipboardText);
    }
}







// Контекстное меню у курсора: только доступные сейчас действия
void LineEdit::showContextMenu() {
    // Ширина меню в стандартных пикселях
    int menuWidth = 170;

    contextMenuActions.clear();
    if (!undoStates.empty())
        contextMenuActions.push_back(ContextAction::Undo);
    if (!redoStates.empty())
        contextMenuActions.push_back(ContextAction::Redo);
    if (hasSelection()) {
        contextMenuActions.push_back(ContextAction::Cut);
        contextMenuActions.push_back(ContextAction::Copy);
    }
    if (SDL_HasClipboardText())
        contextMenuActions.push_back(ContextAction::Paste);
    if (hasSelection())
        contextMenuActions.push_back(ContextAction::Delete);
    if (selectionEnd() - selectionStart() < int(contextText.size()))
        contextMenuActions.push_back(ContextAction::SelectAll);

    if (contextMenuActions.empty())
        return;

    std::vector<std::wstring> items;
    for (ContextAction action : contextMenuActions)
        items.push_back(contextMenuTexts[int(action)]);

    glm::vec2 standardCursor = glm::vec2(guiContext->cursorPosition()) / float(guiContext->windowScaleFactor());
    PopupMenu *menu = new PopupMenu(standardCursor, items, menuWidth);
    SUBSCRIBE_TO_EVENT(menu, PopupMenu::ItemSelected_Event, this, &LineEdit::contextMenuItemSelected_Slot);
    guiContext->showPopup(menu);
}




// Выбран пункт контекстного меню
void LineEdit::contextMenuItemSelected_Slot(const PopupMenu::ItemSelected_Event &event) {
    if (event.index < 0 || event.index >= int(contextMenuActions.size()))
        return;

    switch (contextMenuActions[event.index]) {
    case ContextAction::Undo:
        stepHistory(false);
        break;
    case ContextAction::Redo:
        stepHistory(true);
        break;
    case ContextAction::Cut:
        cutSelection();
        break;
    case ContextAction::Copy:
        copySelection();
        break;
    case ContextAction::Paste:
        pasteClipboard();
        break;
    case ContextAction::Delete:
        eraceSymbolFromText(true);
        break;
    case ContextAction::SelectAll:
        selectAll();
        break;
    }
}







// Сброс фокуса
void LineEdit::resetFocus()
{
    guiContext->resetFocus();
    isAnimationEnabled = false;
    isSelectMode = false;
    isWordSelectMode = false;
    setCaretNum(0);
    updateLater();
}




// Активация фокуса
void LineEdit::setFocus() {
    guiContext->setFocus(this);
    isAnimationEnabled = true;
    lastEditKind = EditKind::None;
}






// Вставка текста на место выделения или у каретки (переносы строк и табуляции - пробелами)
void LineEdit::addToText(std::wstring addedText, EditKind kind) {

    // Поле однострочное: перенос в конце вставки отбрасывается, внутри - пробел, прочие управляющие символы выкидываются
    while (!addedText.empty() && (addedText.back() == L'\n' || addedText.back() == L'\r'))
        addedText.pop_back();
    std::wstring cleanText;
    for (int i = 0; i < int(addedText.size()); ++i) {
        wchar_t symbol = addedText[i];
        if (symbol == L'\r' && i + 1 < int(addedText.size()) && addedText[i + 1] == L'\n')
            continue;
        if (symbol == L'\n' || symbol == L'\r' || symbol == L'\t')
            cleanText.push_back(L' ');
        else if (symbol >= 32 && symbol != 127)
            cleanText.push_back(symbol);
    }
    if (cleanText.empty())
        return;

    int start = selectionStart();
    int end = selectionEnd();
    std::wstring newText = contextText.substr(0, start) + cleanText + contextText.substr(end);
    int unvalidatedSize = newText.size();

    // Валидация текста: вставку валидатор выкинул целиком - правка отвергается, выделение остаётся
    newText = validator->validate(newText);
    if (newText == validator->validate(contextText.substr(0, start) + contextText.substr(end)))
        return;

    // Каретка за вставленным, за вычетом выкинутого валидатором
    int newCaret = start + int(cleanText.size()) - (unvalidatedSize - int(newText.size()));
    applyEdit(newText, std::clamp(newCaret, 0, int(newText.size())), kind);
}







// Удаление выделенного, а без выделения - символа или слова (isWholeWord) слева от каретки (isFromLeft) или справа
void LineEdit::eraceSymbolFromText(bool isFromLeft, bool isWholeWord) {
    int start = selectionStart();
    int end = selectionEnd();
    EditKind kind = EditKind::Other;

    if (start == end) {
        if (isFromLeft)
            start = isWholeWord ? wordJumpPos(caretSymbolNum, true) : caretSymbolNum - 1;
        else
            end = isWholeWord ? wordJumpPos(caretSymbolNum, false) : caretSymbolNum + 1;
        start = (std::max)(start, 0);
        end = (std::min)(end, int(contextText.size()));
        if (start >= end)
            return;
        if (!isWholeWord)
            kind = EditKind::Erasing;
    }

    std::wstring newText = validator->validate(contextText.substr(0, start) + contextText.substr(end));
    applyEdit(newText, (std::min)(start, int(newText.size())), kind);
}







// Замена текста правкой пользователя: запоминается для отмены, каретка встаёт на newCaret, выделение снимается
void LineEdit::applyEdit(std::wstring newText, int newCaret, EditKind kind) {
    if (newText == contextText)
        return;

    // Ввод или стирание символов подряд с того же места дописывают прежний шаг отмены
    bool isContinuation = kind != EditKind::Other && kind == lastEditKind && caretSymbolNum == lastEditCaret && !hasSelection();
    if (!isContinuation)
        rememberForUndo();
    else
        redoStates.clear();

    contextText = newText;

    // Пересчёт смещения глифов
    calcGlyphOffset();

    // Установка каретки в новое положение
    setCaretNum(newCaret);
    lastEditKind = kind;
    lastEditCaret = caretSymbolNum;

    updateLater();
    em.emitEvent(TextChanged_Event(this, contextText));
}




// Запоминание текущего состояния шагом отмены (отменённое для возврата сбрасывается)
void LineEdit::rememberForUndo() {
    // Сколько шагов отмены помнит поле
    int maximumUndoCount = 100;

    undoStates.push_back({contextText, caretSymbolNum, selectionAnchor});
    if (int(undoStates.size()) > maximumUndoCount)
        undoStates.erase(undoStates.begin());
    redoStates.clear();
}




// Отмена последней правки, isRedo - возврат отменённого
void LineEdit::stepHistory(bool isRedo) {
    std::vector<EditState> &fromStates = isRedo ? redoStates : undoStates;
    std::vector<EditState> &toStates = isRedo ? undoStates : redoStates;
    if (fromStates.empty())
        return;

    toStates.push_back({contextText, caretSymbolNum, selectionAnchor});
    EditState state = fromStates.back();
    fromStates.pop_back();

    // Возвращается и выделение: отмена ввода поверх выделенного выделяет его снова
    contextText = state.text;
    calcGlyphOffset();
    selectionAnchor = state.selectionAnchor;
    setCaretNum(state.caretSymbolNum, true);
    lastEditKind = EditKind::None;

    updateLater();
    em.emitEvent(TextChanged_Event(this, contextText));
}









// Определение смещения глифов
void LineEdit::calcGlyphOffset() {
    // Определение размеров каждого символа
    guiContext->textRenderer.getGlyphWidths(glyphWidths, contextText, fontSize * guiContext->windowScaleFactor());
    // Определение смещения каждого символа
    glyphOffsets.resize(glyphWidths.size());
    int offset = 0;
    for (int i = 0; i < glyphWidths.size(); ++i) {
        glyphOffsets[i] = offset;
        offset += glyphWidths[i];
    }
}




// Смещение в пикселях от начала текста до позиции каретки symbolNum
int LineEdit::glyphPosX(int symbolNum) {
    if (glyphOffsets.empty() || symbolNum <= 0)
        return 0;
    if (symbolNum >= int(glyphOffsets.size()))
        return glyphOffsets.back() + glyphWidths.back();
    return glyphOffsets[symbolNum];
}









// Каретка в границах текста; isExtendSelection - выделение тянется до неё, иначе снимается
void LineEdit::setCaretNum(int newNum, bool isExtendSelection) {
    int textSize = contextText.size();
    caretSymbolNum = std::clamp(newNum, 0, textSize);
    selectionAnchor = isExtendSelection ? std::clamp(selectionAnchor, 0, textSize) : caretSymbolNum;

    int caretSymbolPosX = textOffset + offsetWorkArea.x + glyphPosX(caretSymbolNum);

    caretTextureHeight = fontSize * guiContext->windowScaleFactor();
    caretAbsWidgetPos = glm::ivec2(caretSymbolPosX - 1,
                                   texture.height() / 2 - caretTextureHeight / 2);

    // Укоротившийся текст прижимается к правому краю, а не оставляет пустоту за собой
    int textEndPosX = textOffset + offsetWorkArea.x + glyphPosX(textSize);
    if (scrollOffset.x < 0 && textEndPosX + scrollOffset.x < workAreaSize.width)
        scrollOffset.x = (std::min)(0.0, workAreaSize.width - textEndPosX);

    // Смещение виджета, если каретка вне видимой области
    if (caretSymbolNum == 0) {
        scrollOffset.x = 0;
    } else {
        if (caretAbsWidgetPos.x + scrollOffset.x > workAreaSize.width) {
            scrollOffset.x = workAreaSize.width - caretAbsWidgetPos.x;
        } else if (caretAbsWidgetPos.x + scrollOffset.x < 0) {
            scrollOffset.x = -caretAbsWidgetPos.x;
        }
    }

    isCaretVisible = true;
    caretVisibleTimer.start();
}




// Обновление параметров виджета
void LineEdit::updateParamsAfterScale() {
    offsetWorkArea = glm::dvec2(borderSize);
    workAreaSize = MySize<double>(widgetSize.width - 2 * borderSize,
                                  widgetSize.height - 2 * borderSize);

    textOffset = ceil(standardTextOffset * guiContext->windowScaleFactor());
    calcGlyphOffset();

    setCaretNum(caretSymbolNum, true);
}






// Создание текстуры
void LineEdit::updateTexture() {

    // Определение, будет ли отрисовка каретки
    if (isAnimationEnabled && !hasSelection()) {
        if (caretVisibleTimer.s() > 0.5) {
            caretVisibleTimer.start();
            isCaretVisible = !isCaretVisible;
        }
    } else
        isCaretVisible = false;


    // Цвет фона и текста в зависимости от состояния фокуса

    Pixel backgroundColor_local;
    glm::ivec3 textColor_local;
    if (isBlocked) {
        backgroundColor_local = backgroundColor * 0.5f;
        textColor_local = glm::vec3(textColor) * 0.5f;
    } else if (isFocused()) {
        backgroundColor_local = backgroundColor * 0.9f;
        textColor_local = glm::vec3(textColor) * 1.1f;
    } else {
        backgroundColor_local = backgroundColor;
        textColor_local = textColor;
    }

    // Обновление данных текстуры
    std::ranges::fill(texture.data, backgroundColor_local);

    // Отрисовка текста
    int fontPixelSize = fontSize * guiContext->windowScaleFactor();
    int textStartPosX = offsetWorkArea.x + textOffset + scrollOffset.x;
    texture.drawText({textStartPosX, texture.height() / 2}, contextText, fontPixelSize, {0, -0.5}, textColor_local);


    // Выделенная часть, как у надписей: заливка на высоту строки шрифта и буквы поверх (белые на тёмной заливке, свои - на светлой)
    if (hasSelection()) {
        int textTop = texture.height() / 2 - 0.5f * (fontPixelSize - 1);
        glm::ivec2 metrics = guiContext->textRenderer.verticalMetrics(fontPixelSize);
        int areaLeft = textStartPosX + glyphPosX(selectionStart());
        int areaRight = textStartPosX + glyphPosX(selectionEnd());
        Pixel fill = theme().inputSelection;
        texture.drawRectangle(areaLeft, textTop + fontPixelSize - metrics.x, areaRight - areaLeft, metrics.x + metrics.y, fill);
        glm::ivec3 selectedColor = (fill.r * 299 + fill.g * 587 + fill.b * 114) / 1000 < 150 ? glm::ivec3(255, 255, 255) : textColor_local;
        texture.drawText({areaLeft, textTop}, contextText.substr(selectionStart(), selectionEnd() - selectionStart()), fontPixelSize, {0, 0}, selectedColor);
    }


    // Отрисовка каретки
    if (isCaretVisible) {
        texture.drawRectangle(caretAbsWidgetPos.x + scrollOffset.x, caretAbsWidgetPos.y, 2, caretTextureHeight, theme().inputCaret);
    }


    // Отрисовка рамки
    drawBorders();

    texture.update();
}


} // namespace vgui
