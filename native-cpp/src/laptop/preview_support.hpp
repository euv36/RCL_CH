#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <opencv2/core.hpp>

namespace camera_cpp::laptop {

// Готовые байты RGBA для загрузки в SDL-текстуру предпросмотра.
struct RgbaImage {
    std::vector<std::uint8_t> pixels;
    int width = 0;
    int height = 0;
};

// Прямоугольник вывода картинки внутри окна с сохранением пропорций.
struct PreviewRect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

// Переводит BGR-кадр OpenCV в плотный RGBA-буфер (по 4 байта на пиксель).
RgbaImage bgr_to_rgba(const cv::Mat& bgr);

// Вписывает кадр в окно без обрезки поля зрения, по центру.
PreviewRect fit_rect(int window_w, int window_h, int image_w, int image_h);

// Переводит точку окна предпросмотра (относительно области) в координаты кадра.
// Возвращает false, если точка вне вписанного кадра.
bool preview_point_to_image(const PreviewRect& fitted, int rel_x, int rel_y,
                           int image_w, int image_h, int& out_x, int& out_y);

// Переводит drag-выделение из preview в пиксельный прямоугольник кадра.
// Нормализует направление, добавляет конечный пиксель и обрезает по кадру.
struct SelectionResult {
    bool ok = false;
    cv::Rect rect;
    std::string reason;
};

SelectionResult map_preview_selection(const PreviewRect& fitted, cv::Point start,
                                       cv::Point end, int image_w, int image_h);

} // namespace camera_cpp::laptop
