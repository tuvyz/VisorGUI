#include <VisorGUI/Tools/textselection.h>
#include <VisorGUI/Widgets/abstractwidget.h>
#include <cwctype>


namespace vgui {

namespace {

// Окно виджета: самый верхний предок
AbstractWidget *rootOf(AbstractWidget *widget) {
    while (widget->getParent() != nullptr)
        widget = widget->getParent();
    return widget;
}


// Граница символа, ближайшая к точке строки; x - от левого края строки, пиксели
int nearestSymbol(const SelectableRun &run, int x) {
    int symbolsCount = int(run.text.size());
    for (int symbol = 0; symbol < symbolsCount; ++symbol) {
        if (x < (run.edges[symbol] + run.edges[symbol + 1]) / 2)
            return symbol;
    }
    return symbolsCount;
}


// Расстояние от точки до отрезка [from, to], 0 - внутри
int distanceToSpan(int value, int from, int to) {
    if (value < from)
        return from - value;
    if (value > to)
        return value - to;
    return 0;
}


// Символ слова: двойной щелчок выделяет подряд идущие такие
bool isWordSymbol(wchar_t symbol) {
    static const std::wstring separators = L".,;:!?()[]{}<>\"'«»/\\|=+*&^%$#@~`";
    return !std::iswspace(symbol) && separators.find(symbol) == std::wstring::npos;
}


// Что выделяет щелчок у границы символа symbol: слово (clicks = 2) или вся строка (3); конец не входит. Щелчок за последней буквой слова
// берёт это слово
std::pair<int, int> unitRange(const std::wstring &text, int symbol, int clicks) {
    int symbolsCount = int(text.size());
    if (clicks >= 3 || symbolsCount == 0)
        return {0, symbolsCount};
    int start = (std::min)(symbol, symbolsCount - 1);
    if (!isWordSymbol(text[start]) && start > 0 && isWordSymbol(text[start - 1]))
        --start;
    int end = start + 1;
    if (isWordSymbol(text[start])) {
        while (start > 0 && isWordSymbol(text[start - 1]))
            --start;
        while (end < symbolsCount && isWordSymbol(text[end]))
            ++end;
    }
    return {start, end};
}


// Текст в UTF-8 для буфера обмена (wchar_t в Windows - UTF-16 с суррогатными парами, в Linux - UTF-32)
std::string toUtf8(const std::wstring &text) {
    std::string result;
    for (size_t index = 0; index < text.size(); ++index) {
        uint32_t code = uint32_t(text[index]);
        if (code >= 0xD800 && code <= 0xDBFF && index + 1 < text.size()) {
            uint32_t low = uint32_t(text[index + 1]);
            if (low >= 0xDC00 && low <= 0xDFFF) {
                code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                ++index;
            }
        }
        if (code < 0x80) {
            result += char(code);
        } else if (code < 0x800) {
            result += char(0xC0 | (code >> 6));
            result += char(0x80 | (code & 0x3F));
        } else if (code < 0x10000) {
            result += char(0xE0 | (code >> 12));
            result += char(0x80 | ((code >> 6) & 0x3F));
            result += char(0x80 | (code & 0x3F));
        } else {
            result += char(0xF0 | (code >> 18));
            result += char(0x80 | ((code >> 12) & 0x3F));
            result += char(0x80 | ((code >> 6) & 0x3F));
            result += char(0x80 | (code & 0x3F));
        }
    }
    return result;
}

} // namespace





// Виджет удаляется: выделение с его концом снимается
void TextSelection::forgetWidget(AbstractWidget *widget) {
    ranges.erase(widget);
    if (anchor.widget == widget || focus.widget == widget)
        clear();
}





// Курсор над текстом виджета: номер строки и символа под ним
bool TextSelection::hitWidget(AbstractWidget *widget, glm::ivec2 cursor, int &run, int &symbol) {
    const std::vector<SelectableRun> &runs = widget->getSelectableRuns();
    glm::ivec2 widgetPos = glm::ivec2(widget->getWidgetPos());
    int bestDistance = -1;
    for (int runIndex = 0; runIndex < int(runs.size()); ++runIndex) {
        const SelectableRun &candidate = runs[runIndex];
        int top = widgetPos.y + candidate.position.y;
        if (cursor.y < top || cursor.y >= top + candidate.height)
            continue;
        int left = widgetPos.x + candidate.position.x;
        int distance = distanceToSpan(cursor.x, left, left + candidate.edges.back());
        if (bestDistance >= 0 && distance >= bestDistance)
            continue;
        bestDistance = distance;
        run = runIndex;
        symbol = nearestSymbol(candidate, cursor.x - left);
    }
    return bestDistance >= 0;
}





// Нажатие на текст виджета; clicks - число щелчков подряд (2 - слово, 3 - строка). false - курсор не над текстом
bool TextSelection::begin(AbstractWidget *widget, glm::ivec2 cursor, int clicks) {
    int run = 0;
    int symbol = 0;
    if (!hitWidget(widget, cursor, run, symbol))
        return false;

    anchor = {widget, run, symbol};
    focus = anchor;
    clicksCount = std::clamp(clicks, 1, 3);
    if (clicksCount > 1) {
        std::pair<int, int> unit = unitRange(widget->getSelectableRuns()[run].text, symbol, clicksCount);
        anchor.symbol = unit.first;
        focus.symbol = unit.second;
    }
    firstStart = anchor;
    firstEnd = focus;

    isDragging = true;
    isStartedThisClick = true;
    recompute();
    return true;
}





// Протяжка с зажатой кнопкой: конец выделения - у ближайшего к курсору символа в том же окне, после двойного щелчка - целыми словами,
// после тройного - целыми строками
void TextSelection::dragTo(glm::ivec2 cursor) {
    if (anchor.widget == nullptr)
        return;

    TextPoint best;
    int bestVertical = -1;
    int bestHorizontal = -1;
    int index = -1;
    int bestIndex = -1;
    int firstIndex = -1;
    for (const OrderedRun &ordered : orderedRuns(rootOf(anchor.widget))) {
        ++index;
        if (ordered.widget == firstStart.widget && ordered.run == firstStart.run)
            firstIndex = index;
        const SelectableRun &run = ordered.widget->getSelectableRuns()[ordered.run];
        glm::ivec2 widgetPos = glm::ivec2(ordered.widget->getWidgetPos());
        int top = widgetPos.y + run.position.y;
        int left = widgetPos.x + run.position.x;
        int vertical = distanceToSpan(cursor.y, top, top + run.height - 1);
        int horizontal = distanceToSpan(cursor.x, left, left + run.edges.back());

        // Строка, по высоте которой идёт курсор, важнее близкой по прямой
        bool isBetter = bestVertical < 0 || vertical < bestVertical || (vertical == bestVertical && horizontal < bestHorizontal);
        if (!isBetter)
            continue;
        bestVertical = vertical;
        bestHorizontal = horizontal;
        best = {ordered.widget, ordered.run, nearestSymbol(run, cursor.x - left)};
        bestIndex = index;
    }

    if (best.widget == nullptr)
        return;
    focus = best;
    if (clicksCount > 1 && firstIndex >= 0) {
        std::pair<int, int> unit = unitRange(best.widget->getSelectableRuns()[best.run].text, best.symbol, clicksCount);
        bool isSameRun = bestIndex == firstIndex;
        bool isBefore = bestIndex < firstIndex || (isSameRun && unit.first < firstStart.symbol);
        anchor = isBefore ? firstEnd : firstStart;
        focus.symbol = isBefore ? unit.first : isSameRun ? (std::max)(unit.second, firstEnd.symbol) : unit.second;
    }
    recompute();
}





// Правая кнопка над текстом виджета: по выделенному - выделение остаётся, мимо него - выделяется строка под курсором.
// false - курсор не над текстом
bool TextSelection::selectForMenu(AbstractWidget *widget, glm::ivec2 cursor) {
    int run = 0;
    int symbol = 0;
    if (!hitWidget(widget, cursor, run, symbol))
        return false;
    std::pair<int, int> selected = range(widget, run);
    if (selected.second > selected.first && symbol >= selected.first && symbol <= selected.second)
        return true;
    begin(widget, cursor, 3);
    endDrag();
    return true;
}

// Есть выделенное, и курсор в том же окне, где оно
bool TextSelection::isInWindowAt(glm::ivec2 cursor) const {
    if (isEmpty() || anchor.widget == nullptr)
        return false;
    AbstractWidget *root = rootOf(anchor.widget);
    return detail::isPointInsideRectangle(cursor, root->getWidgetPos(), root->getWidgetSize());
}





// Снять выделение
void TextSelection::clear() {
    anchor = {};
    focus = {};
    isDragging = false;
    std::map<const AbstractWidget*, std::vector<std::pair<int, int>>> previousRanges;
    previousRanges.swap(ranges);
    for (auto &[widget, widgetRanges] : previousRanges)
        const_cast<AbstractWidget*>(widget)->redrawLater();
}





// Выделенные символы строки виджета: [начало, конец), пусто - {0, 0}
std::pair<int, int> TextSelection::range(const AbstractWidget *widget, int run) const {
    auto found = ranges.find(widget);
    if (found == ranges.end() || run < 0 || run >= int(found->second.size()))
        return {0, 0};
    return found->second[run];
}





// Строки окна в порядке дерева виджетов, как текст страницы в браузере: родитель, затем дети по порядку, в виджете - как нарисованы.
// Строка, центр которой ниже или выше полосы предыдущей, начинает новую визуальную строку
std::vector<TextSelection::OrderedRun> TextSelection::orderedRuns(AbstractWidget *root) {
    std::vector<OrderedRun> result;
    int line = 0;
    int previousTop = 0;
    int previousBottom = -1;
    std::function<void(AbstractWidget*)> collect = [&](AbstractWidget *widget) {
        if (!widget->visible())
            return;
        const std::vector<SelectableRun> &runs = widget->getSelectableRuns();
        glm::ivec2 widgetPos = glm::ivec2(widget->getWidgetPos());
        for (int runIndex = 0; runIndex < int(runs.size()); ++runIndex) {
            int top = widgetPos.y + runs[runIndex].position.y;
            int bottom = top + runs[runIndex].height;
            int center = (top + bottom) / 2;
            if (!result.empty() && (center < previousTop || center >= previousBottom))
                ++line;
            previousTop = top;
            previousBottom = bottom;
            result.push_back({widget, runIndex, line});
        }
        for (AbstractWidget *child : widget->getChildren())
            collect(child);
    };
    collect(root);
    return result;
}





// Пересчитать выделенные символы и перерисовать затронутые виджеты
void TextSelection::recompute() {
    std::map<const AbstractWidget*, std::vector<std::pair<int, int>>> previousRanges;
    previousRanges.swap(ranges);

    if (anchor.widget != nullptr && focus.widget != nullptr) {
        std::vector<OrderedRun> ordered = orderedRuns(rootOf(anchor.widget));
        int anchorIndex = -1;
        int focusIndex = -1;
        for (int index = 0; index < int(ordered.size()); ++index) {
            if (ordered[index].widget == anchor.widget && ordered[index].run == anchor.run)
                anchorIndex = index;
            if (ordered[index].widget == focus.widget && ordered[index].run == focus.run)
                focusIndex = index;
        }

        if (anchorIndex >= 0 && focusIndex >= 0) {
            TextPoint start = anchor;
            TextPoint end = focus;
            int startIndex = anchorIndex;
            int endIndex = focusIndex;
            if (focusIndex < anchorIndex || (focusIndex == anchorIndex && focus.symbol < anchor.symbol)) {
                std::swap(start, end);
                std::swap(startIndex, endIndex);
            }
            for (int index = startIndex; index <= endIndex; ++index) {
                AbstractWidget *widget = ordered[index].widget;
                const std::vector<SelectableRun> &runs = widget->getSelectableRuns();
                int run = ordered[index].run;
                int from = index == startIndex ? start.symbol : 0;
                int to = index == endIndex ? end.symbol : int(runs[run].text.size());
                if (to <= from)
                    continue;
                std::vector<std::pair<int, int>> &widgetRanges = ranges[widget];
                widgetRanges.resize(runs.size(), {0, 0});
                widgetRanges[run] = {from, to};
            }
        }
    }

    // Перерисовываются только виджеты, у которых подсветка поменялась
    for (auto &[widget, widgetRanges] : previousRanges) {
        auto found = ranges.find(widget);
        if (found == ranges.end() || found->second != widgetRanges)
            const_cast<AbstractWidget*>(widget)->redrawLater();
    }
    for (auto &[widget, widgetRanges] : ranges) {
        if (previousRanges.count(widget) == 0)
            const_cast<AbstractWidget*>(widget)->redrawLater();
    }
}





// Выделенный текст: строки одной высоты - через табуляцию, разные строки - через перевод строки
std::wstring TextSelection::selectedText() {
    if (ranges.empty() || anchor.widget == nullptr)
        return std::wstring();

    std::wstring result;
    int previousLine = -1;
    for (const OrderedRun &ordered : orderedRuns(rootOf(anchor.widget))) {
        std::pair<int, int> selected = range(ordered.widget, ordered.run);
        if (selected.second <= selected.first)
            continue;
        if (previousLine >= 0)
            result += ordered.line == previousLine ? L"\t" : L"\n";
        result += ordered.widget->getSelectableRuns()[ordered.run].text.substr(selected.first, selected.second - selected.first);
        previousLine = ordered.line;
    }
    return result;
}





// Скопировать выделенное в буфер обмена; false - копировать нечего
bool TextSelection::copyToClipboard() {
    std::wstring text = selectedText();
    if (text.empty())
        return false;
    SDL_SetClipboardText(toUtf8(text).c_str());
    return true;
}

} // namespace vgui
