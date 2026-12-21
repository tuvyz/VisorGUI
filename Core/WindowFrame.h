#ifndef VGUI_WINDOWFRAME_H
#define VGUI_WINDOWFRAME_H

#include <VisorGUI/Core/OpenGL.h>
#include <glm/glm.hpp>


namespace vgui {


// До SDL_Init: окно в настоящих пикселях экрана. Без этого Windows при масштабе экрана больше 100% растягивает картинку программы и
// текст мылится. Окно создавать с флагом SDL_WINDOW_ALLOW_HIGHDPI
void setupWindowHints();


// Кадр целиком - в своём буфере, в окно - одним копированием перед показом. Драйвер NVIDIA при выводе через DXGI (по умолчанию в новых
// драйверах) иногда показывает недорисованный кадр: сцена уже есть, интерфейса ещё нет - интерфейс мигает.
// В цикле: begin(размер окна) - сцена и интерфейс - present() - SDL_GL_SwapWindow
class FrameBuffer {
public:
    ~FrameBuffer();
    // Рисовать дальше в буфер кадра; при смене размера окна он пересоздаётся
    void begin(glm::ivec2 windowSize);
    // Скопировать кадр в окно (буфер 0) и вернуть рисование в окно
    void present();
    // Буфер кадра (чтение готового кадра до present - из него)
    GLuint id() const {return frameBuffer;}

private:
    GLuint frameBuffer = 0;
    GLuint texture = 0;
    glm::ivec2 size{0, 0};
};


} // namespace vgui

#endif // VGUI_WINDOWFRAME_H
