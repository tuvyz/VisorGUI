#include <VisorGUI/Widgets/combobox.h>


namespace vgui {

ComboBox::ComboBox(MySize<double> standardWidgetSize,
                   glm::dvec2 standardWidgetPos,
                   SIZE_POLICY widthPolicy,
                   SimplePair<POSITIONING_POLICY> positioningPolicy,
                   glm::dvec2 nullOffset)
{
    cursorType = SDL_SYSTEM_CURSOR_HAND;
    extraPaddingContextText = {10, 10};

    initComboBox(standardWidgetSize, standardWidgetPos, widthPolicy, positioningPolicy, nullOffset);
}




// Необходимо вызвать после создания
void ComboBox::initComboBox(MySize<double> standardWidgetSize,
                            glm::dvec2 standardWidgetPos,
                            SIZE_POLICY widthPolicy,
                            SimplePair<POSITIONING_POLICY> positioningPolicy,
                            glm::dvec2 nullOffset) {

    AbstractWidget::initWidget(standardWidgetSize,
                               standardWidgetPos,
                               {widthPolicy, BY_CONTEXT_TEXT_SIZE},
                               positioningPolicy,
                               nullOffset);

}




// Обновление параметров виджета
void ComboBox::updateParamsAfterScale() {

}




// Расчёт размера виджета
void ComboBox::calcWidgetSize() {

    switch (sizePolicy.first) {

    case BY_CONTEXT_TEXT_SIZE: {
        // Поиск самого длинного текста
        std::wstring textMaxWidth = L"Text666";
        for (auto item : items) {
            if (item.text.size() > textMaxWidth.size())
                textMaxWidth = item.text;
        }

        MySize<int> textSize = guiContext->textRenderer.calculateTextSize(textMaxWidth, fontSize * guiContext->windowScaleFactor());
        widgetSize.width = textSize.width + 2 * borderSize + extraPaddingContextText.x * guiContext->windowScaleFactor();

        break;
    }

    case FIXED_SIZE: {
        widgetSize.width = standardWidgetSize.width * guiContext->windowScaleFactor();
        break;
    }

    case BY_PARENT_SIZE: {
        widgetSize.width = standardWidgetSize.width * parent->getWidgetSize().width;
        break;
    }

    default:
        break;
    }



    // Высота одного элемента
    itemHeightPix = (fontSize + extraPaddingContextText.y) * guiContext->windowScaleFactor();


    // По вертикали только по размеру текста; раскрытый список - не ниже низа окна (остальное листается колесом), активный элемент - на виду
    widgetSize.height = itemHeightPix;
    if (isFocused()) {
        int windowHeight = guiContext->windowSize().height;
        int roomItemCount = windowHeight > 0 ? (windowHeight - int(widgetPos.y)) / std::max(itemHeightPix, 1) - 1 : int(items.size());
        shownItemCount = std::clamp(roomItemCount, 1, std::max(int(items.size()), 1));
        if (isScrollToActive)
            firstShownItem = activeItemId - shownItemCount / 2;
        isScrollToActive = false;
        firstShownItem = std::clamp(firstShownItem, 0, std::max(int(items.size()) - shownItemCount, 0));
        widgetSize.height *= (shownItemCount + 1);
    }
}







// Обновление виджета и перерисовка
void ComboBox::update() {
    calcWidgetSize();

    if (activeItemId >= items.size() || activeItemId < 0)
        activeItemId = 0;

    auto widgetSize_temp = widgetSize.height;
    widgetSize.height = itemHeightPix;
    calcWidgetPos();
    widgetSize.height = widgetSize_temp;

    for (auto child : children)
        child->updateScaleFactor();

    updateParamsAfterScale();
    updateBuffer();
    updateTexture();
}







// Добавляет новый элемент
void ComboBox::addItem(std::wstring text, std::any data, bool isSetActive) {
    int id = items.size();
    items.push_back(ComboBox_Item(id, text, data));
    updateLater();
    if (isSetActive)
        activeItemId = id;
}





// Очистить список элементов
void ComboBox::clearItems() {
    items.clear();
    updateLater();
}





// Установка активного элемента по id
void ComboBox::setActiveItemId(int id) {
    if (id >= 0 && id < items.size() && id != activeItemId) {
        activeItemId = id;
        updateLater();
    }
}






// Обработка пользовательского ввода
bool ComboBox::handleEvent(const SDL_Event& event) {

    if (!isVisible)
        return false;

    if (items.empty())
        return false;

    // Если заблокирован, то выходим
    if (isBlocked)
        return false;

    // Проверка на нахождения курсора в виджете если нет фокуса
    bool isCursorInWidget = cursorInWidget();
    if (!isFocused()) {
        if (!isCursorInWidget) {
            return false;
        }
    }


    switch (event.type) {


    // Нажатие над раскрытым списком - его: иначе поле под списком забирало фокус, и отпускание уже не выбирало элемент
    case SDL_MOUSEBUTTONDOWN: {
        if (isFocused() && isCursorInWidget)
            return true;
        break;
    }


    // Клик
    case SDL_MOUSEBUTTONUP: {

        // Установка или снятие вокуса
        if (isCursorInWidget) {
            if (!isFocused()) {
                setFocus();
                isScrollToActive = true;
                updateLater();
                return true;
            } else {

                // Выбор элемента
                if (cursorOnItemId >= 0) {
                    activeItemId = cursorOnItemId;
                    em.emitEvent(ChangeItem_Event(this, items[activeItemId]));
                }
                resetFocus();
                updateLater();

                return true;

            }
        } else {
            resetFocus();
            updateLater();
            return false;
        }

        break;
    }




        // Перемещение мыши и выбор элемента
    case SDL_MOUSEMOTION: {
        if (isFocused()) {
            int shownRow = int(floor((double(guiContext->cursorPosition().y) - int(widgetPos.y)) / itemHeightPix)) - 1;
            cursorOnItemId = shownRow >= 0 && shownRow < shownItemCount ? firstShownItem + shownRow : -1;
            if (cursorOnItemId > int(items.size()) - 1)
                cursorOnItemId = -1;
            updateTexture();
            return true;
        }
        break;
    }




        // Колесо над раскрытым списком - листает его
    case SDL_MOUSEWHEEL: {
        if (isFocused()) {
            int previousFirst = firstShownItem;
            firstShownItem = std::clamp(firstShownItem - event.wheel.y * 3, 0, std::max(int(items.size()) - shownItemCount, 0));
            if (cursorOnItemId >= 0)
                cursorOnItemId = std::clamp(cursorOnItemId + firstShownItem - previousFirst, 0, int(items.size()) - 1);
            updateTexture();
            return true;
        }
        break;
    }




        // Снятие фокуса при нажатии любой кнопки
    case SDL_KEYDOWN:
    {
        if (isFocused()) {
            resetFocus();
            updateLater();
            return false;
        }
        break;
    }



    }


    return false;
}












// Создание текстуры
void ComboBox::updateTexture() {

    glm::ivec3 textColor = theme().comboText;

    // Заполнение фона (заблокированный приглушён)
    glm::ivec3 backgroundColor = theme().comboBackground;
    if (isBlocked) {
        textColor = glm::vec3(textColor) * 0.5f;
        backgroundColor = glm::vec3(backgroundColor) * 0.5f;
    }
    std::ranges::fill(texture.data, Pixel(backgroundColor));


    // Отрисовка текста для активного элемента
    if (!items.empty()) {
        texture.drawText({extraPaddingContextText.x * guiContext->windowScaleFactor(), itemHeightPix / 2},
                         items[activeItemId].text,
                         fontSize * guiContext->windowScaleFactor(),
                         {0, -0.5},
                         textColor);

        // Отрисовка остальных элементов, если комбобокс в фокусе
        if (isFocused()) {

            int yOffset = itemHeightPix; // Начальное смещение для следующего элемента
            int lastShownItem = std::min(firstShownItem + shownItemCount, int(items.size()));
            for (int i = firstShownItem; i < lastShownItem; ++i) {

                // Чередование фона элементов, под курсором - темнее
                glm::ivec3 itemBackgroundColor = (i % 2 == 0) ? theme().comboItem : theme().comboItemAlternate;
                if (cursorOnItemId == i)
                    itemBackgroundColor = theme().comboItemActive;
                texture.drawRectangle(0, yOffset, texture.width(), itemHeightPix, Pixel(itemBackgroundColor));

                texture.drawText({extraPaddingContextText.x * guiContext->windowScaleFactor(), yOffset + itemHeightPix / 2},
                                 items[i].text,
                                 fontSize * guiContext->windowScaleFactor(),
                                 {0, -0.5},
                                 textColor);
                yOffset += itemHeightPix; // Смещаем позицию для следующего элемента
            }

            // Список не влез целиком - полоса у правого края: где видимая часть во всём списке
            if (shownItemCount < int(items.size())) {
                int barWidth = std::max(int(4 * guiContext->windowScaleFactor()), 2);
                int listHeight = shownItemCount * itemHeightPix;
                int barHeight = std::max(listHeight * shownItemCount / int(items.size()), barWidth * 2);
                int barTop = itemHeightPix + (listHeight - barHeight) * firstShownItem / std::max(int(items.size()) - shownItemCount, 1);
                texture.drawRectangle(texture.width() - barWidth - 2, barTop, barWidth, barHeight, Pixel(textColor));
            }
        }
    }

    // Отрисовка значка свёртки/развёртки
    int imgSize = itemHeightPix * 0.5;
    glm::ivec2 imgPos(texture.width() - 1.5f * imgSize, itemHeightPix / 2);
    if (isFocused())
        texture.drawImage(imgPos, collapseComboboxImgPath, imgSize, {0, -0.5}, isBlocked ? glm::vec3(0.5f) : glm::vec3(1));
    else
        texture.drawImage(imgPos, expandComboboxImgPath, imgSize, {0, -0.5}, isBlocked ? glm::vec3(0.5f) : glm::vec3(1));


    // Отрисовка рамки
    drawBorders();

    texture.update();
}





















// Рендер
void ComboBox::render() {

    if (!isVisible)
        return;

    // При изменении элементов происходит перерисовка
    if (isNeedUpdate) {
        isNeedUpdate = false;
        update();
    }


    // Включаем учёт альфа канала
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Отрисовка в родителе (раскрытый список рисуется поверх всего, без обрезки)
    if (parent != nullptr && !isFocused())
        enableParentScissor();

    // Рендеринг виджета
    drawQuad();

    // Отключаем scissoring после рендеринга, если он был включен
    if (parent != nullptr) {
        glDisable(GL_SCISSOR_TEST);
    }

    // Рендеринг дочерних элементов
    for (auto child : children) {
        child->render();
    }

}


} // namespace vgui
