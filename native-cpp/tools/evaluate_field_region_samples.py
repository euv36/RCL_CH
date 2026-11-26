#!/usr/bin/env python3
"""Offline regression check for the adaptive green-field boundary mask.

This mirrors the current C++ FieldRegionParams defaults at Pi processing size.
Broad HSV blue detection is used only to measure retention inside manually
annotated goal ROIs; it is not used by production detection or gate IDs.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import sys

import cv2
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
SAMPLES = ROOT / "tests" / "data" / "gate_field_samples"
PROCESSING_SIZE = (640, 360)


def field_mask(bgr: np.ndarray, boundary_margin: int = 24):
    lab = cv2.cvtColor(bgr, cv2.COLOR_BGR2LAB)
    small = cv2.resize(lab, (max(64, lab.shape[1] // 4), max(36, lab.shape[0] // 4)),
                       interpolation=cv2.INTER_AREA)
    a_channel = small[:, :, 1]
    b_channel = small[:, :, 2]
    a_candidates = (a_channel >= 96) & (a_channel <= 127)
    if not np.any(a_candidates):
        raise ValueError("green field A-channel prior not found")
    a_values, a_counts = np.unique(a_channel[a_candidates], return_counts=True)
    a_mode = int(a_values[np.argmax(a_counts)])
    b_candidates = np.abs(a_channel.astype(np.int16) - a_mode) <= 4
    b_values, b_counts = np.unique(b_channel[b_candidates], return_counts=True)
    if not len(b_values):
        raise ValueError("field B-channel mode not found")
    b_mode = int(b_values[np.argmax(b_counts)])

    lower = np.array([20, max(0, a_mode - 10), max(0, b_mode - 16)], dtype=np.uint8)
    upper = np.array([245, min(127, a_mode + 10), min(255, b_mode + 16)], dtype=np.uint8)
    surface = cv2.inRange(lab, lower, upper)
    kernel = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (3, 3))
    surface = cv2.morphologyEx(surface, cv2.MORPH_OPEN, kernel)
    surface = cv2.morphologyEx(surface, cv2.MORPH_CLOSE, kernel)
    coverage = float(cv2.countNonZero(surface)) / float(surface.size)
    if not 0.12 <= coverage <= 0.92:
        raise ValueError(f"field coverage out of range: {coverage:.3f}")
    margin_kernel = cv2.getStructuringElement(
        cv2.MORPH_ELLIPSE, (boundary_margin * 2 + 1, boundary_margin * 2 + 1)
    )
    candidate = cv2.dilate(surface, margin_kernel)
    return surface, candidate, {"lab_a_mode": a_mode, "lab_b_mode": b_mode,
                                "coverage": coverage, "boundary_margin_px": boundary_margin}


def evaluate_one(entry: dict):
    image = cv2.imread(str(SAMPLES / entry["file"]), cv2.IMREAD_COLOR)
    if image is None:
        raise FileNotFoundError(SAMPLES / entry["file"])
    if image.shape[1] != 1920 or image.shape[0] != 1080:
        raise ValueError(f"unexpected source size for {entry['file']}: {image.shape[1]}x{image.shape[0]}")
    frame = cv2.resize(image, PROCESSING_SIZE, interpolation=cv2.INTER_AREA)
    surface, candidate, diag = field_mask(frame)

    x, y, w, h = entry["approx_blue_gate_bbox_processing_px"]
    roi = frame[y:y+h, x:x+w]
    hsv = cv2.cvtColor(roi, cv2.COLOR_BGR2HSV)
    # Broad diagnostic range only. It is intentionally not a production gate threshold.
    blue = cv2.inRange(hsv, np.array([90, 45, 40], dtype=np.uint8),
                       np.array([145, 255, 255], dtype=np.uint8))
    candidate_roi = candidate[y:y+h, x:x+w]
    blue_pixels = int(cv2.countNonZero(blue))
    retained_blue = int(cv2.countNonZero(cv2.bitwise_and(blue, candidate_roi)))
    blue_recall = (retained_blue / blue_pixels) if blue_pixels else 0.0

    yellow_recall = None
    if "approx_yellow_gate_roi_processing_px" in entry:
        yx, yy, yw, yh = entry["approx_yellow_gate_roi_processing_px"]
        yellow_roi = frame[yy:yy+yh, yx:yx+yw]
        yellow_hsv = cv2.cvtColor(yellow_roi, cv2.COLOR_BGR2HSV)
        yellow = cv2.inRange(yellow_hsv, np.array([15, 50, 50], dtype=np.uint8),
                             np.array([45, 255, 255], dtype=np.uint8))
        yellow_candidate = candidate[yy:yy+yh, yx:yx+yw]
        yellow_pixels = int(cv2.countNonZero(yellow))
        retained_yellow = int(cv2.countNonZero(cv2.bitwise_and(yellow, yellow_candidate)))
        yellow_recall = (retained_yellow / yellow_pixels) if yellow_pixels else 0.0

    # Four corners are outside the playable carpet in the supplied frames.
    corners = [candidate[:30, :30], candidate[:30, -30:],
               candidate[-30:, :30], candidate[-30:, -30:]]
    corner_acceptance = float(sum(cv2.countNonZero(c) for c in corners)) / float(sum(c.size for c in corners))
    return {
        "file": entry["file"],
        **diag,
        "annotated_blue_gate_roi": [x, y, w, h],
        "blue_pixels_in_roi": blue_pixels,
        "retained_blue_pixels": retained_blue,
        "blue_pixel_retention": blue_recall,
        "yellow_pixel_retention_in_user_roi": yellow_recall,
        "outside_corner_mask_occupancy": corner_acceptance,
        "pass": blue_recall >= 0.90 and
                (yellow_recall is None or yellow_recall >= 0.90) and
                corner_acceptance <= 0.05,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--json", action="store_true", help="emit machine-readable JSON")
    args = parser.parse_args()
    manifest = json.loads((SAMPLES / "manifest.json").read_text(encoding="utf-8"))
    results = [evaluate_one(item) for item in manifest["user_annotations"]]
    passed = all(item["pass"] for item in results)
    if args.json:
        print(json.dumps({"passed": passed, "results": results}, ensure_ascii=False, indent=2))
    else:
        for item in results:
            print(f"{item['file']}: {'PASS' if item['pass'] else 'FAIL'} "
                  f"coverage={item['coverage']:.3f} "
                  f"blue_retention={item['blue_pixel_retention']:.3f} "
                  f"yellow_retention={item['yellow_pixel_retention_in_user_roi'] if item['yellow_pixel_retention_in_user_roi'] is not None else 'n/a'} "
                  f"outer_corners={item['outside_corner_mask_occupancy']:.3f} "
                  f"margin={item['boundary_margin_px']}px")
        print(f"Overall: {'PASS' if passed else 'FAIL'}")
    return 0 if passed else 1


if __name__ == "__main__":
    raise SystemExit(main())
