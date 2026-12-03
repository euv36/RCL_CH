#pragma once

#include "self_mask.hpp"
#include "distance.hpp"
#include "gate_cluster.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

#include <opencv2/core.hpp>

namespace camera_cpp {

enum class PixelColorOrder { RGB, BGR };

// Адаптивная область игрового поля. Цвет поверхности оценивается отдельно
// от цветов ворот; target pixels разрешены внутри покрытия и в узкой полосе
// за его границей, чтобы не обрезать ворота на борту.
struct FieldRegionParams {
    bool enabled = false;
    int boundary_margin_px = 24;
    float min_coverage = 0.12F;
    float max_coverage = 0.92F;
    int a_search_min = 96;
    int a_search_max = 127;
    int a_tolerance = 10;
    int b_tolerance = 16;
};

struct FieldRegionDiagnostics {
    bool enabled = false;
    bool valid = true;
    float coverage = 0.0F;
    int lab_a_mode = -1;
    int lab_b_mode = -1;
    int boundary_margin_px = 0;
    const char* reason = "disabled";
    int candidate_pixels = 0;
    int processing_width = 0;
    int processing_height = 0;
    const char* color_order = "unknown";
};

struct GateThreshold {
    int l_min = 0;
    int l_max = 255;
    int a_min = 0;
    int a_max = 255;
    int b_min = 0;
    int b_max = 255;
    bool configured = false;
};

struct GateFragment {
    cv::Rect bbox{};
    cv::Point2f centroid{};
    int area_px = 0;
};

struct GateTrackResult {
    bool enabled = false;
    bool found = false;
    bool held = false;
    float angle_deg = 0.0F;
    float radius_px = 0.0F;
    float dist_cm = 0.0F;
    bool dist_reliable = false;
    cv::Rect bbox{};
    std::vector<GateFragment> fragments; // All field-filtered colour components, before grouping.
    cv::Mat mask;
};

struct TrackInput {
    const cv::Mat* portrait_rgb = nullptr; // Legacy name; byte order is color_order.
    PixelColorOrder color_order = PixelColorOrder::RGB;
    FieldRegionParams field_region{};
    std::array<GateThreshold, 3> thresholds{};
    SelfMask self_mask{};
    std::array<std::optional<cv::Point2f>, 3> previous_positions{};
};

struct TrackStageTimes {
    float cvt_ms = 0.0F;
    float field_region_ms = 0.0F;
    float mask_ms = 0.0F;
    float cc_ms = 0.0F;
    float cluster_ms = 0.0F;
    float total_ms = 0.0F;
};

class TrackingEngine {
public:
    std::array<GateTrackResult, 3> track(const TrackInput& input);
    TrackStageTimes last_stage_ms() const noexcept;
    const FieldRegionDiagnostics& last_field_region() const noexcept;
    const cv::Mat& field_candidate_mask() const noexcept;
    std::size_t cache_footprint_bytes() const noexcept;
    // Диагностический доступ к кэшированной маске компонента ворот.
    // Содержимое переиспользуется между кадрами и действительно до следующего вызова track().
    const cv::Mat& component_mask(std::size_t slot) const noexcept;

private:
    void reset_gate_state();
    cv::Mat lab_;
    cv::Mat lab_small_;
    cv::Mat small_a_;
    cv::Mat small_b_;
    cv::Mat field_a_candidates_;
    cv::Mat field_ab_mode_mask_;
    cv::Mat field_surface_mask_;
    cv::Mat field_candidate_mask_;
    cv::Mat field_cleanup_kernel_;
    cv::Mat field_margin_kernel_;
    int cached_field_margin_px_ = -1;
    cv::Mat keep_mask_;
    std::array<cv::Mat, 3> raw_masks_;
    std::array<cv::Mat, 3> filtered_masks_;
    std::array<cv::Mat, 3> component_masks_;
    // connectedComponentsWithStats outputs and component lists are reused per frame.
    std::array<cv::Mat, 3> label_buffers_;
    std::array<cv::Mat, 3> stat_buffers_;
    std::array<cv::Mat, 3> centroid_buffers_;
    std::array<std::vector<GateComponent>, 3> component_buffers_;
    TrackStageTimes last_times_;
    FieldRegionDiagnostics last_field_region_{};
    std::array<DistanceEstimator, 3> distance_estimators_{};
    std::array<GateStability, 3> stability_{};
    std::array<cv::Rect, 3> last_bbox_{};
    std::array<cv::Point2f, 3> last_position_{};
    std::array<bool, 3> has_last_position_{};
    std::array<float, 3> last_dist_cm_{};
};

std::array<GateTrackResult, 3> track_gates(TrackInput in);

} // namespace camera_cpp
