#include "tracking.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>

#include <opencv2/imgproc.hpp>
#include <opencv2/opencv.hpp>

#include "gate_cluster.hpp"
#include "lab_histogram.hpp"

namespace camera_cpp {
namespace {

float elapsed_ms(std::chrono::steady_clock::time_point start, std::chrono::steady_clock::time_point end) {
    return std::chrono::duration<float, std::milli>(end - start).count();
}

cv::Vec3b threshold_lower(const GateThreshold& threshold) {
    return cv::Vec3b(static_cast<unsigned char>(threshold.l_min),
                     static_cast<unsigned char>(threshold.a_min),
                     static_cast<unsigned char>(threshold.b_min));
}

cv::Vec3b threshold_upper(const GateThreshold& threshold) {
    return cv::Vec3b(static_cast<unsigned char>(threshold.l_max),
                     static_cast<unsigned char>(threshold.a_max),
                     static_cast<unsigned char>(threshold.b_max));
}

const std::array<cv::Vec3b, 3> kTrackColors{
    cv::Vec3b{255, 255, 0},
    cv::Vec3b{0, 128, 255},
    cv::Vec3b{255, 128, 0},
};

int scaled_boundary_margin(int configured, cv::Size size) {
    if (configured <= 0 || size.width <= 0 || size.height <= 0) return 0;
    // Pi processing frame is 640x360. The PC UI rotates and scales this to a
    // 720x1280 portrait view, so use the long side to preserve the same scene
    // margin under that 2x display scale.
    const float scale = static_cast<float>(std::max(size.width, size.height)) / 640.0F;
    return std::max(1, cvRound(static_cast<float>(configured) * scale));
}

} // namespace

// Полный трекинг трёх ворот за кадр: Lab -> маски -> компоненты -> кластеры.
// Буферы движка переиспользуются между кадрами, лишняя память не аллоцируется.
std::array<GateTrackResult, 3> TrackingEngine::track(const TrackInput& input) {
    const auto total_start = std::chrono::steady_clock::now();
    TrackStageTimes times{};
    std::array<GateTrackResult, 3> results{};
    last_times_ = {};

    if (input.portrait_rgb == nullptr || input.portrait_rgb->empty() || input.portrait_rgb->channels() != 3) {
        last_field_region_ = FieldRegionDiagnostics{};
        last_field_region_.enabled = input.field_region.enabled;
        last_field_region_.valid = !input.field_region.enabled;
        last_field_region_.reason = input.field_region.enabled ? "invalid_input" : "disabled";
        field_surface_mask_.release();
        field_candidate_mask_.release();
        field_a_candidates_.release();
        field_ab_mode_mask_.release();
        reset_gate_state();
        last_times_ = times;
        return results;
    }

    const auto cvt_start = std::chrono::steady_clock::now();
    const int lab_conversion = input.color_order == PixelColorOrder::BGR
        ? cv::COLOR_BGR2Lab : cv::COLOR_RGB2Lab;
    cv::cvtColor(*input.portrait_rgb, lab_, lab_conversion);
    const auto cvt_end = std::chrono::steady_clock::now();
    times.cvt_ms = elapsed_ms(cvt_start, cvt_end);

    const cv::Size size = input.portrait_rgb->size();
    last_field_region_ = FieldRegionDiagnostics{};
    last_field_region_.enabled = input.field_region.enabled;
    last_field_region_.valid = !input.field_region.enabled;
    last_field_region_.reason = input.field_region.enabled ? "not_evaluated" : "disabled";
    last_field_region_.color_order = input.color_order == PixelColorOrder::BGR ? "BGR" : "RGB";
    if (input.field_region.enabled) {
        const auto field_start = std::chrono::steady_clock::now();
        const int small_width = std::max(64, size.width / 4);
        const int small_height = std::max(36, size.height / 4);
        cv::resize(lab_, lab_small_, cv::Size(small_width, small_height), 0.0, 0.0, cv::INTER_AREA);
        last_field_region_.processing_width = small_width;
        last_field_region_.processing_height = small_height;
        cv::extractChannel(lab_small_, small_a_, 1);
        cv::extractChannel(lab_small_, small_b_, 2);
        cv::inRange(small_a_, cv::Scalar(input.field_region.a_search_min),
                    cv::Scalar(input.field_region.a_search_max), field_a_candidates_);
        last_field_region_.candidate_pixels = cv::countNonZero(field_a_candidates_);

        const auto a_result = histogram_mode(small_a_, field_a_candidates_,
                                             input.field_region.a_search_min,
                                             input.field_region.a_search_max);
        int a_mode = a_result.mode;
        int b_mode = -1;
        bool histogram_invalid = !a_result.contract_valid;
        if (!histogram_invalid && a_mode >= 0) {
            cv::inRange(small_a_, cv::Scalar(std::max(0, a_mode - 4)),
                        cv::Scalar(std::min(255, a_mode + 4)), field_ab_mode_mask_);
            const auto b_result = histogram_mode(small_b_, field_ab_mode_mask_, 0, 255);
            histogram_invalid = !b_result.contract_valid;
            if (!histogram_invalid) b_mode = b_result.mode;
        }

        last_field_region_.lab_a_mode = a_mode;
        last_field_region_.lab_b_mode = b_mode;
        if (histogram_invalid) {
            last_field_region_.valid = false;
            last_field_region_.reason = "field_surface_histogram_invalid";
            field_surface_mask_.release();
            field_candidate_mask_.release();
        } else if (a_mode < 0 || b_mode < 0) {
            last_field_region_.valid = false;
            last_field_region_.reason = "field_surface_not_found";
            field_surface_mask_.release();
            field_candidate_mask_.release();
        } else {
            const int a_low = std::max(0, a_mode - std::max(1, input.field_region.a_tolerance));
            // OpenCV 8-bit Lab A=128 is neutral; keep the field prior on the
            // green side of neutral so grey/white walls are not absorbed.
            const int a_high = std::min(127, a_mode + std::max(1, input.field_region.a_tolerance));
            const int b_tolerance = std::max(1, input.field_region.b_tolerance);
            const int b_low = std::max(0, b_mode - b_tolerance);
            const int b_high = std::min(255, b_mode + b_tolerance);
            cv::inRange(lab_, cv::Scalar(20, a_low, b_low),
                        cv::Scalar(245, a_high, b_high), field_surface_mask_);
            if (field_cleanup_kernel_.empty()) {
                field_cleanup_kernel_ = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(3, 3));
            }
            cv::morphologyEx(field_surface_mask_, field_surface_mask_, cv::MORPH_OPEN, field_cleanup_kernel_);
            cv::morphologyEx(field_surface_mask_, field_surface_mask_, cv::MORPH_CLOSE, field_cleanup_kernel_);
            const double coverage = static_cast<double>(cv::countNonZero(field_surface_mask_)) /
                                    static_cast<double>(std::max(1, size.area()));
            last_field_region_.coverage = static_cast<float>(coverage);
            const bool coverage_ok = coverage >= input.field_region.min_coverage &&
                                     coverage <= input.field_region.max_coverage;
            if (!coverage_ok) {
                last_field_region_.valid = false;
                last_field_region_.reason = "field_surface_coverage_out_of_range";
                field_candidate_mask_.release();
            } else {
                const int margin = scaled_boundary_margin(input.field_region.boundary_margin_px, size);
                last_field_region_.boundary_margin_px = margin;
                if (cached_field_margin_px_ != margin || field_margin_kernel_.empty()) {
                    field_margin_kernel_ = cv::getStructuringElement(
                        cv::MORPH_ELLIPSE, cv::Size(margin * 2 + 1, margin * 2 + 1));
                    cached_field_margin_px_ = margin;
                }
                cv::dilate(field_surface_mask_, field_candidate_mask_, field_margin_kernel_);
                last_field_region_.valid = true;
                last_field_region_.reason = "active";
            }
        }
        times.field_region_ms = elapsed_ms(field_start, std::chrono::steady_clock::now());
    } else {
        field_surface_mask_.release();
        field_candidate_mask_.release();
        field_a_candidates_.release();
        field_ab_mode_mask_.release();
        lab_small_.release();
        small_a_.release();
        small_b_.release();
    }

    cv::Mat keep;
    if (input.self_mask.enabled) {
        keep_mask_ = build_keep_mask(size, input.self_mask);
        keep = keep_mask_;
    } else {
        keep_mask_.release();
    }


    const auto mask_start = std::chrono::steady_clock::now();
    if (input.field_region.enabled &&
        (!last_field_region_.valid || field_candidate_mask_.empty())) {
        reset_gate_state();
    }
    for (std::size_t slot = 0; slot < results.size(); ++slot) {
        results[slot].enabled = input.thresholds[slot].configured;
        auto& mask = raw_masks_[slot];
        if (!results[slot].enabled) {
            mask.release();
            filtered_masks_[slot].release();
            component_masks_[slot].release();
            stability_[slot].reset();
            distance_estimators_[slot].reset();
            has_last_position_[slot] = false;
            last_dist_cm_[slot] = 0.0F;
            last_bbox_[slot] = cv::Rect();
            continue;
        }
        cv::inRange(lab_, threshold_lower(input.thresholds[slot]), threshold_upper(input.thresholds[slot]), mask);
        filtered_masks_[slot] = mask;
        if (!keep.empty()) {
            cv::bitwise_and(filtered_masks_[slot], keep, filtered_masks_[slot]);
        }
        if (input.field_region.enabled) {
            if (!last_field_region_.valid || field_candidate_mask_.empty()) {
                filtered_masks_[slot].setTo(cv::Scalar(0));
            } else {
                cv::bitwise_and(filtered_masks_[slot], field_candidate_mask_, filtered_masks_[slot]);
            }
        }
    }
    const auto mask_end = std::chrono::steady_clock::now();
    times.mask_ms = elapsed_ms(mask_start, mask_end);

    const auto cc_start = std::chrono::steady_clock::now();
    for (std::size_t slot = 0; slot < results.size(); ++slot) {
        if (!results[slot].enabled || (input.field_region.enabled && !last_field_region_.valid)) {
            continue;
        }
        const int count = cv::connectedComponentsWithStats(filtered_masks_[slot],
                                                           label_buffers_[slot],
                                                           stat_buffers_[slot],
                                                           centroid_buffers_[slot],
                                                           8,
                                                           CV_32S);
        (void)count;
    }
    const auto cc_end = std::chrono::steady_clock::now();
    times.cc_ms = elapsed_ms(cc_start, cc_end);

    const auto cluster_start = std::chrono::steady_clock::now();
    // Legacy oracle uses integer centers: cx0 = width // 2, cy0 = height // 2.
    const cv::Point2f frame_center(static_cast<float>(size.width / 2),
                                   static_cast<float>(size.height / 2));
    for (std::size_t slot = 0; slot < results.size(); ++slot) {
        if (!results[slot].enabled || (input.field_region.enabled && !last_field_region_.valid)) {
            continue;
        }

        auto& components = component_buffers_[slot];
        components.clear();
        const int rows = stat_buffers_[slot].rows;
        components.reserve(static_cast<std::size_t>(std::max(0, rows - 1)));
        for (int label_index = 1; label_index < rows; ++label_index) {
            const int x = stat_buffers_[slot].at<int>(label_index, cv::CC_STAT_LEFT);
            const int y = stat_buffers_[slot].at<int>(label_index, cv::CC_STAT_TOP);
            const int w = stat_buffers_[slot].at<int>(label_index, cv::CC_STAT_WIDTH);
            const int h = stat_buffers_[slot].at<int>(label_index, cv::CC_STAT_HEIGHT);
            const int area = stat_buffers_[slot].at<int>(label_index, cv::CC_STAT_AREA);
            if (area <= 0 || w <= 0 || h <= 0) {
                continue;
            }
            float center_x = 0.0F;
            float center_y = 0.0F;
            if (centroid_buffers_[slot].depth() == CV_64F) {
                if (centroid_buffers_[slot].channels() == 2) {
                    const cv::Vec2d center = centroid_buffers_[slot].at<cv::Vec2d>(label_index);
                    center_x = static_cast<float>(center[0]);
                    center_y = static_cast<float>(center[1]);
                } else {
                    center_x = static_cast<float>(centroid_buffers_[slot].at<double>(label_index, 0));
                    center_y = static_cast<float>(centroid_buffers_[slot].at<double>(label_index, 1));
                }
            } else if (centroid_buffers_[slot].depth() == CV_32F) {
                if (centroid_buffers_[slot].channels() == 2) {
                    const cv::Vec2f center = centroid_buffers_[slot].at<cv::Vec2f>(label_index);
                    center_x = center[0];
                    center_y = center[1];
                } else {
                    center_x = centroid_buffers_[slot].at<float>(label_index, 0);
                    center_y = centroid_buffers_[slot].at<float>(label_index, 1);
                }
            }
            components.push_back(GateComponent{x, y, w, h, area, center_x, center_y});
            results[slot].fragments.push_back(GateFragment{
                cv::Rect(x, y, w, h), cv::Point2f(center_x, center_y), area
            });
        }

        const auto params = resolve_cluster_params(size.width, size.height);
        // Legacy prefers the last accepted position as the clustering anchor.
        const std::optional<cv::Point2f> previous = input.previous_positions[slot]
            ? input.previous_positions[slot]
            : (has_last_position_[slot] ? std::optional<cv::Point2f>(last_position_[slot]) : std::nullopt);
        const GateObject object = build_gate_object(
            components, params,
            previous ? std::optional<float>(previous->x) : std::nullopt,
            previous ? std::optional<float>(previous->y) : std::nullopt);

        // One update per frame, including empty frames: legacy publishes the
        // last accepted position during the grace period with held=true.
        const GateStabilityResult published = stability_[slot].update(
            object.found, object.cx, object.cy, object.radius, object.area, object.members);
        if (!published.found) {
            continue;
        }

        auto& result = results[slot];
        result.found = true;
        result.held = published.held;
        // Parity with legacy gate_cluster.angle_deg / pi_core::angle_from_center:
        // 0 degrees right, CCW, wrapped into [0, 360). Python `% 360` and the
        // C++ oracle both map negative atan2 results to the positive half circle;
        // without the wrap gates below the center reported negative angles.
        const float raw_angle = std::atan2(frame_center.y - published.cy,
                                           published.cx - frame_center.x) *
                                (180.0F / static_cast<float>(kPi));
        float angle = std::fmod(raw_angle, 360.0F);
        if (angle < 0.0F) angle += 360.0F;
        if (angle >= 360.0F) angle -= 360.0F;
        result.angle_deg = angle;
        result.radius_px = published.radius;
        result.bbox = published.held
            ? last_bbox_[slot]
            : ((object.bbox.w > 0 && object.bbox.h > 0)
                ? cv::Rect(cvRound(object.bbox.x), cvRound(object.bbox.y),
                           cvRound(object.bbox.w), cvRound(object.bbox.h))
                : cv::Rect());
        if (!published.held) {
            last_bbox_[slot] = result.bbox;
            last_position_[slot] = cv::Point2f(published.cx, published.cy);
            has_last_position_[slot] = true;
        }

        // G1/G2 — ворота 60 см, G3 — мяч 42 мм; модель дистанции не откалибрована.
        const float gate_width_cm = object_width_cm(slot);
        if (published.held) {
            // A stale radius must not refresh a reliable distance sample.
            result.dist_cm = last_dist_cm_[slot];
            result.dist_reliable = false;
        } else {
            const DistResult distance = distance_estimators_[slot].update(published.radius,
                                                                      static_cast<float>(size.width),
                                                                      gate_width_cm);
            result.dist_cm = distance.cm;
            result.dist_reliable = distance.reliable;
            last_dist_cm_[slot] = distance.cm;
        }

        if (!published.held) {
            // Переиспользуем буфер маски между кадрами: при первом вызове или
            // при смене размера выделяем память, затем только обнуляем её.
            cv::Mat& component = component_masks_[slot];
            if (component.size() != size || component.type() != CV_8UC1) {
                component.create(size, CV_8UC1);
            }
            component.setTo(cv::Scalar(0));
            if (!result.bbox.empty()) {
                cv::Mat region = filtered_masks_[slot](result.bbox);
                cv::Mat out_region = component_masks_[slot](result.bbox);
                region.copyTo(out_region);
            }
        }
        result.mask = component_masks_[slot];
    }
    const auto cluster_end = std::chrono::steady_clock::now();
    times.cluster_ms = elapsed_ms(cluster_start, cluster_end);

    times.total_ms = elapsed_ms(total_start, std::chrono::steady_clock::now());
    last_times_ = times;
    return results;
}

void TrackingEngine::reset_gate_state() {
    for (std::size_t slot = 0; slot < stability_.size(); ++slot) {
        stability_[slot].reset();
        distance_estimators_[slot].reset();
        has_last_position_[slot] = false;
        last_position_[slot] = cv::Point2f();
        last_dist_cm_[slot] = 0.0F;
        last_bbox_[slot] = cv::Rect();
        raw_masks_[slot].release();
        filtered_masks_[slot].release();
        component_masks_[slot].release();
        component_buffers_[slot].clear();
    }
}

TrackStageTimes TrackingEngine::last_stage_ms() const noexcept {
    return last_times_;
}

const FieldRegionDiagnostics& TrackingEngine::last_field_region() const noexcept {
    return last_field_region_;
}

const cv::Mat& TrackingEngine::field_candidate_mask() const noexcept {
    return field_candidate_mask_;
}

const cv::Mat& TrackingEngine::component_mask(std::size_t slot) const noexcept {
    return component_masks_[slot];
}

std::size_t TrackingEngine::cache_footprint_bytes() const noexcept {
    std::size_t bytes = 0;
    const auto add_mat = [&](const cv::Mat& mat) {
        if (!mat.empty()) {
            bytes += static_cast<std::size_t>(mat.rows) * static_cast<std::size_t>(mat.step);
        }
    };
    add_mat(lab_);
    add_mat(lab_small_);
    add_mat(small_a_);
    add_mat(small_b_);
    add_mat(field_a_candidates_);
    add_mat(field_ab_mode_mask_);
    add_mat(field_surface_mask_);
    add_mat(field_candidate_mask_);
    add_mat(field_cleanup_kernel_);
    add_mat(field_margin_kernel_);
    add_mat(keep_mask_);
    for (const auto& mat : raw_masks_) add_mat(mat);
    for (const auto& mat : filtered_masks_) add_mat(mat);
    for (const auto& mat : component_masks_) add_mat(mat);
    for (const auto& mat : label_buffers_) add_mat(mat);
    for (const auto& mat : stat_buffers_) add_mat(mat);
    for (const auto& mat : centroid_buffers_) add_mat(mat);
    for (const auto& components : component_buffers_) {
        bytes += components.capacity() * sizeof(GateComponent);
    }
    return bytes;
}

std::array<GateTrackResult, 3> track_gates(TrackInput in) {
    static thread_local TrackingEngine engine;
    return engine.track(in);
}

} // namespace camera_cpp
