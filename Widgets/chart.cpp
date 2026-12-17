#include <VisorGUI/Widgets/chart.h>
#include <algorithm>


namespace vgui {

Chart::Chart(MySize<double> standardWidgetSize,
      glm::dvec2 standardWidgetPos,
      SimplePair<SIZE_POLICY> sizePolicy,
      SimplePair<POSITIONING_POLICY> positioningPolicy,
      glm::dvec2 nullOffset)
{
    initWidget(standardWidgetSize, standardWidgetPos, sizePolicy, positioningPolicy, nullOffset);
    
    xRange = {0, 1};
    yRange = {0, 1};
    xStep = 0.2;
    yStep = 0.2;
}





// Обработка пользовательского ввода
bool Chart::handleEvent(const SDL_Event& event) {

    if (!isVisible)
        return false;

    // Тянут за край: график держит фокус и получает все события мыши, даже когда курсор вылетел за него
    if (isResizing) {
        guiContext->setSystemCursor(resizeCursor(resizeEdges));
        if (event.type == SDL_MOUSEMOTION) {
            glm::dvec2 delta = glm::dvec2(event.motion.x, event.motion.y) - resizeGrabPoint;
            double scale = getScaleFactor();
            double width = std::clamp(resizeGrabSize.width + delta.x * resizeEdges.x, minResizeSize.width * scale, (std::max)(minResizeSize.width * scale, double(guiContext->windowSize().width)));
            double height = std::clamp(resizeGrabSize.height + delta.y * resizeEdges.y, minResizeSize.height * scale, (std::max)(minResizeSize.height * scale, double(guiContext->windowSize().height)));
            standardWidgetSize = MySize<double>(width / scale, height / scale);
            update();
        } else if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
            isResizing = false;
            resetFocus();
            em.emitEvent(Resized_Event(this));
        }
        return true;
    }

    if (!cursorInWidget()) {
        isPlotPressed = false;
        if (hoveredArrow != 0 || pressedArrow != 0) {
            hoveredArrow = 0;
            pressedArrow = 0;
            updateLater();
        }
        return false;
    }

    glm::dvec2 cursor = glm::dvec2(guiContext->cursorPosition()) - widgetPos;
    glm::ivec2 edges = edgesUnderCursor(cursor);
    if (edges != glm::ivec2(0))
        guiContext->setSystemCursor(resizeCursor(edges));

    // Стрелка под курсором подсвечивается
    int arrow = edges == glm::ivec2(0) ? arrowUnderCursor(cursor) : 0;
    if (arrow != hoveredArrow) {
        hoveredArrow = arrow;
        updateLater();
    }
    if (arrow != 0)
        guiContext->setSystemCursor(SDL_SYSTEM_CURSOR_HAND);

    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        if (edges != glm::ivec2(0)) {
            isResizing = true;
            resizeEdges = edges;
            resizeGrabPoint = glm::dvec2(event.button.x, event.button.y);
            resizeGrabSize = widgetSize;
            setFocus();
            return true;
        }
        if (arrow != 0) {
            pressedArrow = arrow;
            return true;
        }
        isPlotPressed = true;
        return true;
    }
    if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT && pressedArrow != 0) {
        bool isSameArrow = pressedArrow == arrow;
        pressedArrow = 0;
        if (isSameArrow)
            em.emitEvent(PageTurn_Event(this, arrow));
        return true;
    }
    if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT && isPlotPressed) {
        isPlotPressed = false;
        if (edges == glm::ivec2(0) && arrow == 0)
            em.emitEvent(Clicked_Event(this));
        return true;
    }
    return false;
}




// Свободные края под курсором (cursor - от левого верхнего угла виджета, пиксели), как resizeEdges
glm::ivec2 Chart::edgesUnderCursor(glm::dvec2 cursor) {
    constexpr double gripSize = 6; // Ширина полосы у края, за которую тянут, пиксели при full hd
    if (!isResizable)
        return glm::ivec2(0);
    double grip = gripSize * getScaleFactor();
    glm::ivec2 edges(0);
    if (nullOffset.x < 0.5 && cursor.x > widgetSize.width - grip)
        edges.x = 1;
    if (nullOffset.x >= 0.5 && cursor.x < grip)
        edges.x = -1;
    if (nullOffset.y < 0.5 && cursor.y > widgetSize.height - grip)
        edges.y = 1;
    if (nullOffset.y >= 0.5 && cursor.y < grip)
        edges.y = -1;
    return edges;
}




// Стрелки заголовка: квадраты у левого и правого края полосы заголовка
constexpr double arrowBoxSize = 28;  // Сторона квадрата стрелки, пиксели при full hd
constexpr double arrowBoxInset = 8;  // Отступ квадрата стрелки от края виджета, пиксели при full hd

// Стрелка заголовка под курсором: -1 - левая, 1 - правая, 0 - нет
int Chart::arrowUnderCursor(glm::dvec2 cursor) {
    if (!isPageArrows)
        return 0;
    double scale = getScaleFactor();
    double box = arrowBoxSize * scale;
    double top = (offsetWorkArea.y - box) / 2;
    if (cursor.y < top || cursor.y > top + box)
        return 0;
    if (cursor.x > arrowBoxInset * scale && cursor.x < arrowBoxInset * scale + box)
        return -1;
    if (cursor.x < widgetSize.width - arrowBoxInset * scale && cursor.x > widgetSize.width - arrowBoxInset * scale - box)
        return 1;
    return 0;
}




// Курсор мыши для растягивания этими краями
SDL_SystemCursor Chart::resizeCursor(glm::ivec2 edges) {
    if (edges.x != 0 && edges.y != 0)
        return edges.x * edges.y < 0 ? SDL_SYSTEM_CURSOR_SIZENESW : SDL_SYSTEM_CURSOR_SIZENWSE;
    return edges.x != 0 ? SDL_SYSTEM_CURSOR_SIZEWE : SDL_SYSTEM_CURSOR_SIZENS;
}




// Обновление параметров виджета
void Chart::updateParamsAfterScale() {
    // Фиксированный отступ для отрисовки осей
    offsetWorkArea = glm::dvec2(40 * getScaleFactor());
    workAreaSize = MySize<double>(widgetSize.width - 2 * offsetWorkArea.x, widgetSize.height - 2 * offsetWorkArea.y);
}









// Функция для перевода значений на графике в координаты пикселей
glm::ivec2 Chart::valueToPixel(glm::vec2 value) {
    float shareX = (value.x - xRange.first) / (xRange.second - xRange.first);
    if (isLogScaleX)
        shareX = std::log10((std::max)(value.x, 1e-30f) / xRange.first) / std::log10(xRange.second / xRange.first);
    int pixelX = offsetWorkArea.x + static_cast<int>(shareX * (texture.width() - 2 * offsetWorkArea.x));
    int pixelY = texture.height() - offsetWorkArea.y - static_cast<int>((value.y - yRange.first) / (yRange.second - yRange.first) * (texture.height() - 2 * offsetWorkArea.y));
    return glm::ivec2(pixelX, pixelY);
}




// Функция для перевода координат пикселей в значения на графике
glm::vec2 Chart::pixelToValue(glm::ivec2 pixel) {
    float shareX = (pixel.x - offsetWorkArea.x) / float(texture.width() - 2 * offsetWorkArea.x);
    float valueX = isLogScaleX ? xRange.first * std::pow(xRange.second / xRange.first, shareX) : xRange.first + shareX * (xRange.second - xRange.first);
    float valueY = yRange.first + ((texture.height() - offsetWorkArea.y - pixel.y) / (float)(texture.height() - 2 * offsetWorkArea.y)) * (yRange.second - yRange.first);
    return glm::vec2(valueX, valueY);
}





// Функция для рисования линии между двумя пиксельными координатами
void Chart::drawLine(glm::ivec2 p1, glm::ivec2 p2, Pixel color) {
    bool steep = std::abs(p2.y - p1.y) > std::abs(p2.x - p1.x);
    if (steep) {
        std::swap(p1.x, p1.y);
        std::swap(p2.x, p2.y);
    }
    if (p1.x > p2.x) {
        std::swap(p1.x, p2.x);
        std::swap(p1.y, p2.y);
    }

    int dx = p2.x - p1.x;
    int dy = std::abs(p2.y - p1.y);
    int error = dx / 2;
    int ystep = (p1.y < p2.y) ? 1 : -1;
    int y = p1.y;

    for (int x = p1.x; x <= p2.x; x++) {
        if (steep) {
            if (x >= 0 && x < texture.height() && y >= 0 && y < texture.width()) {
                texture.data[x * texture.width() + y] = color;
            }
        } else {
            if (y >= 0 && y < texture.height() && x >= 0 && x < texture.width()) {
                texture.data[y * texture.width() + x] = color;
            }
        }
        error -= dy;
        if (error < 0) {
            y += ystep;
            error += dx;
        }
    }
}







// Создание текстуры графика
void Chart::updateTexture() {

    // Заполнение фона
    std::ranges::fill(texture.data, Pixel(55));

    drawGrid();

    // Отрисовка данных и рядов
    for (int i = 1; i < (int)data.size(); ++i)
        drawLine(valueToPixel(data[i - 1]), valueToPixel(data[i]), Pixel(220));
    for (const ChartSeries &line : series)
        for (int i = 1; i < (int)line.points.size(); ++i)
            drawLine(valueToPixel(line.points[i - 1]), valueToPixel(line.points[i]), line.color);

    // Легенда: подписи рядов их цветом строкой в нижнем поле под графиком - на поле графика она закрывала линии
    double scale = getScaleFactor();
    int legendFont = int(fontSize * scale);
    int legendX = int(offsetWorkArea.x);
    int legendY = int(texture.height() - (fontSize * 0.5 + 3) * scale);
    for (const ChartSeries &line : series) {
        if (line.name.empty())
            continue;
        texture.drawText(glm::ivec2(legendX, legendY), line.name, legendFont, {0, -0.5}, {line.color.r, line.color.g, line.color.b});
        legendX += guiContext->textRenderer.calculateTextSize(line.name, legendFont).width + int(12 * scale);
    }

    // Заголовок и стрелки по его краям
    if (!title.empty())
        texture.drawText(glm::ivec2(texture.width() / 2, int(offsetWorkArea.y / 2)), title, int(fontSize * scale), {-0.5, -0.5}, {220, 220, 220});
    if (isPageArrows) {
        double box = arrowBoxSize * scale;
        int top = int((offsetWorkArea.y - box) / 2);
        for (int arrow : {-1, 1}) {
            int left = arrow < 0 ? int(arrowBoxInset * scale) : int(texture.width() - arrowBoxInset * scale - box);
            if (hoveredArrow == arrow)
                texture.drawRectangle(left, top, int(box), int(box), Pixel(80));
            texture.drawText(glm::ivec2(int(left + box / 2), int(top + box / 2)), arrow < 0 ? L"<" : L">", int((fontSize + 4) * scale), {-0.5, -0.5},
                             hoveredArrow == arrow ? glm::ivec3(255, 255, 255) : glm::ivec3(190, 190, 190));
        }
    }

    if (isDrawBorders)
        drawBorders();

    texture.update();
}








// Отрисовка сетки и осей
void Chart::drawGrid() {

    // Оси пересекаются в нуле, если он внутри диапазона, иначе - у начала диапазона (у шкалы дБ до нуля сверху ось X внизу)
    glm::vec2 nullValue(0.0f > xRange.first && 0.0f < xRange.second ? 0.0f : xRange.first,
                        0.0f > yRange.first && 0.0f < yRange.second ? 0.0f : yRange.first);
    glm::ivec2 nullPos = valueToPixel(nullValue);

    // Отрисовка сетки и цифр по оси Y
    glm::vec2 clickY(nullValue.x, yRange.first);
    while (clickY.y <= yRange.second + yStep * 0.01f) { // Допуск только на погрешность накопления, чтобы не вылезать за верх, если диапазон не кратен шагу
        glm::ivec2 pixPos = valueToPixel(clickY);
        texture.drawRectangle(0, pixPos.y, texture.width(), 1, Pixel(80));
        if (std::fabs(clickY.y - nullValue.y) > 1e-4f) // Подпись у пересечения осей - только на оси X
            texture.drawText(glm::ivec2(pixPos.x - 5 * getScaleFactor(), pixPos.y), detail::doubleToWString(clickY.y), fontSize * getScaleFactor(), {-1, -0.5}, {220, 220, 220});
        clickY.y += yStep;
    }

    // Логарифмическая ось X: деления 1, 2, 5 в каждом десятке, тысячи - «1k»
    if (isLogScaleX) {
        for (float decade = std::pow(10.0f, std::floor(std::log10(xRange.first))); decade <= xRange.second; decade *= 10) {
            for (float multiplier : {1.0f, 2.0f, 5.0f}) {
                float value = decade * multiplier;
                if (value < xRange.first * 0.999f || value > xRange.second * 1.001f)
                    continue;
                glm::ivec2 pixPos = valueToPixel(glm::vec2(value, nullValue.y));
                texture.drawRectangle(pixPos.x, 0, 1, texture.height(), Pixel(80));
                std::wstring label = value >= 1000 ? detail::doubleToWString(value / 1000) + L"k" : detail::doubleToWString(value);
                texture.drawText(glm::ivec2(pixPos.x, pixPos.y + 5 * getScaleFactor()), label, fontSize * getScaleFactor(), glm::vec2(-0.5, 0), {220, 220, 220});
            }
        }
    }
    
    // Отрисовка сетки и цифр по оси X
    glm::vec2 clickX(xRange.first, nullValue.y);
    while (!isLogScaleX && clickX.x <= xRange.second + xStep * 0.01f) { // Допуск только на погрешность накопления, чтобы не вылезать за край, если диапазон не кратен шагу
        glm::ivec2 pixPos = valueToPixel(clickX);
        texture.drawRectangle(pixPos.x, 0, 1, texture.height(), Pixel(80));
        texture.drawText(glm::ivec2(pixPos.x, pixPos.y + 5 * getScaleFactor()), detail::doubleToWString((std::fabs(clickX.x) < 1e-4f) ? 0 : clickX.x),
                         fontSize * getScaleFactor(), (std::fabs(clickX.x) < 1e-4f) ? glm::vec2(0.5, 0) : glm::vec2(-0.5, 0), {220, 220, 220});
        clickX.x += xStep;
    }

    // Ось Y
    texture.drawRectangle(nullPos.x, 0, 2, texture.height(), Pixel(220));
    // Ось X
    texture.drawRectangle(0, nullPos.y, texture.width(), 2, Pixel(220));
}








// Автоподгон диапозонов
void Chart::autoFit()
{
    // --- Поиск min/max по всем рядам ---
    bool isFound = false;
    float minX = 0, maxX = 0, minY = 0, maxY = 0;
    std::vector<const std::vector<glm::vec2>*> lines{&data};
    for (const ChartSeries &line : series)
        lines.push_back(&line.points);
    for (const std::vector<glm::vec2> *points : lines) {
        for (const auto& p : *points) {
            if (!isFound) {
                minX = maxX = p.x;
                minY = maxY = p.y;
                isFound = true;
            }
            if (p.x < minX) minX = p.x;
            if (p.x > maxX) maxX = p.x;
            if (p.y < minY) minY = p.y;
            if (p.y > maxY) maxY = p.y;
        }
    }
    if (!isFound)
        return;
    
    // защита от вырожденного диапазона
    if (fabsf(maxX - minX) < 1e-12f)
        maxX = minX + 1.0f;
    
    if (fabsf(maxY - minY) < 1e-12f)
        maxY = minY + 1.0f;
    
    // --- Добавляем 5% отступ ---
    {
        float range = maxX - minX;
        float margin = range * 0.05f;
        minX -= margin;
        maxX += margin;
    }
    
    {
        float range = maxY - minY;
        float margin = range * 0.05f;
        minY -= margin;
        maxY += margin;
    }
    
    xRange = {minX, maxX};
    yRange = {minY, maxY};
    
    // --- Подбор красивого шага ---
    auto computeNiceStep = [](float minVal, float maxVal)
    {
        float range = maxVal - minVal;
        if (range <= 0.0f)
            return 1.0f;
        
        float rawStep = range / 10.0f;
        
        float magnitude = powf(10.0f, floorf(log10f(rawStep)));
        float normalized = rawStep / magnitude;
        
        float nice;
        
        if (normalized < 1.5f)
            nice = 1.0f;
        else if (normalized < 3.0f)
            nice = 2.0f;
        else if (normalized < 7.0f)
            nice = 5.0f;
        else
            nice = 10.0f;
        
        return nice * magnitude;
    };
    
    xStep = computeNiceStep(minX, maxX);
    yStep = computeNiceStep(minY, maxY);
    
    updateLater();
}




} // namespace vgui
