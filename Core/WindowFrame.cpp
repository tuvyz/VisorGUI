#include <VisorGUI/Core/WindowFrame.h>
#include <SDL.h>
#include <algorithm>


namespace vgui {


// До SDL_Init: окно в настоящих пикселях экрана
void setupWindowHints() {
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
}


FrameBuffer::~FrameBuffer() {
    if (frameBuffer != 0)
        glDeleteFramebuffers(1, &frameBuffer);
    if (texture != 0)
        glDeleteTextures(1, &texture);
}


// Рисовать дальше в буфер кадра; при смене размера окна он пересоздаётся
void FrameBuffer::begin(glm::ivec2 windowSize) {
    windowSize = glm::max(windowSize, glm::ivec2(1));
    if (size != windowSize) {
        if (frameBuffer == 0) {
            glGenFramebuffers(1, &frameBuffer);
            glGenTextures(1, &texture);
        }
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, windowSize.x, windowSize.y, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, frameBuffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
        size = windowSize;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, frameBuffer);
}


// Скопировать кадр в окно одним шагом (обрезка интерфейса на копирование не влияет)
void FrameBuffer::present() {
    glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, frameBuffer);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glBlitFramebuffer(0, 0, size.x, size.y, 0, 0, size.x, size.y, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}


} // namespace vgui
