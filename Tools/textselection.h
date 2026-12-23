#ifndef TEXTSELECTION_H
#define TEXTSELECTION_H

#include <VisorGUI/Core/Core.h>
#include <map>
#include <string>
#include <vector>


namespace vgui {

class AbstractWidget;


// Строка текста виджета, которую можно выделить мышью: виджет записывает её, когда рисует текст через drawSelectableText
struct SelectableRun {
    std::wstring text;
    glm::ivec2 position{0, 0}; // Левый верх полосы выделения в текстуре виджета, пиксели
    int height = 0;            // Высота полосы выделения (подъём и спуск шрифта), пиксели
    std::vector<int> edges;    // Границы символов от левого края строки, пиксели; на одну больше, чем символов
};


// Выделение текста мышью, как в браузере: тянется через строки разных виджетов одного окна, Ctrl+C копирует.
// Одно на контекст; нажатия и протяжку ему передают виджеты и GuiEngine
class TextSelection {
public:

    // Виджет удаляется: выделение с его концом снимается
    void forgetWidget(AbstractWidget *widget);

    // Нажатие на текст виджета; clicks - число щелчков подряд (2 - слово, 3 - строка). false - курсор не над текстом
    bool begin(AbstractWidget *widget, glm::ivec2 cursor, int clicks);
    // Протяжка с зажатой кнопкой: конец выделения - у ближайшего к курсору символа в том же окне, после двойного щелчка - целыми
    // словами, после тройного - целыми строками
    void dragTo(glm::ivec2 cursor);
    // Кнопку отпустили
    void endDrag() {isDragging = false;}
    // Тянут ли сейчас выделение
    bool dragging() const {return isDragging;}

    // Правая кнопка над текстом виджета: по выделенному - выделение остаётся, мимо него - выделяется строка под курсором.
    // false - курсор не над текстом
    bool selectForMenu(AbstractWidget *widget, glm::ivec2 cursor);
    // Есть выделенное, и курсор в том же окне, где оно
    bool isInWindowAt(glm::ivec2 cursor) const;

    // Нет выделенных символов
    bool isEmpty() const {return ranges.empty();}
    // Снять выделение
    void clear();
    // Участвует ли виджет в выделении (его строки подсвечены)
    bool involves(const AbstractWidget *widget) const {return ranges.count(widget) > 0;}
    // Выделенные символы строки виджета: [начало, конец), пусто - {0, 0}
    std::pair<int, int> range(const AbstractWidget *widget, int run) const;

    // Выделенный текст: строки одной высоты - через табуляцию, разные строки - через перевод строки
    std::wstring selectedText();
    // Скопировать выделенное в буфер обмена; false - копировать нечего
    bool copyToClipboard();

    // Для GuiEngine: перед раздачей нажатия, и началось ли выделение в нём (иначе прежнее снимается)
    void startClick() {isStartedThisClick = false;}
    bool startedThisClick() const {return isStartedThisClick;}

    // Курсор над текстом виджета: номер строки и символа под ним
    static bool hitWidget(AbstractWidget *widget, glm::ivec2 cursor, int &run, int &symbol);

private:

    // Место в тексте: строка виджета и граница символа в ней
    struct TextPoint {
        AbstractWidget *widget = nullptr;
        int run = 0;
        int symbol = 0;
    };

    // Строка в порядке чтения окна
    struct OrderedRun {
        AbstractWidget *widget = nullptr;
        int run = 0;
        int line = 0; // Номер визуальной строки окна: строки на одной высоте копируются через табуляцию
    };

    TextPoint anchor;                     // Где выделение начато
    TextPoint focus;                      // Где оно сейчас кончается
    int clicksCount = 1;                  // Каким щелчком начато: 1 - символы, 2 - слова, 3 - строки
    TextPoint firstStart;                 // Слово или строка щелчка: протяжка его не укорачивает
    TextPoint firstEnd;
    bool isDragging = false;
    bool isStartedThisClick = false;
    std::map<const AbstractWidget*, std::vector<std::pair<int, int>>> ranges; // Выделенные символы по строкам виджетов

    // Строки окна в порядке дерева виджетов, как текст страницы в браузере: родитель, затем дети по порядку, в виджете - как
    // нарисованы. Строка, центр которой ниже или выше полосы предыдущей, начинает новую визуальную строку
    std::vector<OrderedRun> orderedRuns(AbstractWidget *root);
    // Пересчитать выделенные символы и перерисовать затронутые виджеты
    void recompute();
};

} // namespace vgui

#endif // TEXTSELECTION_H
