# M6 Benchmark Readiness

**Assessment date:** 2026-11-30  
**Scope:** only the files supplied in the active source archive; no additional recordings or annotations were available in this execution workspace.

## Dataset inventory

| Fixture | Dimensions | SHA-256 | User annotation | Ground-truth quality |
|---|---:|---|---|---|
| `field_01_blue_gate_upper_left.jpg` | 1920×1080 | `0f5b4c8e602942d79abfae3e5d24fbb49a116106d4d14b031bd62c19c1d5d259` | Approximate blue gate ROI `[102, 6, 64, 69]` in 640×360 processing coordinates | Approximate ROI only; no pixel-perfect field/gate mask |
| `field_02_blue_gate_upper_right.jpg` | 1920×1080 | `d40a978c714e7cf1d870e9a53f9d93b5c6546cb77786efa4e7f81b8653c284b3` | Approximate blue gate ROI `[481, 45, 54, 97]` | Approximate ROI only; no pixel-perfect field/gate mask |
| `field_03_two_gates_left_right.jpg` | 1920×1080 | `95d2b64cac342edaf6c57ce1d13ac13301598ac148aba55b7d67ec221dfcfa83` | Approximate blue gate ROI `[509, 83, 34, 89]`; yellow ROI `[0, 100, 115, 190]` | Approximate ROIs only; no per-frame sequence or identity ground truth |

Manifest: `tests/data/gate_field_samples/manifest.json`, SHA-256 `0c9b993e512009030ad787148096138cdf04a2087f5e92e9a791c447d16bda2f`.

The manifest itself states that these are three user-provided field samples; gate bounding boxes are approximate, no pixel-perfect segmentation is claimed, there is no checkerboard/ChArUco calibration sequence or verified lens model, and G1/G2 are not tied to color or image side.

## Diagnostic run

Command:

```bash
python tools/evaluate_field_region_samples.py --json
```

Environment: Python 3.13.5; Python OpenCV wheel 4.13.0. This is not the native C++ OpenCV 5.0.0 build environment recorded in the historical project logs.

Saved raw output: `docs/reports/m6/field-roi-fixture-diagnostic.json`.

Observed results:

| Fixture | ROI coverage | Boundary margin | Blue pixels retained in annotated ROI | Yellow retention in annotated ROI | Outside-corner mask occupancy | Evaluator result |
|---|---:|---:|---:|---:|---:|---|
| `field_01_blue_gate_upper_left.jpg` | 48.29% | 24 px | 652/652 (100%) | N/A | 0.0% | PASS |
| `field_02_blue_gate_upper_right.jpg` | 52.39% | 24 px | 967/967 (100%) | N/A | 0.0% | PASS |
| `field_03_two_gates_left_right.jpg` | 50.34% | 24 px | 726/726 (100%) | 97.23% | 0.0% | PASS |

Interpretation: `FIELD ROI FIXTURE DIAGNOSTIC: PASS` for the evaluator's limited checks only. Pixel retention is measured against approximate user ROIs; it is not gate-fragment detection recall and is not full-pipeline detection quality.

## M6 §5.3 coverage assessment

| Quality dimension | Status | Evidence / limitation |
|---|---|---|
| Field mask precision / recall / coverage | PARTIAL | ROI coverage values are reported; no pixel-level field mask ground truth, so precision/recall are unavailable |
| Boundary fragment retention | PARTIAL | Color-pixel retention inside approximate gate ROIs only; no labelled connected-component/fragment truth or temporal tracking |
| Wall/background false positives | PARTIAL | Outside-corner mask occupancy is measured for these frames only; no complete negative scenes or exhaustive object-level labels |
| Gate precision / recall; missed / false gates | MISSING | No complete gate bounding-box/instance labels or negative-sequence labels |
| G1/G2 identity stability / switches | MISSING | Manifest explicitly says identifiers are not tied to color or image side; no sequence labels |
| Occlusion / prediction / observed semantics | MISSING | No labelled occlusion sequences or state-transition annotations |
| Confidence / provenance / source separation | MISSING | No reference labels for confidence/provenance/source correctness |
| G3 / ball semantics | MISSING | No ball/G3 labels or annotated sequences |

## Required future data

A complete M6 quality benchmark requires a versioned, immutable dataset and annotation manifest, with SHA-256 identities, covering at minimum:

- field mask ground truth and valid/ignored regions;
- gate instances, including partial/boundary gates and negative scenes with no gate;
- fragment/component ground truth for perimeter retention;
- G1/G2 identity labels through movement and identity-switch cases;
- occlusion, prediction, observed, confidence and provenance state labels over sequences;
- G3/ball labels when that path is included in the measured slice.

The raw recordings may remain outside the repository; the approved manifest, annotations, version and hashes must be available to reproduce the evaluation. Do not copy calibration or user runtime files into this report.

## Verdict

- `FIELD ROI FIXTURE DIAGNOSTIC: PASS` (limited three-frame Python evaluator only).
- `DETECTION QUALITY: UNVERIFIED` (M6 §5.3 labelled coverage is insufficient).
- `FULL-PIPELINE BENCHMARK: UNAVAILABLE` (static JPEGs and this Python ROI evaluator are not a native full-pipeline sequence benchmark and produce no Pi FPS evidence).
