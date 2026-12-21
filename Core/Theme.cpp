#include <VisorGUI/Core/Theme.h>


namespace vgui {


// Текущая тема
Theme &theme() {
    static Theme currentTheme;
    return currentTheme;
}


// Тёмная тема: значения по умолчанию
Theme Theme::dark() {
    return Theme();
}


// Светлая тема: тёплая бумага, тёмный текст, синий акцент
Theme Theme::light() {
    glm::ivec3 ink = {45, 43, 40};
    glm::ivec3 muted = {122, 115, 104};
    glm::ivec3 accent = {47, 92, 170};

    Theme result;
    result.windowBackground = Pixel(251, 249, 245);
    result.windowTitleBackground = Pixel(238, 234, 226);
    result.windowTitleText = ink;
    result.windowBorder = Pixel(214, 207, 196);
    result.scroller = Pixel(205, 198, 187);
    result.scrollerHover = Pixel(170, 163, 152);
    result.border = Pixel(214, 207, 196);
    result.labelText = ink;
    result.buttonBackground = {255, 255, 255};
    result.buttonBackgroundHover = {240, 236, 228};
    result.buttonBackgroundPressed = {225, 219, 208};
    result.buttonText = ink;
    result.buttonTextHover = accent;
    result.buttonTextPressed = {95, 90, 82};
    result.sliderLine = Pixel(214, 207, 196);
    result.sliderArrow = Pixel(150, 143, 132);
    result.inputBackground = Pixel(255, 255, 255);
    result.inputText = ink;
    result.inputSelection = Pixel(190, 210, 245);
    result.inputCaret = Pixel(47, 111, 223);
    result.switchText = ink;
    result.switchTextOff = muted;
    result.switchBackground = {232, 227, 218};
    result.checkBoxImageTint = {0.33f, 0.31f, 0.29f};
    result.comboBackground = {255, 255, 255};
    result.comboItem = {251, 249, 245};
    result.comboItemAlternate = {244, 241, 235};
    result.comboItemActive = {222, 233, 251};
    result.comboText = ink;
    result.popupBackground = Pixel(255, 253, 249, 252);
    result.popupHighlight = Pixel(222, 233, 251);
    result.popupText = ink;
    result.popupTextActive = {47, 111, 223};
    result.popupBorder = Pixel(205, 198, 186);
    result.toolTipBackground = Pixel(58, 54, 49, 242);
    result.toolTipText = {245, 242, 236};
    result.toolTipBorder = Pixel(58, 54, 49);
    result.progressBackground = Pixel(228, 222, 212);
    result.progressFill = Pixel(47, 111, 223);
    return result;
}


} // namespace vgui
