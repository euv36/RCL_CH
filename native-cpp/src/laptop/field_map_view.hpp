#pragma once

#include "laptop/field_map_layout.hpp"
#include "laptop/field_map_model.hpp"

#include <opencv2/core.hpp>

namespace camera_cpp::laptop {

// Draws a read-only metric field map. It never mutates profile or pose.
void render_field_map(cv::Mat& canvas,
                     const robot_pose::FieldGeometryProfile& profile,
                     const FieldMapModel& model,
                     const FieldMapLayout& layout,
                     bool preview_only = false);

} // namespace camera_cpp::laptop
