#ifndef CAMERA_CPP_LAPTOP_OPENCV_UI_LAYOUT_HPP
#define CAMERA_CPP_LAPTOP_OPENCV_UI_LAYOUT_HPP

#include <algorithm>
#include <array>
#include <cmath>

#include "laptop/cv_widgets.hpp"

namespace camera_cpp::laptop {

inline constexpr std::array<const char*, 11> kTopButtonLabels = {
    "BITMAP", "L", "A", "B", "PAUSE", "CAM SET", "FIELD MAP", "BIND", "POS", "HSV", "INFO"};
inline constexpr std::array<int, 11> kTopButtonWidths = {82, 36, 36, 36, 64, 85, 92, 62, 46, 56, 52};

inline std::array<CvRect, 11> top_button_rects() {
    std::array<CvRect, 11> buttons{};
    int x = 20;
    for (std::size_t i = 0; i < buttons.size(); ++i) {
        buttons[i] = {x, 10, kTopButtonWidths[i], 34};
        x += kTopButtonWidths[i] + 6;
    }
    return buttons;
}

// LAB-слайдеры: три канала в колонках, min/max отдельными рядами.
inline std::array<CvRect, 6> bottom_slider_rects() {
    std::array<CvRect, 6> sliders{};
    for (int i = 0; i < 6; ++i) {
        sliders[i] = {30 + (i / 2) * 350, 660 + (i % 2) * 30, 260, 12};
    }
    return sliders;
}

struct UiLayout {
    CvRect preview_left{20, 60, 468, 520};
    CvRect preview_right{500, 60, 468, 520};
    CvRect pc_ui{1000, 10, 265, 60};
    CvRect source{1000, 76, 169, 34};
    CvRect connect{1175, 76, 90, 34};
    CvRect pi{1000, 118, 265, 220};
    CvRect gate{1000, 344, 265, 80};
    CvRect log{1000, 430, 265, 154};
    CvRect error{1000, 590, 265, 52};
    int pi_last_baseline = 318;
};

inline UiLayout compute_ui_layout() {
    return {};
}

// Единый transform логического canvas 1280x720 -> окно с letterbox.
struct DisplayTransform {
    int view_w = 1280;
    int view_h = 720;
    int canvas_w = 1280;
    int canvas_h = 720;
    double scale = 1.0;
    int offset_x = 0;
    int offset_y = 0;
};

inline DisplayTransform compute_display_transform(int view_w, int view_h) {
    DisplayTransform t;
    t.view_w = view_w > 0 ? view_w : t.canvas_w;
    t.view_h = view_h > 0 ? view_h : t.canvas_h;
    t.scale = std::min(static_cast<double>(t.view_w) / t.canvas_w,
                       static_cast<double>(t.view_h) / t.canvas_h);
    if (t.scale <= 0.0) t.scale = 1.0;
    const int scaled_w = static_cast<int>(std::lround(t.canvas_w * t.scale));
    const int scaled_h = static_cast<int>(std::lround(t.canvas_h * t.scale));
    t.offset_x = (t.view_w - scaled_w) / 2;
    t.offset_y = (t.view_h - scaled_h) / 2;
    return t;
}

// Переводит координаты окна в координаты canvas; false для полос letterbox.
inline bool display_to_canvas(const DisplayTransform& t, int& x, int& y) {
    const int scaled_w = static_cast<int>(std::lround(t.canvas_w * t.scale));
    const int scaled_h = static_cast<int>(std::lround(t.canvas_h * t.scale));
    if (x < t.offset_x || y < t.offset_y || x >= t.offset_x + scaled_w ||
        y >= t.offset_y + scaled_h) {
        return false;
    }
    x = std::clamp(static_cast<int>((x - t.offset_x) / t.scale), 0, t.canvas_w - 1);
    y = std::clamp(static_cast<int>((y - t.offset_y) / t.scale), 0, t.canvas_h - 1);
    return true;
}

} // namespace camera_cpp::laptop

#endif
