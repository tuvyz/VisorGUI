#ifndef CHART_H
#define CHART_H

#include <VisorGUI/Widgets/abstractwidget.h>


namespace vgui {


// Ряд графика: точки слева направо, цвет линии и подпись в легенде (пустая - ряда в легенде нет)
struct ChartSeries {
    std::vector<glm::vec2> points;
    Pixel color = Pixel(220);
    std::wstring name;
};


class Chart : public AbstractWidget
{
public:
    Chart(MySize<double> standardWidgetSize,
          glm::dvec2 standardWidgetPos,
          SimplePair<SIZE_POLICY> sizePolicy = {FIXED_SIZE, FIXED_SIZE},
          SimplePair<POSITIONING_POLICY> positioningPolicy = {ABSOLUTE_WINDOW_POSITION, ABSOLUTE_WINDOW_POSITION},
          glm::dvec2 nullOffset = glm::dvec2(0, 0));

    // Сигналы
    // Нажали стрелку в заголовке (setPageArrows): direction -1 - левая, 1 - правая
    class PageTurn_Event : public Event {
    public:
        PageTurn_Event(void* sender, int direction) : Event(sender), direction(direction) {}
        int direction;
    };
    // Отпустили край после растягивания (setResizable): новый размер - getStandardWidgetSize()
    class Resized_Event : public Event {
    public:
        Resized_Event(void* sender) : Event(sender) {}
    };
    // Щёлкнули левой кнопкой по графику (не по стрелкам и не по краям растягивания)
    class Clicked_Event : public Event {
    public:
        Clicked_Event(void* sender) : Event(sender) {}
    };

    // Обработка пользовательского ввода
    virtual bool handleEvent(const SDL_Event& event) override;

    // Установка диапазона
    void setRange(SimplePair<float> xRange, SimplePair<float> yRange) {this->xRange = xRange; this->yRange = yRange; updateLater();}

    // Установка шага
    void setStep(float xStep, float yStep) {this->xStep = xStep; this->yStep = yStep; updateLater();}

    // Обновление данных: один ряд светло-серого цвета без подписи (ряды updateSeries убираются)
    void updateData(std::vector<glm::vec2> &data) {this->data = std::move(data); series.clear(); updateLater();}

    // Несколько рядов своими цветами, подписанные - в легенде в правом верхнем углу (ряд updateData убирается)
    void updateSeries(std::vector<ChartSeries> &series) {this->series = std::move(series); data.clear(); updateLater();}

    // Заголовок над графиком (пусто - без заголовка)
    void setTitle(const std::wstring &title) {this->title = title; updateLater();}

    // Стрелки по краям заголовка: нажатие - PageTurn_Event (листать то, что показывает график)
    void setPageArrows(bool b) {isPageArrows = b; updateLater();}

    // Растягивание мышью за свободные края - противоположные точке привязки nullOffset (у привязанного к левому нижнему углу - правый
    // и верхний); minSize - наименьший размер при full hd. Отпустили - Resized_Event
    void setResizable(bool b, MySize<double> minSize = MySize<double>(200, 120)) {isResizable = b; minResizeSize = minSize;}
    
    // Ось X по логарифму (частоты): значения X больше нуля, деления - 1, 2, 5 в каждом десятке, тысячи подписываются «1k»; шаг X не нужен
    void setLogScaleX(bool b) {isLogScaleX = b; updateLater();}
    
    // Автоподгон диапозонов
    void autoFit();
    
    // Включить отрисовку границ
    void enableBorders(bool v) {isDrawBorders = v; updateLater();}
    
protected:

    // Создание текстуры
    void updateTexture() override;

    // Отрисовка сетки и осей
    void drawGrid();

    // Обновление параметров виджета
    virtual void updateParamsAfterScale() override;

    // Диапазон
    SimplePair<float> xRange;
    SimplePair<float> yRange;

    // Шаг
    float xStep;
    float yStep;

    // Данные графика одним светло-серым рядом (updateData; наследники рисуют их сами)
    std::vector<glm::vec2> data;

    // Ряды графика своими цветами (updateSeries)
    std::vector<ChartSeries> series;

    // Заголовок и стрелки в нём
    std::wstring title;
    bool isPageArrows = false;
    int hoveredArrow = 0; // Стрелка под курсором: -1 - левая, 1 - правая, 0 - нет
    int pressedArrow = 0; // Стрелка, на которой нажали кнопку мыши (срабатывает, если отпустили на ней же)

    // Ось X по логарифму
    bool isLogScaleX = false;
    bool isPlotPressed = false; // Левую кнопку нажали на поле графика (щелчок - если отпустили на нём же)
    
    // Растягивание за свободные края
    bool isResizable = false;
    MySize<double> minResizeSize{200, 120}; // Наименьший размер при full hd
    bool isResizing = false;               // Тянут за край: держит фокус и получает все события мыши
    glm::ivec2 resizeEdges{0, 0};          // Какие края тянут: x - 1 правый, -1 левый; y - 1 нижний, -1 верхний; 0 - этот край не тянут
    glm::dvec2 resizeGrabPoint{0, 0};      // Курсор в начале растягивания, пиксели окна
    MySize<double> resizeGrabSize;         // Размер в начале растягивания, пиксели окна

    // Свободные края под курсором (cursor - от левого верхнего угла виджета, пиксели), как resizeEdges
    glm::ivec2 edgesUnderCursor(glm::dvec2 cursor);
    // Стрелка заголовка под курсором: -1 - левая, 1 - правая, 0 - нет
    int arrowUnderCursor(glm::dvec2 cursor);
    // Курсор мыши для растягивания этими краями
    SDL_SystemCursor resizeCursor(glm::ivec2 edges);


    // Функция для перевода значений на графике в координаты пикселей
    glm::ivec2 valueToPixel(glm::vec2 value);

    // Функция для перевода координат пикселей в значения на графике
    glm::vec2 pixelToValue(glm::ivec2 pixel);


    // Функция для рисования линии между двумя пиксельными координатами
    void drawLine(glm::ivec2 p1, glm::ivec2 p2, Pixel color);
    
    
    // Нужна отрисовка границ
    bool isDrawBorders = false;

};

} // namespace vgui

#endif // CHART_H
