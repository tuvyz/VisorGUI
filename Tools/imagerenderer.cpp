#include <VisorGUI/Tools/imagerenderer.h>
#include <algorithm>
#include <vector>

// Реализация stb_image живёт здесь; если программа собирает её сама, она задаёт VGUI_NO_STB_IMAGE_IMPLEMENTATION
#ifndef VGUI_NO_STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#endif
#include <VisorGUI/Third/stb_image.h>


namespace vgui {

ImageRenderer::ImageRenderer(size_t cacheSize) : cache(cacheSize) {}

ImageRenderer::~ImageRenderer() {}





// Отрисовка изображения
void ImageRenderer::drawImage(Pixel *data, MySize<int> dataSize, glm::ivec2 basePos,
                              const std::wstring& imageResourcePath, int targetHeight, glm::vec2 shiftPercent, glm::vec3 colorFactor) {
    auto texture = getImageTexture(imageResourcePath, targetHeight);

    // Рассчитываем позицию с учетом смещения
    glm::ivec2 imagePos;
    imagePos.x = basePos.x + shiftPercent.x * (texture->width - 1);
    imagePos.y = basePos.y + shiftPercent.y * (texture->height - 1);

    for (int y = 0; y < texture->height; ++y) {
        for (int x = 0; x < texture->width; ++x) {
            int posX = imagePos.x + x;
            int posY = imagePos.y + y;

            if (posX < 0 || posX >= dataSize.width || posY < 0 || posY >= dataSize.height) {
                continue;
            }

            int pixelIndex = y * texture->width + x;
            Pixel& srcPixel = texture->data[pixelIndex];

            int index = posY * dataSize.width + posX;
            Pixel& dstPixel = data[index];

            unsigned char srcAlpha = srcPixel.a;

            // Применяем множители цвета к каждому каналу
            unsigned char modR = static_cast<unsigned char>(srcPixel.r * colorFactor.r);
            unsigned char modG = static_cast<unsigned char>(srcPixel.g * colorFactor.g);
            unsigned char modB = static_cast<unsigned char>(srcPixel.b * colorFactor.b);

            if (srcAlpha > 0) {
                // Рассчитываем новый альфа-канал
                unsigned char newAlpha = srcAlpha + (dstPixel.a * (255 - srcAlpha) / 255);

                if (newAlpha > 0) {  // Избегаем деления на ноль
                    // Рассчитываем новые цвета с учётом новой альфы
                    dstPixel.r = (modR * srcAlpha + dstPixel.r * dstPixel.a * (255 - srcAlpha) / 255) / newAlpha;
                    dstPixel.g = (modG * srcAlpha + dstPixel.g * dstPixel.a * (255 - srcAlpha) / 255) / newAlpha;
                    dstPixel.b = (modB * srcAlpha + dstPixel.b * dstPixel.a * (255 - srcAlpha) / 255) / newAlpha;
                }

                // Устанавливаем новый альфа
                dstPixel.a = newAlpha;
            }
        }
    }
}










// Загружает текстуру изображения, либо возвращает из кэша
std::shared_ptr<ImageTexture> ImageRenderer::getImageTexture(const std::wstring& imageResourcePath, int targetHeight) {
    std::pair<std::wstring, int> cacheKey = {imageResourcePath, targetHeight};
    std::shared_ptr<ImageTexture> texture = cache.get(cacheKey);
    if (texture) {
        return texture;
    }

    std::vector<unsigned char> imageData = platform().loadResource(imageResourcePath);
    int width = 0, height = 0, channels = 0;
    Pixel* srcData = imageData.empty() ? nullptr
                                       : reinterpret_cast<Pixel*>(stbi_load_from_memory(imageData.data(), int(imageData.size()), &width, &height, &channels, 4));
    if (!srcData) {
        // Картинки нет или она не читается - пустое место её размера: из-за значка программа падать не должна
        platform().log("Картинка не загрузилась, вместо неё пусто");
        texture = std::make_shared<ImageTexture>((std::max)(1, targetHeight), (std::max)(1, targetHeight));
        std::fill(texture->data.begin(), texture->data.end(), Pixel(0, 0));
        cache.put(cacheKey, texture);
        return texture;
    }

    int targetWidth = static_cast<int>(static_cast<float>(width) / static_cast<float>(height) * targetHeight);
    texture = std::make_shared<ImageTexture>(targetWidth, targetHeight);
    resizeImage(srcData, width, height, texture->data.data(), targetWidth, targetHeight);  // предполагается, что функция resizeImage изменяет размер изображения

    stbi_image_free(srcData);
    cache.put(cacheKey, texture);
    return texture;
}







// Ресайз изображения со сглаживанием: уменьшение - средним по покрытой области с долями крайних пикселей,
// увеличение - билинейно; цвет усредняется с весом альфы, чтобы прозрачный фон не темнил края
void ImageRenderer::resizeImage(const Pixel* src, int srcWidth, int srcHeight, Pixel* dst, int dstWidth, int dstHeight) {
    // Вклад исходного пикселя в целевой по одной оси
    struct Tap {
        int index;
        float weight;
    };

    // Веса по оси: для каждой целевой координаты - исходные пиксели и их доли, в сумме 1
    auto buildTaps = [](int srcLength, int dstLength) {
        std::vector<std::vector<Tap>> taps(dstLength);
        float scale = float(srcLength) / dstLength;
        for (int d = 0; d < dstLength; ++d) {
            if (scale > 1.0f) {
                float from = d * scale;
                float to = from + scale;
                for (int s = int(from); s < srcLength && s < to; ++s) {
                    float covered = (std::min)(to, float(s + 1)) - (std::max)(from, float(s));
                    if (covered > 0.0f)
                        taps[d].push_back({s, covered / scale});
                }
            } else {
                float center = (d + 0.5f) * scale - 0.5f;
                float clamped = (std::max)(0.0f, (std::min)(center, float(srcLength - 1)));
                int left = int(clamped);
                int right = (std::min)(left + 1, srcLength - 1);
                float fraction = clamped - left;
                taps[d].push_back({left, 1.0f - fraction});
                if (right != left)
                    taps[d].push_back({right, fraction});
            }
        }
        return taps;
    };

    std::vector<std::vector<Tap>> tapsX = buildTaps(srcWidth, dstWidth);
    std::vector<std::vector<Tap>> tapsY = buildTaps(srcHeight, dstHeight);

    for (int y = 0; y < dstHeight; ++y) {
        for (int x = 0; x < dstWidth; ++x) {
            float sumR = 0, sumG = 0, sumB = 0, sumA = 0;
            for (const Tap &tapY : tapsY[y]) {
                for (const Tap &tapX : tapsX[x]) {
                    const Pixel &p = src[tapY.index * srcWidth + tapX.index];
                    float weight = tapX.weight * tapY.weight;
                    float alphaWeight = weight * p.a;
                    sumR += p.r * alphaWeight;
                    sumG += p.g * alphaWeight;
                    sumB += p.b * alphaWeight;
                    sumA += alphaWeight;
                }
            }

            Pixel &out = dst[y * dstWidth + x];
            if (sumA <= 0.0f) {
                out = Pixel(0, 0, 0, 0);
                continue;
            }
            out.r = (unsigned char)(std::min)(255.0f, sumR / sumA + 0.5f);
            out.g = (unsigned char)(std::min)(255.0f, sumG / sumA + 0.5f);
            out.b = (unsigned char)(std::min)(255.0f, sumB / sumA + 0.5f);
            out.a = (unsigned char)(std::min)(255.0f, sumA + 0.5f);
        }
    }
}









// Определение ширины картинки
int ImageRenderer::calculateTargetWidth(const std::wstring& imageResourcePath, int targetHeight) {
    // Загрузка текстуры, если она ещё не загружена
    std::shared_ptr<ImageTexture> texture = getImageTexture(imageResourcePath, targetHeight);

    // Расчёт соотношения сторон
    float aspectRatio = static_cast<float>(texture->width) / static_cast<float>(texture->height);

    // Расчёт целевой ширины
    return static_cast<int>(aspectRatio * targetHeight);
}


} // namespace vgui
