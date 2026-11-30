# Plan: adaptive field ROI and fragment preservation

**Date:** 2026-11-23  
**Status:** source increment implemented; Python field fixtures pass; host dependency-available C++ suite passes; OpenCV/Pi runtime build and live test still blocked/unverified.  
**Architecture approval:** user approved calibrated fisheye Ray-LUT + fragment-preserving multi-hypothesis gate detection and explicitly authorized implementation on 2026-11-23.

## 1. User-visible problem

The fisheye view includes walls and room/background outside the field boards. Gate colour pixels can be near or partially beyond the green carpet boundary. Searching all pixels creates false candidates from the room; a tight carpet mask can cut off visible gate edges.

User annotations for the only available samples today:

- frame 1: blue gate upper-left;
- frame 2: blue gate upper-right;
- frame 3: yellow gate left and blue gate right.

G1/G2 IDs are not assigned by colour or image side. G3 remains the ball and is not changed.

## 2. Scope of this increment

1. Detect the current field/carpet surface in the incoming frame using a sampled OpenCV 8-bit Lab mode.
2. Validate that the resulting field mask has plausible coverage; fail closed when no field surface is detected or coverage is outside configured bounds.
3. Expand the field mask by 24 pixels at 640×360 (scale with input resolution) to retain gate fragments at the board perimeter.
4. Apply that region mask before connected-component extraction.
5. Preserve every connected colour fragment before the legacy clusterer in `GateTrackResult.fragments`.
6. Publish additive diagnostics and fragments in Pi status JSON without removing existing keys.
7. Draw the field boundary and raw fragments on the PC UI.

This is an initial detection-enabling function, not the completed gate geometry detector.

## 3. Parameters (not gate colours)

- Downsample Lab to 1/4 for mode estimation.
- Candidate Lab A prior: 96..127.
- Estimate B mode within A mode ±4.
- Full mask: L 20..245; A mode ±10 with upper value capped at 127; B mode ±16.
- Morphology open and close: ellipse 3×3.
- Plausible field coverage: 0.12..0.92.
- Search margin: 24 working pixels at 640×360.

These are field-surface priors derived from the three supplied images; they are not RGB/HSV/LAB gate-colour defaults. G1/G2 thresholds continue to be calibrated from the actual gate surface in the PC UI. Lighting and field colour changes require live verification.

## 4. Contracts

- Pi V4L2 frame byte order is explicitly BGR; PC UI frame byte order is explicitly RGB.
- Existing gate status keys (`found`, `held`, `angle`, `r_px`, `area`, `dist_cm`, etc.) remain.
- New additive status keys:
  - root `field_region`: `enabled`, `valid`, `state`, `coverage`, `lab_a_mode`, `lab_b_mode`, `boundary_margin_px`;
  - root `vision_timing_ms`: color conversion, field mask, mask, connected components, cluster, total;
  - root `performance`: average FPS, minimum inter-frame FPS, inter-frame ms, previous cycle ms, vision processing ms, estimated missed frame periods, RSS MB, CPU percentage;
  - each `gates.{id}`: `fragments[]` and `fragment_count`; each fragment has `x/y/w/h/area_px/cx/cy`.
- When field detection is invalid, gate candidate masks are cleared and gate tracking is reset; no stale `held` gate is published from an invalid field frame.

## 5. Files changed

- `src/vision/tracking.hpp/.cpp`
- `src/pi_camera/service_main.cpp`
- `src/laptop/opencv_app.hpp/.cpp`
- `tests/vision/tracking_test.cpp`
- `tests/data/gate_field_samples/*`
- `tools/evaluate_field_region_samples.py`
- Spec/plan/task ledger/verification/deploy and agent instructions.

## 6. TDD and validation

C++ regression source contains:

- a BGR synthetic frame with a coloured gate crossing the carpet edge;
- an identical coloured distractor outside the wall/field edge, which must be rejected;
- fail-closed behaviour when no green field is present;
- all fragments retained before grouping;
- 100-frame cache-footprint stability for the active field-mask path.

The C++ OpenCV regression could not be compiled in this build container because OpenCV development headers/libs and libzmq are absent. It must run in the Pi build or another matching OpenCV toolchain before this increment can be called fully verified.

Python sample evaluator:

```bash
python tools/evaluate_field_region_samples.py --json
python -m py_compile tools/evaluate_field_region_samples.py
```

Observed results at 640×360:

| Frame | Field coverage | Blue ROI retention | Yellow ROI retention | Outer corners |
|---|---:|---:|---:|---:|
| 1 | 48.289% | 100% | n/a | 0% |
| 2 | 52.393% | 100% | n/a | 0% |
| 3 | 50.344% | 100% | 97.225% | 0% |

These metrics use approximate user annotations and broad diagnostic HSV filters; they are not pixel-perfect ground truth or full gate detector precision/recall.

Dependency-available host build: GCC 14.2, CMake 3.31.6, C++20, `-Wall -Wextra -Wpedantic`, 75/75 build steps; CTest 23 passed, 1 expected skip, 0 failed. OpenCV/Pi service/UI targets were not compiled. clang-tidy is unavailable. No Raspberry Pi or live camera was accessed.

## 7. Camera optimization pass

- Cache 3×3 cleanup and margin dilation kernels instead of recreating them every frame.
- Reuse `connectedComponentsWithStats` label/stat/centroid matrices in `TrackingEngine`.
- Reuse per-slot `GateComponent` vectors.
- Keep downsampled Lab prior estimation at 1/4 size.
- Compute desktop diagnostic Canny edges at half resolution and reuse mats.
- Expose field/per-stage/process performance metrics in Pi JSON.

No claim of FPS improvement is made until measurements on Raspberry Pi 4 using the same resolution, FourCC, lighting and gate sample sequence.

## 8. Review findings / known limits

- The field mask currently relies on Lab field-surface priors; strong lighting changes or a different carpet may invalidate the prior. Fail-closed is intentional.
- The 24 px band can admit pixels just outside the boards near the perimeter. Three samples show 0% accepted pixels in the four 30×30 corners; the rest of outside-wall ROI requires live inspection.
- Existing `saved_gates.json` stores historical values from a different lighting/scene. The user must recalibrate G1/G2 from solid interior gate patches before assessing live fragment detections.
- Legacy clusterer still produces the current aggregate `found/angle`; multi-hypothesis geometric fitting is not implemented.
- No ray-LUT or physical gate width/height fitting is implemented in this slice.
- Independent external code reviewer is not available in this execution. A self-review report is provided; the independent review gate remains open.

## 9. Acceptance on the training field

1. Build `camera_service` with the Pi `pi-release` preset.
2. Run in foreground with `--no-serial`.
3. Confirm JSON `field_region.valid=true`, `state=active`, coverage close to the observed 0.48..0.52 range under similar setup, and `boundary_margin_px=24` at 640×360.
4. Recalibrate G1 and G2 using clean interior patches of the physical goal surfaces; keep G3 unchanged.
5. Inspect orange per-fragment boxes and JSON `fragments`; inspect green aggregate result separately.
6. Confirm background behind each board is not producing fragments; confirm both gate colors at both image sides are preserved.
7. Run a sustained test for at least 30 seconds (preferably several minutes) and record average/minimum FPS, p95/p99 latency, stage times, CPU, RSS, dropped periods, temperature/throttling and gate quality.
8. If the region mask cuts a gate or accepts a wall object, capture diagnostics by reading the overlay/logs available today; adjust one field-mask parameter only with a new regression assertion.

## 10. Next feature slices

1. Camera calibration file contract and calibration identity (resolution, crop, rotation, resize, device id).
2. Intrinsic/distortion calibration and calibrated pixel-to-ray LUT + valid ray mask.
3. Physical goal model and candidate generation using all preserved fragments.
4. Geometric boundary/centre fitting and ambiguity scoring.
5. Multi-hypothesis association and tracking through occlusion.
6. Observed/reconstructed/predicted/ambiguous state plus calibrated confidence/uncertainty.

---

## 2026-11-26 Addendum — M2 `field-roi`

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Status:** AWAITING PLAN APPROVAL. Implementation is not authorized until this addendum is approved. The parent plan's sections 1–10 remain historical evidence and are not rewritten.

> **2026-11-26 completion note:** the user approved this addendum and chose native/inline execution. Tasks 1–6 were executed; host build and CTest 38/38 passed. Evidence: `TASKS_LOG.md` and `docs/VERIFICATION.md`, M2 section dated 2026-11-26. The AWAITING PLAN APPROVAL line above records the pre-approval state.

**Spec:** `docs/superpowers/specs/2026-11-25-m2-field-roi.md` — APPROVED 2026-11-26, SHA-256 `A33D1E103D3D3E79B120C0E27871C88903A8CD20F9A1F5846ED5C6B4B135D58E`.

**Goal:** Fix the OpenCV 5 histogram-layout defect that produces `field_surface_not_found`, add the approved diagnostics and invalid-input fail-closed behaviour, and prove field/edge-fragment behaviour with host tests.

**Architecture:** Keep the existing Lab-prior field algorithm and all thresholds unchanged. Isolate histogram validation/reading in a small `vision/lab_histogram` seam, make `TrackingEngine` distinguish malformed histograms from valid-empty results, add additive diagnostics through C++ and optional Pi JSON fields, and cover the contract with targeted host tests.

**Tech Stack:** C++20, OpenCV 5.0.0 host build, existing CMake/CTest, ZeroMQ status path.

**Baseline:** current host CTest is 37 tests, 36 pass, 1 fail — only `tracking` at `tracking_test.cpp:177` (`field_diag.valid`). Task 1 must turn that test GREEN. No Pi, camera, V4L2, service, serial, motor or firmware action is authorized by this plan.

### Global Constraints

- Do not change `a_search_min`, `a_search_max`, `a_tolerance`, `b_tolerance`, `min_coverage`, `max_coverage`, default `boundary_margin_px`, or the 45 cm gate width.
- Preserve fail-closed: invalid ROI means empty gate masks, no fragments, no held/stale gates.
- Preserve the M1 boundary: PC-local field diagnostics are never published as Pi operational truth.
- Do not add dependencies, pixel dumps, speculative options, or a fake mask.
- New Pi JSON fields are optional; old JSON and wrong types must not invalidate the whole status.
- Do not overwrite `saved_gates.json`, `imgui.ini`, `FIX_LOG.md`, historical plans, or the three smoke JPEGs.
- Active tree has no `.git`; do not initialize a repository or create commits.
- Host commands use `C:\msys64\ucrt64\bin` and `C:\msys64\usr\bin` on `PATH`; build directory is `C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1`.
- Pi runtime, FPS, thermal, ASan/UBSan and clang-tidy remain separate, unverified work.

### Review Focus

These are the input classes most likely to break a caller and are pinned to the named task tests:

1. `calcHist` returns `1×256` on OpenCV 5, but future/other versions may return `256×1`, malformed, or non-contiguous data — Task 1.
2. A null/empty/non-3-channel frame after a valid frame currently leaves stale `valid=true` diagnostics and held gates — Task 2.
3. BGR/RGB, 640×360/720×1280, and gain changes must not silently alter modes, coverage, or the margin — Task 4.
4. A missing real-JPEG fixture must fail, not be skipped — Task 3.
5. Old Pi JSON, new JSON, and wrong-typed new fields must parse without crashing or discarding valid existing fields — Task 5.

---

### Task 1: Histogram contract seam and `TrackingEngine` integration

**Files:**
- Create: `src/vision/lab_histogram.hpp`
- Create: `src/vision/lab_histogram.cpp`
- Create: `tests/vision/lab_histogram_test.cpp`
- Modify: `src/vision/tracking.cpp` — replace the anonymous `histogram_mode` and update A/B result handling
- Modify: `src/CMakeLists.txt` — add `vision/lab_histogram.cpp` to `camera_vision_cv`; add CTest target `lab_histogram`

**Interfaces:**
- Consumes: `cv::Mat` from OpenCV; existing `calcHist` call.
- Produces:
  ```cpp
  namespace camera_cpp {
  struct HistogramModeResult { bool contract_valid = false; int mode = -1; };
  HistogramModeResult histogram_mode_from_histogram(const cv::Mat& histogram, int low, int high);
  HistogramModeResult histogram_mode(const cv::Mat& channel, const cv::Mat& mask, int low, int high);
  }
  ```
- `contract_valid=false` means malformed OpenCV output; `contract_valid=true, mode=-1` means a valid histogram with no positive bin in `[low, high]`.

- [ ] **Step 1: Write the failing histogram contract test**

Add `tests/vision/lab_histogram_test.cpp`:

```cpp
#include "vision/lab_histogram.hpp"
#include "../test_checks.hpp"
#include <opencv2/core.hpp>

int main() {
    cv::Mat row = cv::Mat::zeros(1, 256, CV_32F);
    row.at<float>(0, 110) = 5.0F;
    row.at<float>(0, 111) = 7.0F;
    row.at<float>(0, 112) = 6.0F;

    const auto row_result = camera_cpp::histogram_mode_from_histogram(row, 96, 127);
    CAMERA_TEST_CHECK(row_result.contract_valid);
    CAMERA_TEST_CHECK(row_result.mode == 111);

    cv::Mat column = row.reshape(1, 256);
    const auto column_result = camera_cpp::histogram_mode_from_histogram(column, 96, 127);
    CAMERA_TEST_CHECK(column_result.contract_valid);
    CAMERA_TEST_CHECK(column_result.mode == 111);

    const auto zero_result = camera_cpp::histogram_mode_from_histogram(
        cv::Mat::zeros(1, 256, CV_32F), 96, 127);
    CAMERA_TEST_CHECK(zero_result.contract_valid);
    CAMERA_TEST_CHECK(zero_result.mode == -1);

    const auto bad_range_result = camera_cpp::histogram_mode_from_histogram(
        row, 200, 300);
    CAMERA_TEST_CHECK(!bad_range_result.contract_valid);

    const auto short_result = camera_cpp::histogram_mode_from_histogram(
        cv::Mat::zeros(1, 255, CV_32F), 96, 127);
    CAMERA_TEST_CHECK(!short_result.contract_valid);

    const auto u8_result = camera_cpp::histogram_mode_from_histogram(
        cv::Mat::zeros(1, 256, CV_8U), 96, 127);
    CAMERA_TEST_CHECK(!u8_result.contract_valid);

    cv::Mat wide = cv::Mat::zeros(1, 512, CV_32F);
    const cv::Mat non_continuous = wide.colRange(0, 256);
    CAMERA_TEST_CHECK(!non_continuous.isContinuous());
    const auto slice_result = camera_cpp::histogram_mode_from_histogram(
        non_continuous, 96, 127);
    CAMERA_TEST_CHECK(!slice_result.contract_valid);

    cv::Mat channel(64, 64, CV_8U, cv::Scalar(110));
    cv::Mat full_mask(64, 64, CV_8U, cv::Scalar(255));
    const auto channel_result = camera_cpp::histogram_mode(channel, full_mask, 96, 127);
    CAMERA_TEST_CHECK(channel_result.contract_valid);
    CAMERA_TEST_CHECK(channel_result.mode == 110);

    const auto zero_mask_result = camera_cpp::histogram_mode(
        channel, cv::Mat::zeros(64, 64, CV_8U), 96, 127);
    CAMERA_TEST_CHECK(zero_mask_result.contract_valid);
    CAMERA_TEST_CHECK(zero_mask_result.mode == -1);

    const auto empty_mask_result = camera_cpp::histogram_mode(
        channel, cv::Mat(), 96, 127);
    CAMERA_TEST_CHECK(empty_mask_result.contract_valid);
    CAMERA_TEST_CHECK(empty_mask_result.mode == -1);
}
```

- [ ] **Step 2: Add the test target and verify RED**

In `src/CMakeLists.txt`, next to the existing `kCameraCppTrackingTest` target, add:

```cmake
add_executable(kCameraCppLabHistogramTest ../tests/vision/lab_histogram_test.cpp)
target_link_libraries(kCameraCppLabHistogramTest PRIVATE camera_vision_cv)
add_test(NAME lab_histogram COMMAND kCameraCppLabHistogramTest)
```

Run:

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;C:\msys64\usr\bin;" + $env:PATH
cmake --build C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 --target kCameraCppLabHistogramTest --parallel 2
ctest --test-dir C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 -R '^lab_histogram$' --output-on-failure
```

Expected: compile fails because `vision/lab_histogram.hpp` does not exist.

- [ ] **Step 3: Implement the histogram seam**

`src/vision/lab_histogram.hpp`:

```cpp
#pragma once
#include <opencv2/core.hpp>

namespace camera_cpp {

struct HistogramModeResult {
    bool contract_valid = false;
    int mode = -1;
};

HistogramModeResult histogram_mode_from_histogram(const cv::Mat& histogram, int low, int high);
HistogramModeResult histogram_mode(const cv::Mat& channel, const cv::Mat& mask, int low, int high);

} // namespace camera_cpp
```

`src/vision/lab_histogram.cpp`:

```cpp
#include "vision/lab_histogram.hpp"

#include <opencv2/imgproc.hpp>

namespace camera_cpp {

HistogramModeResult histogram_mode_from_histogram(const cv::Mat& histogram, int low, int high) {
    if (low < 0 || high >= 256 || low > high) return {};
    if (histogram.empty() || histogram.dims != 2 || histogram.total() != 256 ||
        histogram.type() != CV_32F || !histogram.isContinuous() ||
        (histogram.rows != 1 && histogram.cols != 1)) {
        return {};
    }

    const float* bins = histogram.ptr<float>(0);
    int best = -1;
    float best_count = 0.0F;
    for (int value = low; value <= high; ++value) {
        if (bins[value] > best_count) {
            best_count = bins[value];
            best = value;
        }
    }
    return {true, best};
}

HistogramModeResult histogram_mode(const cv::Mat& channel, const cv::Mat& mask, int low, int high) {
    if (channel.empty()) return {};
    if (mask.empty()) return {true, -1};

    const int hist_size = 256;
    const float range[] = {0.0F, 256.0F};
    const float* ranges[] = {range};
    const int channels[] = {0};
    cv::Mat histogram;
    cv::calcHist(&channel, 1, channels, mask, histogram, 1, &hist_size, ranges,
                 true, false);
    return histogram_mode_from_histogram(histogram, low, high);
}

} // namespace camera_cpp
```

Add `vision/lab_histogram.cpp` to the `camera_vision_cv` source list. Remove the anonymous `histogram_mode` from `tracking.cpp` and include `vision/lab_histogram.hpp`.

- [ ] **Step 4: Integrate A/B results and reasons**

In the field path of `tracking.cpp`, replace the two integer-mode calls with `HistogramModeResult` checks. Use this decision order:

```cpp
const auto a_result = histogram_mode(small_a, field_a_candidates, 96, 127);
if (!a_result.contract_valid) {
    last_field_region_.valid = false;
    last_field_region_.reason = "field_surface_histogram_invalid";
    // release field masks, return fail-closed
} else if (a_result.mode < 0) {
    last_field_region_.valid = false;
    last_field_region_.reason = "field_surface_not_found";
    // release field masks, return fail-closed
}
```

Apply the same two-way distinction to the B histogram. Do not collapse malformed and valid-empty into `field_surface_not_found`.

- [ ] **Step 5: Strengthen the existing T1 field assertions**

In `tracking_test.cpp`, after the existing field-region assertions (around line 186), add:

```cpp
const cv::Mat& candidate = field_engine.field_candidate_mask();
CAMERA_TEST_CHECK(candidate.at<uchar>(165, 26) == 0);

const cv::Rect distractor(12, 135, 28, 60);
const cv::Rect real_gate(62, 130, 58, 72);
bool real_gate_fragment = false;
for (const auto& fragment : field_result[0].fragments) {
    CAMERA_TEST_CHECK((fragment.bbox & distractor).area() == 0);
    if ((fragment.bbox & real_gate).area() > 0) real_gate_fragment = true;
}
CAMERA_TEST_CHECK(real_gate_fragment);
```

This checks `field_candidate_mask()` and the `fragments` list, not `result.mask`, which is built only inside the final bbox.

- [ ] **Step 6: Verify GREEN and the existing tracking test**

Run:

```powershell
cmake --build C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 --target kCameraCppLabHistogramTest kCameraCppTrackingTest --parallel 2
ctest --test-dir C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 -R '^(lab_histogram|tracking)$' --output-on-failure
```

Expected: both pass; `tracking` is now GREEN; no threshold changed.

- [ ] **Step 7: Checkpoint full suite**

Run the full host CTest:

```powershell
ctest --test-dir C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 --output-on-failure
```

Expected: 38/38 pass (37 baseline + `lab_histogram`), 0 failures.

---

### Task 2: Diagnostics, invalid-input reset, stale-state and coverage tests

**Files:**
- Modify: `src/vision/tracking.hpp` — add diagnostic fields and private `reset_gate_state()`
- Modify: `src/vision/tracking.cpp` — populate fields, reset on invalid input, clear masks
- Modify: `tests/vision/tracking_test.cpp` — metadata, invalid-input, stale-state and coverage tests

**Interfaces:**
- Consumes: Task 1 `HistogramModeResult`; existing `FieldRegionDiagnostics`.
- Produces: `FieldRegionDiagnostics::candidate_pixels`, `processing_width`, `processing_height`, `color_order`; `TrackingEngine::reset_gate_state()`.

- [ ] **Step 1: Write the failing diagnostics and invalid-input tests**

In `tracking_test.cpp`, after the existing field regression, add:

```cpp
void test_field_diagnostics_metadata() {
    cv::Mat scene = synthetic_field_with_boundary_gate();
    TrackingEngine engine;
    TrackInput input;
    input.portrait_rgb = &scene;
    input.color_order = PixelColorOrder::BGR;
    input.field_region.enabled = true;
    input.field_region.boundary_margin_px = 24;
    input.thresholds[0] = threshold_for_rgb(cv::Vec3b(116, 158, 191));

    engine.track(input);
    const auto diag = engine.last_field_region();
    CAMERA_TEST_CHECK(diag.valid);
    CAMERA_TEST_CHECK(diag.candidate_pixels > 0);
    CAMERA_TEST_CHECK(diag.processing_width == 160);
    CAMERA_TEST_CHECK(diag.processing_height == 90);
    CAMERA_TEST_CHECK(std::string(diag.color_order) == "BGR");
}

void test_invalid_input_after_valid_frame() {
    cv::Mat scene = synthetic_field_with_boundary_gate();
    TrackingEngine engine;
    TrackInput field_input;
    field_input.portrait_rgb = &scene;
    field_input.color_order = PixelColorOrder::BGR;
    field_input.field_region.enabled = true;
    field_input.field_region.boundary_margin_px = 24;
    field_input.thresholds[0] = threshold_for_rgb(cv::Vec3b(116, 158, 191));
    engine.track(field_input);
    CAMERA_TEST_CHECK(engine.last_field_region().valid);

    TrackInput invalid = field_input;
    invalid.portrait_rgb = nullptr;
    const auto results = engine.track(invalid);
    const auto diag = engine.last_field_region();
    CAMERA_TEST_CHECK(!diag.valid);
    CAMERA_TEST_CHECK(std::string(diag.reason) == "invalid_input");
    CAMERA_TEST_CHECK(diag.candidate_pixels == 0);
    CAMERA_TEST_CHECK(diag.processing_width == 0);
    CAMERA_TEST_CHECK(diag.processing_height == 0);
    CAMERA_TEST_CHECK(engine.field_candidate_mask().empty());
    CAMERA_TEST_CHECK(engine.component_mask(0).empty());
    CAMERA_TEST_CHECK(results[0].fragments.empty());
    CAMERA_TEST_CHECK(!results[0].held);
}
```

Add the same invalid-input assertion for `cv::Mat empty;` and `cv::Mat gray(360, 640, CV_8UC1, cv::Scalar(80));` by pointing `invalid.portrait_rgb` at each. Add one case with `invalid.field_region.enabled = false`: expect `valid=true`, `reason="disabled"`, and an empty field mask.

- [ ] **Step 2: Write the failing stale-state and coverage tests**

Add:

```cpp
void test_invalid_roi_clears_held_gate_on_same_engine() {
    cv::Mat field_scene = synthetic_field_with_boundary_gate();
    // Pure grey wall: no A-range candidates, so the ROI fails with
    // field_surface_not_found; the gate-coloured wall case is covered by T2.
    cv::Mat wall(360, 640, CV_8UC3, cv::Scalar(80, 80, 80));

    TrackingEngine engine;
    TrackInput input;
    input.color_order = PixelColorOrder::BGR;
    input.field_region.enabled = true;
    input.field_region.boundary_margin_px = 24;
    input.thresholds[0] = threshold_for_rgb(cv::Vec3b(116, 158, 191));

    std::array<GateTrackResult, 3> found{};
    for (int i = 0; i < 3; ++i) {
        input.portrait_rgb = &field_scene;
        found = engine.track(input);
    }
    CAMERA_TEST_CHECK(engine.last_field_region().valid);
    CAMERA_TEST_CHECK(found[0].found || found[0].held);

    input.portrait_rgb = &wall;
    const auto cleared = engine.track(input);
    CAMERA_TEST_CHECK(!engine.last_field_region().valid);
    CAMERA_TEST_CHECK(std::string(engine.last_field_region().reason) ==
                      "field_surface_not_found");
    CAMERA_TEST_CHECK(cleared[0].fragments.empty());
    CAMERA_TEST_CHECK(!cleared[0].found);
    CAMERA_TEST_CHECK(!cleared[0].held);
}

void test_field_coverage_bounds() {
    TrackInput input;
    input.color_order = PixelColorOrder::BGR;
    input.field_region.enabled = true;
    input.thresholds[0] = threshold_for_rgb(cv::Vec3b(116, 158, 191));

    cv::Mat low(360, 640, CV_8UC3, cv::Scalar(18, 18, 18));
    cv::ellipse(low, cv::Point(320, 180), cv::Size(40, 30), 0, 0, 360,
                cv::Scalar(102, 153, 145), cv::FILLED);
    TrackingEngine low_engine;
    input.portrait_rgb = &low;
    low_engine.track(input);
    CAMERA_TEST_CHECK(!low_engine.last_field_region().valid);
    CAMERA_TEST_CHECK(std::string(low_engine.last_field_region().reason) ==
                      "field_surface_coverage_out_of_range");

    cv::Mat high(360, 640, CV_8UC3, cv::Scalar(102, 153, 145));
    TrackingEngine high_engine;
    input.portrait_rgb = &high;
    high_engine.track(input);
    CAMERA_TEST_CHECK(!high_engine.last_field_region().valid);
    CAMERA_TEST_CHECK(std::string(high_engine.last_field_region().reason) ==
                      "field_surface_coverage_out_of_range");
}
```

- [ ] **Step 3: Verify RED**

Run:

```powershell
cmake --build C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 --target kCameraCppTrackingTest --parallel 2
ctest --test-dir C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 -R '^tracking$' --output-on-failure
```

Expected: compile errors for missing diagnostic fields, or assertion failures for stale diagnostics/masks.

- [ ] **Step 4: Add fields and reset helper**

In `tracking.hpp`, add to `FieldRegionDiagnostics`:

```cpp
int candidate_pixels = 0;
int processing_width = 0;
int processing_height = 0;
const char* color_order = "unknown";
```

Add private:

```cpp
void reset_gate_state();
```

Implement it in `tracking.cpp` by moving the existing per-slot reset logic (currently repeated in the invalid-field branch) into one function. For all three slots it must clear `stability_`, `distance_estimators_`, `has_last_position_`, `last_position_`, `last_dist_cm_`, and `last_bbox_`, release `raw_masks_`, `filtered_masks_`, and `component_masks_`, and clear `component_buffers_`. After invalid input, `component_mask(slot)` must be empty and no stale fragment mask may survive.

- [ ] **Step 5: Populate diagnostics and handle invalid input before early return**

Before the early return for null/empty/non-3-channel input:

```cpp
last_field_region_ = FieldRegionDiagnostics{};
last_field_region_.enabled = input.field_region.enabled;
last_field_region_.valid = !input.field_region.enabled;
last_field_region_.reason = input.field_region.enabled ? "invalid_input" : "disabled";
field_surface_mask_.release();
field_candidate_mask_.release();
field_a_candidates_.release();
field_ab_mode_mask_.release();
reset_gate_state();
return results;
```

On a valid 3-channel frame:

- set `last_field_region_.color_order` to `"BGR"` or `"RGB"` from `input.color_order`;
- after the downscale, set `processing_width` / `processing_height` to the resized Lab dimensions;
- after `inRange(A, 96, 127)`, set `candidate_pixels = cv::countNonZero(field_a_candidates)`;
- on `enabled=false`, clear the field masks as well as setting `valid=true` / `reason="disabled"`; do not leave a stale candidate mask.

- [ ] **Step 6: Verify GREEN**

Run the same targeted command. Expected: all tracking assertions pass, including the new diagnostics, invalid-input, stale-state and coverage cases.

---

### Task 3: Real JPEG fixture regression

**Files:**
- Modify: `src/CMakeLists.txt` — add `CAMERA_TEST_DATA_DIR` compile definition for `kCameraCppTrackingTest`
- Modify: `tests/vision/tracking_test.cpp` — add real-JPEG test
- Do not modify: `tests/data/gate_field_samples/*`

**Interfaces:**
- Consumes: `TrackingEngine`, `threshold_for_rgb`, `CAMERA_TEST_DATA_DIR`.
- Produces: T6 regression coverage for the three approved smoke JPEGs.

- [ ] **Step 1: Add the real-JPEG fixture test**

In `tracking_test.cpp`, add `<opencv2/imgcodecs.hpp>` and:

```cpp
void test_real_field_fixtures() {
    struct Fixture {
        const char* name;
        float expected_coverage;
    };
    const Fixture fixtures[] = {
        {"field_01_blue_gate_upper_left.jpg", 0.482895F},
        {"field_02_blue_gate_upper_right.jpg", 0.523932F},
        {"field_03_two_gates_left_right.jpg", 0.503437F},
    };

    for (const auto& fixture : fixtures) {
        const std::string path =
            std::string(CAMERA_TEST_DATA_DIR) + "/gate_field_samples/" + fixture.name;
        const cv::Mat source = cv::imread(path, cv::IMREAD_COLOR);
        CAMERA_TEST_CHECK(!source.empty());

        cv::Mat frame;
        cv::resize(source, frame, cv::Size(640, 360), 0, 0, cv::INTER_AREA);

        TrackingEngine engine;
        TrackInput input;
        input.portrait_rgb = &frame;
        input.color_order = PixelColorOrder::BGR;
        input.field_region.enabled = true;
        input.field_region.boundary_margin_px = 24;
        input.thresholds[0] = threshold_for_rgb(cv::Vec3b(116, 158, 191));

        engine.track(input);
        const auto diag = engine.last_field_region();
        CAMERA_TEST_CHECK(diag.valid);
        CAMERA_TEST_CHECK(std::string(diag.reason) == "active");
        CAMERA_TEST_CHECK(std::abs(diag.lab_a_mode - 116) <= 1);
        CAMERA_TEST_CHECK(std::abs(diag.lab_b_mode - 154) <= 1);
        CAMERA_TEST_CHECK(std::abs(diag.coverage - fixture.expected_coverage) <= 0.02F);
        CAMERA_TEST_CHECK(diag.boundary_margin_px == 24);

        const cv::Mat& mask = engine.field_candidate_mask();
        CAMERA_TEST_CHECK(!mask.empty());
        const cv::Rect corners[] = {
            {0, 0, 30, 30}, {610, 0, 30, 30},
            {0, 330, 30, 30}, {610, 330, 30, 30},
        };
        for (const auto& corner : corners) {
            const float accepted =
                static_cast<float>(cv::countNonZero(mask(corner))) / 900.0F;
            CAMERA_TEST_CHECK(accepted <= 0.05F);
        }
    }
}
```

- [ ] **Step 2: Wire the fixture path**

In `src/CMakeLists.txt`, add to `kCameraCppTrackingTest`:

```cmake
target_compile_definitions(kCameraCppTrackingTest PRIVATE
  CAMERA_TEST_DATA_DIR="${PROJECT_SOURCE_DIR}/tests/data")
```

- [ ] **Step 3: Verify GREEN (regression guard)**

Build/run:

```powershell
cmake --build C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 --target kCameraCppTrackingTest --parallel 2
ctest --test-dir C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 -R '^tracking$' --output-on-failure
```

Expected: pass after Task 1/2. This test is a regression guard: the original pre-fix field path already failed at `tracking_test.cpp:177` with `field_surface_not_found`; the new fixture test pins the real-JPEG values. Missing/unreadable JPEG must abort via `CAMERA_TEST_CHECK(!source.empty())`, not skip.

---

### Task 4: BGR/RGB parity, scale/rotation and gain envelope

**Files:**
- Modify: `tests/vision/tracking_test.cpp` — add parity, transform and gain tests
- No production threshold changes.

**Interfaces:**
- Consumes: `synthetic_field_with_boundary_gate`, real fixtures, `TrackingEngine`.
- Produces: T7–T9 regression coverage through production `TrackingEngine`.

- [ ] **Step 1: Add the parity regression test**

```cpp
void test_bgr_rgb_parity() {
    cv::Mat bgr = synthetic_field_with_boundary_gate();
    cv::Mat rgb;
    cv::cvtColor(bgr, rgb, cv::COLOR_BGR2RGB);

    TrackingEngine bgr_engine;
    TrackingEngine rgb_engine;
    TrackInput input;
    input.field_region.enabled = true;
    input.field_region.boundary_margin_px = 24;
    input.thresholds[0] = threshold_for_rgb(cv::Vec3b(116, 158, 191));

    input.portrait_rgb = &bgr;
    input.color_order = PixelColorOrder::BGR;
    bgr_engine.track(input);
    input.portrait_rgb = &rgb;
    input.color_order = PixelColorOrder::RGB;
    rgb_engine.track(input);

    const auto bgr_diag = bgr_engine.last_field_region();
    const auto rgb_diag = rgb_engine.last_field_region();
    CAMERA_TEST_CHECK(bgr_diag.valid);
    CAMERA_TEST_CHECK(rgb_diag.valid);
    CAMERA_TEST_CHECK(bgr_diag.lab_a_mode == rgb_diag.lab_a_mode);
    CAMERA_TEST_CHECK(bgr_diag.lab_b_mode == rgb_diag.lab_b_mode);
    CAMERA_TEST_CHECK(std::abs(bgr_diag.coverage - rgb_diag.coverage) <= 0.0001F);
    CAMERA_TEST_CHECK(cv::norm(bgr_engine.field_candidate_mask(),
                               rgb_engine.field_candidate_mask(),
                               cv::NORM_INF) == 0.0);
}
```

- [ ] **Step 2: Add the scale/rotation regression test**

```cpp
void test_scale_and_rotation_consistency() {
    cv::Mat bgr = synthetic_field_with_boundary_gate();
    cv::Mat rgb;
    cv::cvtColor(bgr, rgb, cv::COLOR_BGR2RGB);

    cv::Mat rotated;
    cv::rotate(rgb, rotated, cv::ROTATE_90_COUNTERCLOCKWISE);
    cv::Mat portrait;
    cv::resize(rotated, portrait, cv::Size(720, 1280), 0, 0, cv::INTER_LINEAR);

    TrackingEngine base_engine;
    TrackingEngine portrait_engine;
    TrackInput input;
    input.field_region.enabled = true;
    input.field_region.boundary_margin_px = 24;
    input.thresholds[0] = threshold_for_rgb(cv::Vec3b(116, 158, 191));

    input.portrait_rgb = &bgr;
    input.color_order = PixelColorOrder::BGR;
    base_engine.track(input);
    input.portrait_rgb = &portrait;
    input.color_order = PixelColorOrder::RGB;
    portrait_engine.track(input);

    const auto base_diag = base_engine.last_field_region();
    const auto portrait_diag = portrait_engine.last_field_region();
    CAMERA_TEST_CHECK(base_diag.valid);
    CAMERA_TEST_CHECK(portrait_diag.valid);
    CAMERA_TEST_CHECK(base_diag.lab_a_mode == portrait_diag.lab_a_mode);
    CAMERA_TEST_CHECK(base_diag.lab_b_mode == portrait_diag.lab_b_mode);
    CAMERA_TEST_CHECK(portrait_diag.boundary_margin_px == 48);
    CAMERA_TEST_CHECK(std::abs(base_diag.coverage - portrait_diag.coverage) <= 0.02F);
}
```

- [ ] **Step 3: Add the gain/channel regression test**

```cpp
void test_gain_and_channel_envelope() {
    const char* files[] = {
        "field_01_blue_gate_upper_left.jpg",
        "field_02_blue_gate_upper_right.jpg",
        "field_03_two_gates_left_right.jpg",
    };
    for (const char* name : files) {
        const std::string path =
            std::string(CAMERA_TEST_DATA_DIR) + "/gate_field_samples/" + name;
        const cv::Mat source = cv::imread(path, cv::IMREAD_COLOR);
        CAMERA_TEST_CHECK(!source.empty());
        cv::Mat base;
        cv::resize(source, base, cv::Size(640, 360), 0, 0, cv::INTER_AREA);

        auto check_frame = [](const cv::Mat& frame) {
            TrackingEngine engine;
            TrackInput input;
            input.portrait_rgb = &frame;
            input.color_order = PixelColorOrder::BGR;
            input.field_region.enabled = true;
            input.field_region.boundary_margin_px = 24;
            input.thresholds[0] = threshold_for_rgb(cv::Vec3b(116, 158, 191));
            engine.track(input);
            const auto diag = engine.last_field_region();
            CAMERA_TEST_CHECK(diag.valid);
            CAMERA_TEST_CHECK(diag.coverage >= 0.40F);
            CAMERA_TEST_CHECK(diag.coverage <= 0.60F);
        };

        for (float gain : {0.8F, 1.2F}) {
            cv::Mat gained;
            base.convertTo(gained, -1, gain);
            check_frame(gained);
        }

        std::vector<cv::Mat> channels;
        cv::split(base, channels);
        for (int channel : {0, 2}) {
            for (float gain : {0.9F, 1.1F}) {
                std::vector<cv::Mat> modified = channels;
                cv::Mat scaled;
                modified[channel].convertTo(scaled, -1, gain);
                modified[channel] = scaled;
                cv::Mat changed;
                cv::merge(modified, changed);
                check_frame(changed);
            }
        }
    }
}
```

- [ ] **Step 4: Verify GREEN**

Run:

```powershell
cmake --build C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 --target kCameraCppTrackingTest --parallel 2
ctest --test-dir C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 -R '^tracking$' --output-on-failure
```

Expected: all pass after Task 1/2; if any parity assertion fails, fix the production defect rather than weakening the assertion.

---

### Task 5: Pi JSON fields and M1 parser compatibility

**Files:**
- Modify: `src/pi_camera/service_main.cpp` — publish optional fields
- Modify: `src/laptop/status_panel_client.hpp` — add optional fields
- Modify: `src/laptop/status_panel_client.cpp` — parse optional fields
- Modify: `tests/laptop/status_panel_client_test.cpp` — new/old/wrong-type JSON cases

**Interfaces:**
- Consumes: `FieldRegionDiagnostics` fields from Task 2.
- Produces: optional `PiFieldRegionStatus` fields:
  ```cpp
  std::optional<int> candidate_pixels;
  std::optional<int> processing_width;
  std::optional<int> processing_height;
  std::optional<std::string> color_order;
  ```

- [ ] **Step 1: Write the failing parser tests**

Add cases to `status_panel_client_test.cpp`:

- new payload: `candidate_pixels=123`, `processing_width=160`, `processing_height=90`, `color_order="BGR"`; expect all fields present and equal.
- old payload without the four fields; expect `present=true`, existing fields parsed, new fields `nullopt`, status valid.
- wrong types: `candidate_pixels:"123"`, `processing_width:-1`, `processing_height:0`, `color_order:42`; expect new fields `nullopt`, existing `coverage` still parsed, status valid.
- `color_order="RGB"` accepted; `color_order="bgr"` and `color_order="RGB "` rejected as `nullopt`.

- [ ] **Step 2: Verify RED**

```powershell
cmake --build C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 --target kCameraCppStatusPanelClientTest --parallel 2
ctest --test-dir C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 -R '^status_panel_client$' --output-on-failure
```

Expected: compile errors for missing fields or failed assertions.

- [ ] **Step 3: Add optional fields and parser helper**

In `status_panel_client.hpp`, add the four optional fields to `PiFieldRegionStatus`.

In `status_panel_client.cpp`, add:

```cpp
std::optional<std::string> read_optional_string(const nlohmann::json& obj, const char* key) {
    const auto it = obj.find(key);
    if (it == obj.end() || !it->is_string()) return std::nullopt;
    return it->get<std::string>();
}
```

Parse:

```cpp
field.candidate_pixels = read_optional_int(*field_region, "candidate_pixels", 0,
                                            std::numeric_limits<int>::max());
field.processing_width = read_optional_int(*field_region, "processing_width", 1,
                                           std::numeric_limits<int>::max());
field.processing_height = read_optional_int(*field_region, "processing_height", 1,
                                            std::numeric_limits<int>::max());
const auto order = read_optional_string(*field_region, "color_order");
if (order && (*order == "BGR" || *order == "RGB")) field.color_order = order;
```

Wrong type or out-of-range values must yield `nullopt`; they must not clear `field.present` or other parsed fields.

- [ ] **Step 4: Publish fields from `service_main.cpp`**

In the existing `status["field_region"]` object builder, add:

```cpp
status["field_region"]["candidate_pixels"] = field_diag.candidate_pixels;
status["field_region"]["processing_width"] = field_diag.processing_width;
status["field_region"]["processing_height"] = field_diag.processing_height;
status["field_region"]["color_order"] = field_diag.color_order;
```

Use the same local `FieldRegionDiagnostics` variable already used for the existing fields.

- [ ] **Step 5: Verify GREEN and service compile**

```powershell
cmake --build C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 --target kCameraCppStatusPanelClientTest camera_service --parallel 2
ctest --test-dir C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 -R '^status_panel_client$' --output-on-failure
```

Expected: parser test passes; `camera_service` compiles with the new fields. If the host toolchain excludes the service target, record that fact and rely on the parser test plus a later separately-authorized Pi build.

---

### Task 6: Full host verification and documentation

**Files:**
- Modify: `docs/VERIFICATION.md` — record actual commands/results
- Modify: `TASKS_LOG.md` — append the M2 implementation entry
- Do not modify: historical plan sections 1–10, `saved_gates.json`, `imgui.ini`, `FIX_LOG.md`

**Interfaces:**
- Consumes: all prior tasks.
- Produces: final host evidence and explicit unverified categories.

- [ ] **Step 1: Build all host targets**

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;C:\msys64\usr\bin;" + $env:PATH
$env:CAMERA_CPP_TOOLCHAIN_PREFIX = "C:/msys64/ucrt64"
cmake --build C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 --parallel 2
```

Expected: success, no new warnings.

- [ ] **Step 2: Run targeted tests**

```powershell
ctest --test-dir C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 -R '^(tracking|lab_histogram|status_panel_client)$' --output-on-failure
```

Expected: all pass.

- [ ] **Step 3: Run full CTest and Python smoke evaluator**

```powershell
ctest --test-dir C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 --output-on-failure
python tools\evaluate_field_region_samples.py --json
```

Expected: CTest 0 failures; Python evaluator `passed: true`. Record the actual test count; do not hardcode a count.

- [ ] **Step 4: Update verification docs**

Append to `docs/VERIFICATION.md` and `TASKS_LOG.md`:

- dates and exact commands;
- actual CTest count/results;
- targeted test names;
- Python evaluator result;
- statement that Pi/OpenCV 4.10 runtime, live camera, FPS, thermal, ASan/UBSan and clang-tidy were **not** run;
- statement that the known `tracking` RED is now GREEN only on the verified host build.

- [ ] **Step 5: Final self-check**

- [ ] No threshold, coverage bound, margin default or 45 cm width changed.
- [ ] `field_surface_histogram_invalid` and `field_surface_not_found` are distinct.
- [ ] Invalid input clears masks and held state.
- [ ] Real JPEG fixtures are loaded through production `TrackingEngine`.
- [ ] BGR/RGB and 640×360/720×1280 tests run through production `TrackingEngine`.
- [ ] Old Pi JSON remains valid; wrong-typed fields do not invalidate the status.
- [ ] No Pi/SSH/camera/runtime action was performed.
- [ ] No commit or repository initialization was performed.

**Plan approval:** AWAITING USER APPROVAL. Do not start implementation before explicit approval of this addendum. After approval, choose subagent-driven or native execution.
