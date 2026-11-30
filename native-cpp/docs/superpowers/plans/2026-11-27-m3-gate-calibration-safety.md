# M3 Gate Calibration Safety Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make G1/G2 calibration fail-closed: explicit target and selection, reproducible robust sampling, transactional persistence, persistent one-level backup/UNDO, truthful local/Pi status, and no G3 changes.

**Architecture:** Keep `GateStore` as the single committed config source. Add a staged commit API that preserves unknown keys, writes `saved_gates.json.bak` before the live atomic write, and only then commits memory. Keep sampling and status formatting as pure helpers so they can be tested without GUI. Route all camera_ui G1/G2 mutations through the new commit path; keep G3 on its legacy path. Publisher results become reportable; Pi listener commits a whole batch or nothing.

**Tech Stack:** C++20, CMake, OpenCV 5, ZMQ, nlohmann/json, existing `CAMERA_TEST_CHECK` harness. No new dependencies.

**Spec:** `docs/superpowers/specs/2026-11-25-m3-gate-calibration-safety.md` (APPROVED 2026-11-27, SHA-256 `25280CDF098ABEDE229EAA96F217E0C26B09F3A59F2ADF1E945BE0F4BBDAD96B`). The filename uses the M3 package date `2026-11-25`; the document date and approval date are `2026-11-27`. Do not rename the file; this path is the approved artifact.

## Global Constraints

- The spec is the source of truth. Do not change V1 numbers, semantics, schema, or G3 behavior without a new approved spec revision.
- Only G1/G2 are in scope. G3 is the ball: detector, semantics, values, defaults, payload, `SAVE G3`, reset G3 and role G3 stay unchanged and outside acceptance.
- No schema/version change. Preserve unknown root keys, unknown `gates` keys, unknown record keys, and raw malformed slots.
- New UI/Pi paths must not use `upsert()` + `save_atomic()`. Use the transactional commit API.
- Local commit before PUB; backup before live; on any failure memory, live file and backup stay as before. No success status without a successful write.
- PUB is not confirmation. Never display `Pi applied`/`Pi saved`; no ACK/readback is added.
- Fixed values: selection min 8x8 px and area 64; valid pixels >= 32 and >= 60%; per-channel tolerance `max(10, lround(3*1.4826*MAD))`, reject if raw tolerance > 48; save mean of inliers rounded; Lab range L±10/A±15/B±15; reset Lab `{50,90,-20,20,-20,20}`; reset confirmation 3 s; backup `saved_gates.json.bak`.
- Tests use temp paths, injected writer/clock/publish functions and no sleeps. Never create or overwrite real `saved_gates.json`, `saved_gates.json.bak`, `imgui.ini`, `saved_gates` user calibrations or historical plans.
- No Pi/SSH/network/camera/V4L2/service/serial/motor/firmware/runtime-calibration actions. Pi build/runtime is deferred.
- Active tree has no `.git`. Do not run commit commands. Each task ends with a checkpoint: targeted build/test evidence. Append `TASKS_LOG.md` only at the end of the slice; never rewrite existing entries.
- Verification categories stay separate: static, unit, integration/parity, host build, Windows UI runtime, Pi build, hardware camera, robot-level. 24+ FPS is not proven by this plan.
- Host commands (run from the active `native-cpp` directory):

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;C:\msys64\usr\bin;" + $env:PATH
$env:CAMERA_CPP_TOOLCHAIN_PREFIX = "C:/msys64/ucrt64"
cmake --build C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 --target camera_ui camera_laptop_app
ctest --test-dir C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 -R '^(gate_store|atomic_file|preview_support|gate_sampling|gate_status|opencv_app|gate_publisher|color_listener)$' --output-on-failure
ctest --test-dir C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 --output-on-failure
```

The combined regex is valid only after Tasks 2, 4, and 5 add the `gate_sampling`, `gate_status`, and `color_listener` test targets. Before that, run the task-specific regex; a missing CTest target is an error, not a test failure.

## Review Focus

These are the five failure modes most likely to bite a field user; each must be pinned by a test in the owning task:

1. **Stale selection after source/target change.** A selection made on one frame or target must never be applied to another. Test in Task 6.
2. **First save and absent backup.** First save has no backup; UNDO must refuse, not fabricate or delete a gate. Tests in Tasks 1 and 7.
3. **Corrupt/malformed config.** Invalid root/version is read-only; a malformed slot is preserved raw and does not block other slots. Tests in Tasks 1 and 6.
4. **Refused slider/LAB edit that looks saved.** No record means no LAB edit; the UI must show `not calibrated`, not default values as saved. Test in Task 7.
5. **PUB failure masked by local success.** Local success stays visible, but `publish_pending` stays true and no `SENT`/`APPLIED` is claimed. Tests in Tasks 5 and 7.

## File Structure

| Path | Action | Responsibility |
|---|---|---|
| `src/common/gate_store.hpp/.cpp` | modify | checked load, transactional commit, backup, UNDO raw restore, preservation |
| `src/laptop/gate_sampling.hpp/.cpp` | create | pure robust RGB sampling and Lab range |
| `src/laptop/preview_support.hpp/.cpp` | modify | preview selection mapping/normalization/clipping |
| `src/laptop/gate_status.hpp/.cpp` | create | plain `GateUiStatus` + stable status formatter |
| `src/laptop/state.hpp` | modify | `AppState::gate_ui` |
| `src/laptop/opencv_app.hpp/.cpp` | modify | config load, selection/SAVE, LAB/reset/role/UNDO, status render, publish result |
| `src/laptop/gate_publisher.hpp/.cpp` | modify | truthful send/publish bool results |
| `src/pi_camera/color_listener.cpp` | modify | whole-batch validation/commit; no runtime commit on persistence failure |
| `src/CMakeLists.txt` | modify | new sources, links, test targets |
| `tests/common/gate_store_test.cpp` | modify | transaction/backup/load/preservation tests; update old malformed/unknown expectations |
| `tests/laptop/gate_sampling_test.cpp` | create | T4 sampling math and failure reasons |
| `tests/laptop/preview_support_test.cpp` | modify | T3 selection mapping |
| `tests/laptop/gate_status_test.cpp` | create | T17 status tokens/precedence |
| `tests/laptop/opencv_app_test.cpp` | modify | T1/T2/T5/T6–T13/T16/T17 camera_ui behavior |
| `tests/laptop/gate_publisher_test.cpp` | modify | T14 unbound/send result |
| `tests/pi_camera/color_listener_test.cpp` | create | T15 batch/persistence behavior |
| `docs/PC_UI_WORKFLOW.md`, `docs/GATE_FIELD_TEST_RUNBOOK_RU.md`, `docs/VERIFICATION.md`, `docs/ARCHITECTURE.md`, `docs/PC_UI_MIGRATION_NOTES.md`, `docs/DEPLOY.md`, `README.md` | modify | M3 procedure, `.bak`, read-only, verification categories |
| `TASKS_LOG.md` | append only at end | implementation evidence, no history rewrite |

---

### Task 1: Transactional GateStore, backup and UNDO primitives

**Files:**
- Modify: `src/common/gate_store.hpp`, `src/common/gate_store.cpp`
- Modify: `tests/common/gate_store_test.cpp`
- Test: `tests/common/gate_store_test.cpp`

**Interfaces:**
- Consumes: existing `GateColor`, `GateLab`, `GateRecord`, `GateId`, `atomic_write_text`, `read_json_file`.
- Produces:
  - `enum class GateLoadStatus { Ok, Missing, Invalid };`
  - `struct GateLoadReport { GateLoadStatus status; std::string error; std::array<bool,3> invalid_slots; };`
  - `struct GateRecordUpdate { GateId id; GateRecord record; };`
  - `struct GateCommitOptions { bool rotate_backup = true; };`
  - `struct GateCommitResult { bool ok=false; bool backup_created=false; std::string error; };`
  - `using AtomicWriter = std::function<bool(const std::filesystem::path&, std::string_view, std::string*)>;`
  - `explicit GateStore(AtomicWriter writer = {});` (the default argument keeps `GateStore()` source-compatible; no separate default constructor is removed)
  - `GateLoadReport load_checked(const std::filesystem::path& path);`
  - `bool load(const std::string& path);` (compatibility; true only for `Ok`)
  - `GateCommitResult commit_records(std::span<const GateRecordUpdate> updates, GateCommitOptions options = {});`
  - `GateCommitResult commit_record(GateId id, const GateRecord& record, GateCommitOptions options = {});`
  - `std::vector<int> differing_slots(const GateStore& other) const;`
  - `std::optional<nlohmann::json> raw_slot(GateId id) const;`
  - `bool restore_slot_from_raw(GateId id, const nlohmann::json& raw_slot);` (spec §7.3 signature; delegates to the overload below and returns `.ok`)
  - `GateCommitResult restore_slot_from_raw(GateId id, const std::optional<nlohmann::json>& raw_slot);` (plan extension: `nullopt` restores slot absence and the result reports `backup_created`/`error`)
  - `std::filesystem::path backup_path() const;`
  - `bool writable() const;`
  - `const std::filesystem::path& path() const;`

**Semantics:**
- `load_checked` sets `path_`; missing -> `Missing`, writable empty store; invalid JSON/root/version/`gates` type -> `Invalid`, empty store, `writable()==false`; valid version 1 -> materialize valid slots, keep raw malformed slots and unknown `gates` keys, set `invalid_slots[i]`.
- `commit_records`: validate all ids/records; `candidate=root_`; patch only known fields of target slots (rgb, enabled, lab, role, ts), preserving unknown record keys; if live exists read exact bytes and atomically write them to `backup_path()` (unless `rotate_backup==false`), abort on failure; atomically write candidate to live, abort on failure; only then `root_=candidate`. Empty `ts` becomes current local ISO. `role=="unset"` removes the `role` key; ours/opponent writes it. `lab==nullopt` writes JSON null.
- `differing_slots`: compare normalized `gate()` for slots 1..3 (enabled/rgb/lab/role/ts); missing/invalid counts as different. Unknown-only differences do not count.
- `restore_slot_from_raw`: validate target; replace/erase only that raw slot, preserve other slots/root/unknown keys; write live with `rotate_backup=false`; commit memory only on success.
- `save_atomic` remains for compatibility but returns false when `!writable()` and must preserve all `gates` keys (not only 1..3). `upsert` remains but no-ops when not writable; new UI/Pi code does not use it.
- No backup is created on first save (live absent); `backup_created==false`, UNDO unavailable.

- [ ] **Step 1: Add failing load/preservation tests**

Add to `gate_store_test.cpp` (reuse existing `write_file`/`read_json` helpers; add a `read_file` helper returning the exact bytes):

```cpp
const std::string missing = (temp_directory_path() / "m3_missing.json").string();
GateStore store;
auto report = store.load_checked(missing);
CAMERA_TEST_CHECK(report.status == GateLoadStatus::Missing);
CAMERA_TEST_CHECK(store.writable());
CAMERA_TEST_CHECK(!store.gate(GateId::One).has_value());
CAMERA_TEST_CHECK(store.backup_path() == std::filesystem::path{missing + ".bak"});

write_file(corrupt_path, R"({"version":2,"gates":{}})");
report = store.load_checked(corrupt_path);
CAMERA_TEST_CHECK(report.status == GateLoadStatus::Invalid);
CAMERA_TEST_CHECK(!store.writable());
CAMERA_TEST_CHECK(!store.save_atomic());

write_file(malformed_path,
    R"({"version":1,"gates":{"1":{"rgb":"bad"},"4":{"keep":1}},"root_keep":7})");
report = store.load_checked(malformed_path);
CAMERA_TEST_CHECK(report.status == GateLoadStatus::Ok);
CAMERA_TEST_CHECK(report.invalid_slots[0]);
CAMERA_TEST_CHECK(!store.gate(GateId::One).has_value());
CAMERA_TEST_CHECK(store.raw_slot(GateId::One).has_value());
```

Also assert that after a successful commit to G2, the saved JSON still contains `"1":{"rgb":"bad"}` verbatim, `"4":{"keep":1}`, and `"root_keep":7`; and that `save_atomic()` after `upsert` preserves the same keys.

- [ ] **Step 2: Run the test to verify it fails**

Run: `ctest --test-dir <host-build> -R '^gate_store$' --output-on-failure`
Expected: FAIL — `GateLoadStatus`/`load_checked`/`raw_slot` are missing.

- [ ] **Step 3: Implement checked load and raw preservation**

Change `load` to use a new `load_checked`; keep the old bool wrapper. Do not rebuild `root_["gates"]` from only materialized slots. Preserve loaded JSON and materialize valid records for `gate()`. Make `save_atomic` serialize all `gates` keys and refuse read-only stores.

- [ ] **Step 4: Run the test to verify load tests pass**

Run the same command. Expected: PASS for the new load tests; old malformed/unknown-slot expectations may still fail and must be updated in Step 5.

- [ ] **Step 5: Add failing commit/backup/UNDO tests**

Add tests for:
- `test_commit_creates_backup_and_preserves_unknown`: load a valid file, capture exact bytes, commit G1, assert `ok`, `backup_created`, `read_file(backup) == old_bytes`, live has new G1 and unchanged G2/G3/unknown.
- `test_live_write_failure_keeps_state`: injected writer fails only for `saved_gates.json`; commit returns `!ok`; live bytes, backup bytes and `gate()` are unchanged.
- `test_backup_write_failure_aborts`: writer fails only for `.bak`; live and memory unchanged.
- `test_undo_restores_only_target_raw`: make backup/live differ only in G1 (including an unknown record key); `differing_slots` is `{1}`; `restore_slot_from_raw(G1, backup.raw_slot(G1))` restores only G1; G2/G3/root unchanged; backup bytes unchanged. Add a separate `test_spec_bool_restore_overload` that calls the `const nlohmann::json&` overload and checks the bool result plus the same restored slot.
- `test_undo_restores_absent_slot`: backup has no G1, live has G1; restore with `std::nullopt` removes G1 only.
- `test_first_save_has_no_backup_and_undo_is_unavailable`: commit to missing live -> `backup_created=false`, no `.bak`.
- `test_g3_raw_unchanged_by_g1_commit`.

Use this writer seam pattern:

```cpp
GateStore store([&](const std::filesystem::path& p, std::string_view text, std::string* error) {
    if (fail_live && p.filename() == "saved_gates.json") {
        if (error) *error = "injected live failure";
        return false;
    }
    return camera_cpp::atomic_write_text(p, text, error);
});
```

- [ ] **Step 6: Run the new tests to verify they fail**

Run: `ctest --test-dir <host-build> -R '^gate_store$' --output-on-failure`
Expected: FAIL — commit/backup/UNDO methods missing.

- [ ] **Step 7: Implement `commit_records`, `commit_record`, backup and raw restore**

Implement the semantics above. Use `atomic_write_text` through the injected writer; read previous live bytes with `std::ifstream` in binary mode. Do not mutate `root_` until both writes succeed. Update the old tests that expected malformed slots and slot `"4"` to disappear; they must now expect preservation.

- [ ] **Step 8: Run the test and verify all GateStore tests pass**

Run: `ctest --test-dir <host-build> -R '^gate_store$' --output-on-failure`
Expected: PASS.

- [ ] **Step 9: Checkpoint**

Run the host build target for `gate_store` test and the targeted CTest. Record the exact command and result in the task notes. No git commit.

---

### Task 2: Robust gate sampling

**Files:**
- Create: `src/laptop/gate_sampling.hpp`, `src/laptop/gate_sampling.cpp`
- Create: `tests/laptop/gate_sampling_test.cpp`
- Modify: `src/CMakeLists.txt` (add source to `camera_laptop_preview`; link `camera_vision`; add test target)

**Interfaces:**
- Consumes: `cv::Mat` RGB (`CV_8UC3`), `rgb_to_lab_u8`.
- Produces:

```cpp
struct GateSample {
    bool valid = false;
    std::string reason;
    cv::Rect roi;
    int total_pixels = 0;
    int valid_pixels = 0;
    int rejected_pixels = 0;
    std::array<int,3> median_rgb{};
    std::array<int,3> mean_rgb{};
    std::array<int,3> lab_center{};
    std::array<int,6> lab_range{};
};
GateSample sample_gate_roi(const cv::Mat& rgb, const cv::Rect& roi);
```

- Constants in the header: `kMinRoiSide=8`, `kMinRoiArea=64`, `kMinValidPixels=32`, `kMinValidFraction=0.60`, `kMinTolerance=10`, `kMadScale=3.0*1.4826`, `kMaxTolerance=48`.

**Algorithm:**
1. Reject non-`CV_8UC3` as `bad_type`; clip ROI to frame; empty/outside -> `outside_frame`; clipped `<8x8` or area `<64` -> `too_small`.
2. Per channel, median = central element for odd N, or `lround((sorted[n/2-1] + sorted[n/2]) / 2.0)` for even N; MAD = the same median rule over `abs(value-median)`; `tol = max(10, lround(3*1.4826*MAD))`; if any `tol > 48` -> `non_uniform`.
3. Inlier if all three channels are within `median±tol`. `valid < 32` -> `not_enough_valid_pixels`; `valid*100 < total*60` -> `mixed_region`.
4. `mean_rgb = lround(mean of inliers)` per channel, clamp 0..255; `median_rgb` from medians; `rejected=total-valid`.
5. `const RgbLab lab = rgb_to_lab_u8(static_cast<uint8_t>(mean_rgb[0]), static_cast<uint8_t>(mean_rgb[1]), static_cast<uint8_t>(mean_rgb[2])); lab_center = {lround(lab.L), lround(lab.A), lround(lab.B)};` `lab_range = {clamp(Lc-10,0,100), clamp(Lc+10,0,100), clamp(Ac-15,-128,127), clamp(Ac+15,-128,127), clamp(Bc-15,-128,127), clamp(Bc+15,-128,127)}`.
6. Valid reason empty; invalid reasons are the exact lowercase tokens above.

- [ ] **Step 1: Write failing sampling tests**

Add `gate_sampling_test.cpp` with:
- `uniform_patch_exact`: 20x20 `cv::Scalar(200,10,10)` -> valid, mean `{200,10,10}`, median same, total 400, valid 400, rejected 0.
- `seventy_thirty_ignores_background`: 10x10, 70 px red `(200,10,10)`, 30 px blue `(10,10,200)` -> valid, mean red, valid 70, rejected 30.
- `half_half_rejected`: 10x10, 50/50 far colors `(200,10,10)`/`(10,10,200)` -> invalid, reason `non_uniform` (tolerance exceeds 48 before the fraction check).
- `sixty_forty_boundary`: 10x10, 60/40 -> valid; 59/41 -> invalid `mixed_region`.
- `gradient_rejected_non_uniform`: 20x20 R ramp 0..228, G/B constant -> invalid `non_uniform`.
- `tiny_and_outside`: 7x8, 8x7, area 63 -> `too_small`; ROI completely outside -> `outside_frame`; 8x8 -> valid.
- `clip_roi`: 100x100 image, ROI `{90,90,20,20}` -> `roi=={90,90,10,10}`, total 100.
- `bad_type`: `CV_8UC1` -> `bad_type`.
- `even_median_average`: 8x8 with 32 pixels 10 and 32 pixels 20 -> median 15, mean 15, valid; use a 9x9 patch with 27/27/27 values 10/20/30 for odd median 20 (1x2 is below the min area and must not be used for this test).
- `lab_range_from_mean`: call `rgb_to_lab_u8` component-wise with `mean_rgb`, compare `lab_center` to `lround(lab.L/A/B)`, and apply the exact clamp formula.

- [ ] **Step 2: Run the test to verify it fails**

Run: `ctest --test-dir <host-build> -R '^gate_sampling$' --output-on-failure`
Expected: FAIL — target/test absent.

- [ ] **Step 3: Implement `sample_gate_roi` exactly as specified**

Use integer channel vectors and `std::nth_element` for the median/MAD positions (for even N select both `n/2-1` and `n/2`; do not sort the whole ROI); do not add dependencies. Add `gate_sampling.cpp` to `camera_laptop_preview` and link `camera_vision`.

- [ ] **Step 4: Run the test to verify it passes**

Run: `ctest --test-dir <host-build> -R '^gate_sampling$' --output-on-failure`
Expected: PASS.

- [ ] **Step 5: Checkpoint**

Run the targeted test and host build. Record evidence.

---

### Task 3: Preview selection mapping

**Files:**
- Modify: `src/laptop/preview_support.hpp`, `src/laptop/preview_support.cpp`
- Modify: `tests/laptop/preview_support_test.cpp`

**Interfaces:**
- Produces:

```cpp
struct SelectionResult {
    bool ok = false;
    cv::Rect rect;
    std::string reason;
};
SelectionResult map_preview_selection(const PreviewRect& fitted, cv::Point start,
                                       cv::Point end, int image_w, int image_h);
```

- Consumes existing `preview_point_to_image`; maps both endpoints, normalizes `min/max` and adds 1 to width/height, intersects with `{0,0,image_w,image_h}`. Mapping failure -> `outside_preview`; empty intersection -> `empty`. Min-size is intentionally left to `sample_gate_roi`.

- [ ] **Step 1: Write failing mapping tests**

Add to `preview_support_test.cpp`:
- `reverse_drag`: bottom-right to top-left maps to the same rect as forward drag.
- `full_image_corners`: `PreviewRect{0,0,720,1280}` from `{0,0}` to `{719,1279}` -> `{0,0,720,1280}`.
- `real_preview_corners`: actual `fit_rect(468,520,720,1280)` corners -> `rect.x==0`, `rect.y==0`, `rect.width>0`, `rect.height>0`, `rect.x+rect.width<=720`, `rect.y+rect.height<=1280` (integer letterboxing may not reach the last source row/column).
- `border_clip`: selection partly outside the image maps through `preview_point_to_image` and intersects to a valid rect; no out-of-range pixels.
- `outside_preview`: start or end outside fitted -> `!ok`, `reason=="outside_preview"`.
- `zero_drag_one_pixel`: same point -> `ok`, `rect.width==1`, `rect.height==1` (sampler rejects later).
- `empty_image`: `image_w==0` or `image_h==0` -> `!ok`, `empty`.

- [ ] **Step 2: Run the test to verify it fails**

Run: `ctest --test-dir <host-build> -R '^preview_support$' --output-on-failure`
Expected: FAIL — `SelectionResult`/`map_preview_selection` missing.

- [ ] **Step 3: Implement the mapping helper**

Use the existing point mapping and index clamping; do not duplicate coordinate math.

- [ ] **Step 4: Run the test to verify it passes**

Run: `ctest --test-dir <host-build> -R '^preview_support$' --output-on-failure`
Expected: PASS.

- [ ] **Step 5: Checkpoint**

Run the targeted test and host build. Record evidence.

---

### Task 4: Gate UI status and stable formatting

**Files:**
- Create: `src/laptop/gate_status.hpp`, `src/laptop/gate_status.cpp`
- Create: `tests/laptop/gate_status_test.cpp`
- Modify: `src/laptop/state.hpp` (include and `AppState::gate_ui`)
- Modify: `src/CMakeLists.txt` (add `gate_status.cpp` to `camera_laptop_core`; add test target)

**Interfaces:**
- Produces:

```cpp
enum class GateConfigState { Missing, Ok, Unreadable };
enum class GateSelectionState { None, Valid, Invalid };
enum class GateLocalState { Idle, Saved, Failed };
enum class GatePiState { NotAttempted, NotConnected, Sent, Failed };
enum class GateUndoState { None, Available, Ambiguous, BackupInvalid };

struct GateUiStatus {
    int target_gate = 1;
    bool target_enabled = false;
    bool target_has_lab = false;
    GateConfigState config = GateConfigState::Missing;
    GateSelectionState selection = GateSelectionState::None;
    std::string selection_reason;
    bool has_sample = false;
    int roi_w = 0, roi_h = 0;
    int total_pixels = 0, valid_pixels = 0, rejected_pixels = 0;
    std::array<int,3> median_rgb{};
    std::array<int,3> mean_rgb{};
    std::array<int,3> lab_center{};
    std::array<int,6> lab_range{};
    std::string last_operation;
    GateLocalState local = GateLocalState::Idle;
    std::string local_detail;
    GatePiState pi = GatePiState::NotAttempted;
    bool pi_confirmation_available = false;
    bool publish_pending = false;
    GateUndoState undo = GateUndoState::None;
    int undo_slot = 0;
    int reset_pending_slot = 0;
    std::string text;
};
std::string format_gate_status(const GateUiStatus& status);
```

- `format_gate_status` always includes `TARGET Gx`; includes the target enabled/disabled state (`target_enabled`) and `LAB (saved)`/`LAB (not calibrated)` from `target_has_lab`; selection metrics when valid; `REFUSED: <reason>` when invalid; `LOCAL SAVED` or `LOCAL SAVE FAILED`; `PI NOT CONNECTED`/`SENT TO PI; CONFIRMATION UNAVAILABLE`/`PI SEND FAILED; RETRY PENDING`; `READ-ONLY` for unreadable config; `CONFIRM RESET Gx?` when pending; `UNDO Gx` or `UNDO unavailable: ...`. Never contains `APPLIED` or `Pi saved`.

- [ ] **Step 1: Write failing status tests**

Add `gate_status_test.cpp`:
- `local_saved_and_sent`: target 1, config Ok, local Saved, pi Sent -> text contains `TARGET G1`, `LOCAL SAVED`, `SENT TO PI`, `CONFIRMATION UNAVAILABLE`; not `APPLIED`.
- `local_failure_precedence`: local Failed, pi Sent -> contains `LOCAL SAVE FAILED`; not `LOCAL SAVED` or `SENT TO PI`.
- `pi_failure_retry`: local Saved, pi Failed -> contains `LOCAL SAVED`, `PI SEND FAILED`, `RETRY PENDING`, `publish_pending` is not claimed cleared in text.
- `not_connected`: pi NotConnected -> `PI NOT CONNECTED`.
- `read_only`: config Unreadable -> `READ-ONLY`, no saved claim.
- `selection_metrics`: valid sample with ROI/valid/RGB/Lab -> contains dimensions/counts.
- `invalid_selection`: -> `REFUSED`.
- `reset_prompt`: `reset_pending_slot=1` -> `CONFIRM RESET G1?`.
- `undo_states`: Available -> `UNDO G1`; Ambiguous/BackupInvalid -> explicit unavailable.
- `lab_not_calibrated`: no lab -> `LAB (not calibrated)`.

- [ ] **Step 2: Run the test to verify it fails**

Run: `ctest --test-dir <host-build> -R '^gate_status$' --output-on-failure`
Expected: FAIL — target/test absent.

- [ ] **Step 3: Implement the types and formatter; add `gate_ui` to `AppState`**

Keep the header OpenCV-free. Add `gate_status.cpp` to `camera_laptop_core`.

- [ ] **Step 4: Run the test to verify it passes**

Run: `ctest --test-dir <host-build> -R '^gate_status$' --output-on-failure`
Expected: PASS.

- [ ] **Step 5: Checkpoint**

Run the targeted test and host build. Record evidence.

---

### Task 5: Truthful publisher and transactional Pi listener

**Files:**
- Modify: `src/laptop/gate_publisher.hpp`, `src/laptop/gate_publisher.cpp`
- Modify: `tests/laptop/gate_publisher_test.cpp`
- Modify: `src/pi_camera/color_listener.cpp`
- Create: `tests/pi_camera/color_listener_test.cpp`
- Modify: `src/CMakeLists.txt` (publisher test update; add color listener test under ZMQ)

**Interfaces:**
- Current state: `publish_gates`/`publish_cam_settings` are `void`; `send_text` is an anonymous file-local helper in `gate_publisher.cpp`, not a member. Change the file-local helper to `bool send_text(void*, std::string_view)` and both publish methods to `bool`; update all in-tree callers, including `opencv_app.cpp` (`send_cam_settings`, `publish_colors`) and tests.
- `bool GatePublisher::publish_gates(std::span<const GateColorOut>)` and `bool GatePublisher::publish_cam_settings(const std::array<float,8>&)` return false when unbound or send incomplete.
- `ColorListener::update_from_json` keeps its signature; returns false on parse/validation/persistence failure and sets `error`.
- `ColorListener` parses the whole batch into `std::vector<GateRecordUpdate>`; any invalid item rejects the whole batch; valid batch uses `store.commit_records(updates)`; runtime store changes only on success. `loop` checks the return and prints `color config not applied: <error>`.

**Validation:** reject item if not object, missing/bad `id`/`rgb`, `id` outside 1..3, duplicate id, `lab` present but invalid, `role` present but not `ours`/`opponent`/`unset`; legacy top-level `rgb`/`lab` maps to gate 1 only if no gates were supplied. Incoming `enabled=true`. Empty `ts` is filled by `commit_records`.

- [ ] **Step 1: Write failing publisher/listener tests**

Publisher:
```cpp
GatePublisher publisher;
CAMERA_TEST_CHECK(!publisher.publish_gates(std::span<const GateColorOut>{}));
CAMERA_TEST_CHECK(!publisher.publish_cam_settings(std::array<float,8>{}));
```
Keep the existing payload tests unchanged.

Listener (temp `GateStore`, no ZMQ start):
- `valid_batch_commits`: one valid gate -> true, `gate(1)->enabled`, rgb/lab/role; file exists.
- `invalid_item_rejects_batch`: valid G1 + bad G2 -> false; store empty; file absent; error names G2.
- `persistence_failure_keeps_runtime`: `GateStore` with writer failing live -> false; store empty; error nonempty.
- `batch_is_all_or_nothing`: two valid gates + failing live writer -> both absent.
- `legacy_top_level_rgb_maps_to_g1`: object `{"rgb":[1,2,3],"lab":[...]}` -> G1.
- `duplicate_id_rejected`.

- [ ] **Step 2: Run the tests to verify they fail**

Run: `ctest --test-dir <host-build> -R '^(gate_publisher|color_listener)$' --output-on-failure`
Expected: FAIL — bool API and color_listener target absent.

- [ ] **Step 3: Change publisher return types and update callers**

Update `send_text`, `publish_gates`, `publish_cam_settings`; update all callers in `opencv_app.cpp` (including `send_cam_settings`) and tests. Keep `build_gate_payload` unchanged.

- [ ] **Step 4: Refactor the Pi listener to validate a whole batch and commit atomically**

Replace per-item `upsert` with a validated `std::vector<GateRecordUpdate>` and one `commit_records` call. On failure, leave the passed store unchanged and return false. Make `loop` check the bool and log the error.

- [ ] **Step 5: Run the tests to verify they pass**

Run: `ctest --test-dir <host-build> -R '^(gate_publisher|color_listener)$' --output-on-failure`
Expected: PASS.

- [ ] **Step 6: Checkpoint**

Run the targeted tests and host build. Record evidence.

---

### Task 6: camera_ui config load, selection and SAVE

**Files:**
- Modify: `src/laptop/opencv_app.hpp`, `src/laptop/opencv_app.cpp`
- Modify: `tests/laptop/opencv_app_test.cpp`
- Modify: `src/CMakeLists.txt` only if include/link changes require it.

**Interfaces:**
- Add test/production seams:
```cpp
using GateNowFn = std::function<std::chrono::steady_clock::time_point()>;
using GatePublishFn = std::function<bool(std::span<const GateColorOut>)>;
OpenCVApp();
OpenCVApp(std::filesystem::path gates_path, GateStore store,
          GateNowFn now = {}, GatePublishFn publish = {});
void load_gate_config();
void tick();
GatePiState publish_colors(bool force = false);
```
- `state_.gate_ui` is authoritative UI status. Keep `target_gate_` and mirror to `gate_ui.target_gate`. Whenever the target or config changes, set `gate_ui.target_enabled` and `gate_ui.target_has_lab` from the committed record; missing, malformed or default color means both are false.
- Selection: `selection_target_` (1/2; 0 if none), `selection_start_/current_`, `selecting_`, `selection_generation_`, `last_input_size_`. On LBUTTONDOWN inside left preview, bind to current target; on target change, source input size change, or config reset, clear with a reason. Selection applies only to G1/G2.
- `load_gate_config`: call `gate_store_.load_checked(gates_path_)`; Missing -> empty/disabled/Missing, writes allowed; Invalid -> empty/disabled/Unreadable/read-only; Ok -> copy enabled/rgb and `publish_pending=true`, mark malformed slots as not calibrated. Never create records from default colors.
- `save_gate(slot)` for slots 1/2: require target==slot, nonempty frame, valid selection; sample the current frame; invalid -> `REFUSED` no changes; build `GateRecord` with `rgb=mean`, `lab=lab_range`, `enabled=true`, existing role (or `unset`), `ts=now`; `commit_record`; failure -> `LOCAL SAVE FAILED`, no state/dirty/PUB; success -> update state color/enabled, `publish_pending=true`, clear selection, status, then `publish_colors()`. No center fallback. `save_gate(3)` must call the legacy path unchanged.

- [ ] **Step 1: Add failing OpenCVApp load/selection/SAVE tests**

Use a unique temp directory; construct `OpenCVApp app(path, GateStore{}, {}, fake_publish)`. `process_frame` with a uniform 640x360 or 1280x720 RGB image (rotation preserves a uniform color). `load_gate_config()` before actions. Click helpers use `handle_mouse(cv::EVENT_LBUTTONDOWN, x, y, 0)` and `EVENT_LBUTTONUP`.

Tests:
- `save_without_selection_refused`: click SAVE G1 at `(170,610)`; no file; `gate_ui.local != Saved`; text contains `REFUSED`; fake publish not called.
- `save_wrong_target_refused`: target G2, make a selection, click SAVE G1; no file/publish; text contains `REFUSED`/target.
- `outside_and_tiny_selection_refused`: drag outside left preview; 1x1 drag; 7x8 drag; save -> no file.
- `valid_selection_saves_and_publishes`: select a 100x100 preview region, SAVE G1; file G1 enabled; state color/enabled match; `gate_ui.local==Saved`; `gate_ui.target_has_lab==true`; text `LOCAL SAVED`; fake publish called once.
- `second_save_creates_backup`: save twice with different uniform frames; `.bak` exists and contains first rgb; result `backup_created` visible in status.
- `role_preserved_on_save`: initial valid file with G1 role `ours`; load; save new color; role remains `ours`.
- `live_write_failure_keeps_state`: initial valid G1, failing live writer; save; file/state unchanged; `gate_ui.local==Failed`; pending false; fake publish not called.
- `backup_write_failure_aborts`: initial valid G1, writer fails `.bak`; save; live/state unchanged; status failed.
- `target_change_clears_selection`: select with target G1; click TARGET to G2; SAVE G2 -> refused (no selection).
- `input_size_change_clears_selection`: process 640x360, select, process 1280x720, save -> refused.
- `missing_config_is_not_fabrication`: missing path -> `config==Missing`, all gates disabled, no records, `target_has_lab==false`; save is allowed.
- `corrupt_config_is_read_only`: invalid JSON -> `config==Unreadable`, save refused, bytes unchanged.
- `malformed_slot_preserved`: version 1 with bad G1 and valid G2; load -> G1 not calibrated, G2 usable; save G2; raw G1 remains in file.
- `g3_raw_unchanged`: initial G3 with unknown fields; save G1; G3 raw JSON unchanged.

- [ ] **Step 2: Run the test to verify it fails**

Run: `ctest --test-dir <host-build> -R '^opencv_app$' --output-on-failure`
Expected: FAIL — new ctor/methods/state absent.

- [ ] **Step 3: Implement config load, selection state and safe SAVE**

Add the ctor seam, `gate_ui`, selection target/generation, `load_gate_config`, `tick`, `publish_colors` visibility and the G1/G2 save path. Keep G3 behavior in a separate legacy branch. Update `handle_mouse`/`handle_key` to use the new methods. Use `gate_store_.commit_record` and update state only after success.

- [ ] **Step 4: Run the test to verify it passes**

Run: `ctest --test-dir <host-build> -R '^opencv_app$' --output-on-failure`
Expected: PASS for Task 6 tests; existing pure-helper tests still pass.

- [ ] **Step 5: Checkpoint**

Run the targeted test and host build of `camera_ui` + `camera_laptop_app`. Record evidence.

---

### Task 7: LAB/reset/role/UNDO/publish + visible status

**Files:**
- Modify: `src/laptop/opencv_app.hpp`, `src/laptop/opencv_app.cpp`
- Modify: `tests/laptop/opencv_app_test.cpp`
- Modify: `src/laptop/state.hpp` only if status needs a field.

**Interfaces:**
- Add:
```cpp
bool apply_lab_component(int index, int value);
bool adjust_lab(int delta);
void request_reset();
void confirm_reset();
void cancel_reset(const std::string& reason);
bool undo_gate();
void refresh_undo_state();
void set_gate_role(int slot, const std::string& role); // G1/G2 only
```
- LAB/slider/R/+/- require a committed record with RGB+LAB; preserve RGB/enabled/role; `R` uses committed RGB; ±2 all six clamped; failure -> no state/dirty/PUB.
- Reset: pending slot + time + `config_generation_`; first press status `RESET Gx? press again within 3s`; second within 3 s same target/generation -> default Lab, preserve RGB/enabled/role, transactional backup; never enable a disabled gate; failure keeps previous config; timeout/target change/any successful mutation cancels.
- Role: G1/G2 only; preserve RGB/LAB/enabled; `unset` removes role; G3 explicit refusal `role not applicable to G3`.
- UNDO: load backup in a separate store, require exactly one semantic differing slot == target and target G1/G2, restore only that raw slot (or erase if absent), no backup rotation; failure leaves live unchanged.
- PUB: build from committed records; fake publish or real publisher; `Sent` only on true; local failure no publish; not connected keeps `publish_pending=true`; send failure keeps pending; send success clears pending and shows `SENT TO PI; CONFIRMATION UNAVAILABLE`; never `APPLIED`.
- UI: add `UNDO` at `{630,610,120,32}` (bottom buttons array becomes 6; reset index 4, undo index 5); add `U`/`u` key; render `gate_ui.text` persistently in `status_rect` or a line under the buttons; selection overlay shows target/ROI/metrics/refusal; sliders show `LAB (saved)` vs `LAB (not calibrated)` and do not present defaults as saved. Use `handle_mouse`/`handle_key`; do not call GUI functions from tests.

- [ ] **Step 1: Add failing LAB/reset/role/UNDO/publish tests**

Tests:
- `lab_edits_require_committed_record`: no record -> slider/R/± refused, `target_has_lab==false`; text `not calibrated`; no file.
- `lab_edit_transactional`: valid record -> slider changes only one component; `R` recomputes from committed RGB; `+2` adds to all six with clamp; file/backup updated; publish called once.
- `lab_write_failure_truthful`: failing live writer -> no state/file/publish; text `LOCAL SAVE FAILED`.
- `reset_requires_lab`: no record -> refused; pending slot 0.
- `reset_first_press_timeout`: first press sets `reset_pending_slot==1` and `CONFIRM RESET G1?`; advance fake clock 4 s and `tick()` -> pending 0, text `cancelled`, file unchanged.
- `reset_target_change_cancels`: first press, click TARGET -> G2; pending 0, text `cancelled`.
- `reset_second_press_applies`: within 3 s -> default Lab; RGB/enabled/role preserved; `.bak` contains old Lab; status `THRESHOLDS RESET`.
- `reset_does_not_enable_disabled_gate`: initial enabled false; reset success; remains false.
- `reset_write_failure_keeps_config`: failing live writer -> old Lab/file/state, text `RESET FAILED`.
- `role_transactional_and_preserves_fields`: set ours -> role ours, RGB/LAB/enabled unchanged; save color -> role still ours; failing writer -> no change.
- `role_g3_refused`: target G3 -> text refusal; G3 raw unchanged.
- `undo_requires_target`: save G1 with initial file; target G2 -> undo refused; target G1 -> restores old G1, G2/G3 unchanged, backup unchanged.
- `undo_survives_restart`: save G1; construct a new `OpenCVApp` on the same path; load; target G1; undo succeeds.
- `undo_corrupt_or_ambiguous_refused`: corrupt `.bak`; backup differing in G1+G2 -> false; live unchanged.
- `undo_write_failure_safe`: failing live writer -> live unchanged; status failed.
- `publish_failure_keeps_pending`: fake publish false -> local Saved, pi Failed, pending true, text `PI SEND FAILED`; next fake true -> pi Sent, pending false, `SENT TO PI`, `CONFIRMATION UNAVAILABLE`; no `APPLIED`.
- `publish_not_connected`: default unbound publisher -> `PI NOT CONNECTED`, pending true.
- `local_failure_does_not_publish`: failing writer -> fake publish count 0.
- `ui_undo_button_and_key`: click `(630,610)` and `handle_key('u')` trigger undo; `state().gate_ui.text` is nonempty and contains target.

- [ ] **Step 2: Run the test to verify it fails**

Run: `ctest --test-dir <host-build> -R '^opencv_app$' --output-on-failure`
Expected: FAIL — new methods/status absent.

- [ ] **Step 3: Implement LAB/reset/role/UNDO and publish status**

Route every G1/G2 mutation through `commit_record`/`restore_slot_from_raw`; update state only on success; call `refresh_undo_state()` and refresh `target_enabled`/`target_has_lab` from the committed record after successful mutations, target changes and config load. Keep G3 on the legacy branch. `publish_colors` must use committed records and the new bool/fake result.

- [ ] **Step 4: Implement visible UI status, UNDO control and slider labels**

Update `render_main`/`handle_mouse`/`handle_key`. Add the sixth bottom button, selection overlay, persistent status line, target/enabled display and `not calibrated` slider state. Do not change G3 controls.

- [ ] **Step 5: Run the test to verify it passes**

Run: `ctest --test-dir <host-build> -R '^opencv_app$' --output-on-failure`
Expected: PASS.

- [ ] **Step 6: Checkpoint**

Run the targeted test and host build of `camera_ui` + `camera_laptop_app`. Record evidence.

---

### Task 8: Docs, full verification and independent review

**Files:**
- Modify: `docs/PC_UI_WORKFLOW.md`, `docs/GATE_FIELD_TEST_RUNBOOK_RU.md`, `docs/VERIFICATION.md`, `docs/ARCHITECTURE.md`, `docs/PC_UI_MIGRATION_NOTES.md`, `docs/DEPLOY.md`, `README.md`
- Append: `TASKS_LOG.md` (only at the end, append-only)
- Review: all changed files

**Documentation requirements:**
- `PC_UI_WORKFLOW.md`: TARGET must match SAVE; drag solid interior; check `valid/total` and RGB/Lab; save status; `not calibrated`; read-only corrupt config; `.bak`/UNDO; `.bak` is user data excluded from archives; no G1/G2 assignment by color/side; G3 untouched.
- `GATE_FIELD_TEST_RUNBOOK_RU.md`: preflight target/selection/status; backup/UNDO after restart; corrupt config rename/delete; archive command also excludes `saved_gates.json.bak`; historical entries unchanged.
- `VERIFICATION.md`: M3 check categories and commands; mark Windows UI/Pi/camera unverified unless separately executed.
- `ARCHITECTURE.md`: `saved_gates.json.bak` is root-level runtime user data; one-level backup; live file authoritative after commit.
- `PC_UI_MIGRATION_NOTES.md`/`README.md`: `.bak` excluded from update archives.
- `DEPLOY.md`: deploy copies `saved_gates.json` and, when present, `saved_gates.json.bak` as user data; verify both; source archives exclude `.bak`.
- `TASKS_LOG.md`: append a dated M3 entry with tasks, commands, pass/fail, unverified categories. Do not rewrite old entries.

- [ ] **Step 1: Update docs without rewriting historical records**

Add M3 sections/notes only. Do not change old run results or plans.

- [ ] **Step 2: Build the host targets**

Run the host build command for `camera_ui camera_laptop_app`.
Expected: build succeeds, 0 errors.

- [ ] **Step 3: Run targeted and full tests**

Run the targeted CTest regex and full CTest.
Expected: targeted tests PASS; full CTest 0 failures.
If any test fails, fix the implementation or the test expectation only where the spec explicitly changed behavior; never remove a failing test.

- [ ] **Step 4: Independent review**

Dispatch a fresh code reviewer with the spec and this plan. Review focus: G1/G2 isolation, G3 untouched, transactional failure paths, backup/UNDO raw preservation, status truthfulness, no schema change, no user-file writes, test quality. Fix all Critical/Important findings and re-run affected tests.

- [ ] **Step 5: Windows UI manual validation (separate permission only)**

If the user grants separate permission, run the manual checklist from spec §16 in a temp working directory: no selection, drag, target mismatch, save success, forced write failure, reset timeout/target/confirm, undo after restart, PUB offline, sliders not calibrated, status visible, G3 unchanged. Use no real `saved_gates.json` and no camera/Pi actions without permission. Otherwise mark T20 **unverified**, not passed.

- [ ] **Step 6: Final M3 checkpoint**

Append `TASKS_LOG.md` with the exact commands/results and separate categories: static, unit, integration/parity, host build, Windows UI runtime, Pi build, hardware camera, robot-level. State that 24+ FPS, Pi build/runtime and hardware behavior are unproven unless separately executed. No git commit (active tree has no `.git`).

---

## Test Matrix Mapping

| Spec test | Plan task(s) |
|---|---|
| T1 no selection/target mismatch | Task 6 |
| T2 outside/tiny/degenerate/empty | Tasks 3, 6 |
| T3 preview mapping/clipping | Task 3 |
| T4 robust sampling | Task 2 |
| T5 preview metrics | Tasks 2, 6 |
| T6 live-write failure | Tasks 1, 6 |
| T7 backup-write failure | Tasks 1, 6 |
| T8 slider/R/± | Task 7 |
| T9 reset | Task 7 |
| T10 persistent UNDO/restart | Tasks 1, 7 |
| T11 missing/corrupt/malformed load | Tasks 1, 6 |
| T12 G1/G2/G3 isolation | Tasks 1, 6, 7 |
| T13 role | Task 7 |
| T14 PUB failure/success | Tasks 5, 7 |
| T15 Pi listener | Task 5 |
| T16 unknown keys | Tasks 1, 6 |
| T17 status truth | Tasks 4, 7 |
| T18 full CTest | Task 8 |
| T19 host build | Tasks 6, 7, 8 |
| T20 Windows UI manual | Task 8 (permission) |
| T21 Pi build/runtime | Deferred |

## Self-Review Notes

- Spec coverage: every §7 contract and every T1–T21 row maps to a task; T20/T21 are explicitly deferred/conditional.
- Type consistency: `GateRecordUpdate` wraps `GateRecord`; `commit_records` is the batch API; `commit_record` is the UI convenience; `restore_slot_from_raw` takes `std::optional` so absence can be restored; `GateUiStatus` uses plain arrays only.
- Step scan: every step has a command or concrete assertion; no `TBD`, no "handle edge cases", no removal of failing tests.
- Review focus: the five user-facing failure modes have owning tests in Tasks 1, 5, 6, 7.
- Proportion: test assertions are specified, but full implementation bodies are intentionally left to the implementer; the plan fixes interfaces, values, file boundaries and failure semantics.
