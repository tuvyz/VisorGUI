#include <VisorGUI/guiengine.h>
#include <VisorGUI/Widgets/popupmenu.h>


namespace vgui {


GuiEngine::GuiEngine(SDL_Window* window)
    : guiContext(window)
{
    detail::installClipboardHistoryPaste();

    // Подсказка у курсора
    toolTip = new ToolTip;
    toolTip->setGuiContext(&guiContext);

    // Установка скейл фактора
    MySize<int> windowSize;
    SDL_GetWindowSize(window, &windowSize.width, &windowSize.height);
    updateScaleFactor(windowSize.height / 1080.0f, windowSize);
}



GuiEngine::~GuiEngine() {
    removeAllWidgets();
    delete toolTip;
}



// Всплывающее меню из контекста: новое получает контекст, закрытые удаляются
void GuiEngine::updatePopups() {
    if (guiContext.takeNewPopup()) {
        guiContext.popupObject()->setGuiContext(&guiContext);
        guiContext.popupObject()->updateScaleFactor();
    }
    for (GuiObject *closedPopup : guiContext.closedPopupObjects())
        delete closedPopup;
    guiContext.closedPopupObjects().clear();
}





// Отрисовка виджетов (и всплывающего меню с подсказкой, если они не отложены)
void GuiEngine::render() {
    std::unique_lock<std::recursive_mutex> un(mainMtx);

    // Удаление виджетов в очереди
    for (auto widget : removeWidgetLaterList) {
        removeWidget(widget);
    }
    removeWidgetLaterList.clear();

    glActiveTexture(GL_TEXTURE0);
    for (auto widget : widgets) {
        if (widget != guiContext.focusedWidget())
            widget->render();
    }
    // Виджет с фокусом отрисовывается на последнем слое
    if (guiContext.focusedWidget() != nullptr)
        guiContext.focusedWidget()->render();

    if (!isOverlayDeferred)
        renderOverlay();
}

// Всплывающее меню и подсказка поверх всего (отдельно, если поверх этого движка рисуются другие)
void GuiEngine::renderOverlay() {
    std::unique_lock<std::recursive_mutex> un(mainMtx);

    updatePopups();
    if (guiContext.popupObject() != nullptr)
        guiContext.popupObject()->render();

    // Подсказка - поверх всех виджетов, пока не открыто меню
    std::wstring toolTipText = guiContext.activeToolTip();
    if (!toolTipText.empty() && guiContext.popupObject() == nullptr) {
        toolTip->showText(toolTipText, guiContext.cursorPosition());
        toolTip->render();
    }
}





// Обработка пользовательского ввода
bool GuiEngine::handleEvent(const SDL_Event& event) {
    std::unique_lock<std::recursive_mutex> un(mainMtx);
    TextSelection &selection = guiContext.textSelection;

    // Тянут выделение текста: мышь до отпускания кнопки - только ему, даже за пределами виджетов и окна
    if (selection.dragging()) {
        if (event.type == SDL_MOUSEMOTION) {
            selection.dragTo(glm::ivec2(event.motion.x, event.motion.y));
            guiContext.setSystemCursor(SDL_SYSTEM_CURSOR_IBEAM);
            platform().applyCursor();
            return true;
        }
        if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
            selection.endDrag();
            return true;
        }
    }

    // Ctrl+C (без Shift и Alt - те сочетания у программы свои) копирует выделенный текст, пока клавиатуру не держит поле ввода. Клавиша
    // узнаётся по месту, а не по букве: в русской раскладке на ней «с»
    bool isCopyKeys = event.type == SDL_KEYDOWN && event.key.keysym.scancode == SDL_SCANCODE_C && (event.key.keysym.mod & KMOD_CTRL) &&
                      !(event.key.keysym.mod & (KMOD_SHIFT | KMOD_ALT));
    if (isCopyKeys && guiContext.focusedWidget() == nullptr && selection.copyToClipboard())
        return true;

    // Нажатие левой кнопкой мимо текста снимает прежнее выделение
    bool isLeftPress = event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT;
    if (isLeftPress)
        selection.startClick();
    bool isEventProcessed = dispatchEvent(event);
    if (isLeftPress && !selection.startedThisClick())
        selection.clear();

    // Правая кнопка рядом с выделенным текстом, никому не нужная, - то же меню «Копировать»
    bool isRightPress = event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_RIGHT;
    if (isRightPress && !isEventProcessed && guiContext.popupObject() == nullptr && selection.isInWindowAt(glm::ivec2(event.button.x, event.button.y))) {
        showCopyMenu(&guiContext);
        return true;
    }
    return isEventProcessed;
}





// Раздача события всплывающему меню, виджету с фокусом, модальному окну или всем виджетам сверху вниз
bool GuiEngine::dispatchEvent(const SDL_Event& event) {

    bool isEventProcessed = false;


    // Нажатие мыши прячет подсказку
    if (event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEWHEEL)
        guiContext.hideToolTip();


    // Всплывающее меню получает ввод первым (клик мимо него закрывает меню и дальше не идёт)
    updatePopups();
    if (guiContext.popupObject() != nullptr) {
        bool isPopupProcessed = guiContext.popupObject()->handleEvent(event);
        updatePopups();
        if (isPopupProcessed) {
            platform().applyCursor();
            return true;
        }
    }


    // Обработка только виджета с фокусом, если фокус есть
    GuiObject *focusWidget = guiContext.focusedWidget();
    if (focusWidget != nullptr) {
        isEventProcessed = focusWidget->handleEvent(event);
        focusWidget = guiContext.focusedWidget();
    }


    // Обработка только модального окна, если оно есть
    if (guiContext.modalObject() != nullptr) {
        if (focusWidget == nullptr)
            guiContext.modalObject()->handleEvent(event);
        platform().applyCursor();
        return true;
    }


    // Если фокуса нет или он снят во время обработки, то отсылаем событие во все виджеты: сверху вниз, первым - отрисованный последним,
    // так нажатие достаётся окну, которое видно сверху, а не тому, что под ним
    if (focusWidget == nullptr && !isEventProcessed) {
        isEventProcessed = false;
        for (int widgetIndex = int(widgets.size()) - 1; widgetIndex >= 0; --widgetIndex) {
            GuiObject *widget = widgets[widgetIndex];
            int widgetsCountBefore = int(widgets.size());
            if (!widget->handleEvent(event))
                continue;
            isEventProcessed = true;
            
            // Окно, забравшее нажатие кнопки мыши, поднимается наверх, но под окна, которые оно само открыло этим нажатием
            if (event.type == SDL_MOUSEBUTTONDOWN) {
                for (int raisedIndex = 0; raisedIndex < int(widgets.size()); ++raisedIndex) {
                    if (widgets[raisedIndex] != widget)
                        continue;
                    widgets.erase(widgets.begin() + raisedIndex);
                    widgets.insert(widgets.begin() + widgetsCountBefore - 1, widget);
                    break;
                }
            }
            break;
        }
    }

    platform().applyCursor();
    return isEventProcessed;
}





// Добавить новый виджет
void GuiEngine::addGuiObject(GuiObject *widget, bool isModal) {
    std::unique_lock<std::recursive_mutex> un(mainMtx);
    widget->setGuiContext(&guiContext);
    if (guiContext.windowScaleFactor() != -1)
        widget->updateScaleFactor();
    widgets.push_back(widget);
    // Установка модальности
    if (isModal)
        guiContext.setModalObject(widget);
}




// Удалить виджет
void GuiEngine::removeWidget(GuiObject *widget) {
    std::unique_lock<std::recursive_mutex> un(mainMtx);
    for (int i = 0; i < widgets.size(); ++i) {
        if (widgets[i] == widget) {
            widgets[i]->removeAllChildren();
            delete widgets[i];
            widgets.erase(widgets.begin() + i);
            break;
        }
    }
    // Сброс модальности и фокуса (фокус мог держать сам удалённый виджет, например окно, которое тащили)
    if (guiContext.modalObject() == widget)
        guiContext.resetModalObject();
    if (guiContext.focusedWidget() == widget)
        guiContext.resetFocus();
}




// Удалить виджет потом
void GuiEngine::removeWidgetLater(GuiObject *widget) {
    removeWidgetLaterList.push_back(widget);
}




// Удалить все виджеты
void GuiEngine::removeAllWidgets() {
    std::unique_lock<std::recursive_mutex> un(mainMtx);
    guiContext.hideToolTip();

    // Открытое меню подписано на удаляемые виджеты - оно закрывается первым
    guiContext.closePopup();
    updatePopups();

    for (auto widget : widgets) {
        widget->removeAllChildren();
        delete widget;
    }
    widgets.clear();
}





// Обновление скейл фактора окна
void GuiEngine::updateScaleFactor(double scaleFactor, MySize<int> windowSize) {
    std::unique_lock<std::recursive_mutex> un(mainMtx);

    guiContext.setWindowScaleFactor(scaleFactor);
    guiContext.setWindowSize(windowSize);

    for (auto widget : widgets) {
        widget->updateScaleFactor();
    }
    toolTip->updateScaleFactor();
    if (guiContext.popupObject() != nullptr)
        guiContext.popupObject()->updateScaleFactor();
}








} // namespace vgui
