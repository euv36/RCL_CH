# AGENTS.md — `projects/native-cpp/`

Активный CMake-проект нативной камеры. Любые согласованные camera-stack изменения выполнять здесь. Не модифицировать `../legacy-reference/`.

## Required reading

- `README.md`
- `docs/ARCHITECTURE.md`
- `docs/spec.md` и `docs/implementation_plan.md` — исторический/плановый контекст; сверять с текущими CMake и исходниками
- `docs/superpowers/plans/2026-11-20-camera-audit-refactor.md` — план текущего аудита/refactor; не считать все пункты завершёнными
- `TASKS_LOG.md`, `FIX_LOG.md`, `HANDOFF.md`, `WORK_REPORT_AND_PROMPTS.md`
- `docs/VERIFICATION.md`, `docs/PC_UI_WORKFLOW.md`, `docs/DEPLOY.md`
- Последний пользовательский промпт (разделы 11–14): `../../resources/project-context/localization/PROMPT_LAST_IMPLEMENTATION_SUPPLEMENT_RU.md`.
- Для сложной gate/fisheye задачи: `docs/superpowers/specs/2026-11-21-fisheye-gate-detection-design.md` и исторический аудит `docs/reports/audits/`
- Корневой `resources/agent/WORKING_RULES.md` и Skills, применимые к задаче

## Project facts

- Production baseline: C++20, required, no compiler extensions. C++23 is opt-in via `pi-cxx23-release` and configure-time feature probe.
- Runtime split: `camera_service` (Pi) + `camera_ui` (Windows). Read the PC/Pi workflow before touching networking.
- Source modules: `src/common`, `src/vision`, `src/pi_camera`, `src/laptop`; tests under `tests/{common,vision,pi_camera,laptop,integration,parity}`.
- Root config includes `saved_gates.json` and `imgui.ini`; treat them as runtime/user state. Do not overwrite them casually or include them in Git unless the user explicitly directs it.
- `scripts/deploy_pi_temp.sh` prepares a temporary build at `/tmp/camera_cpp_smoke`; it does not start the service. `scripts/stop_pi_temp.sh` only stops a PID recorded by the temporary smoke procedure. These scripts perform real network actions when explicitly run; never execute them by implication.
- The documented 24+ FPS is a project goal, not an established result. The 2026-11-19 smoke record is short and reported about 10.75 FPS; this does not meet/prove the target.

## Safety and behavior

- The user approved the calibrated ray-LUT + fragment-preserving multi-hypothesis gate architecture and explicitly commanded implementation on 2026-11-23. This authorizes incremental source/test/documentation work in this active C++ tree for gate detection and camera optimization, plus complete ZIP checkpoints. It does not authorize SSH/Pi deployment, changing live V4L2 or calibration/runtime files, serial/UART, robot motion or firmware actions.
- No Pi/serial/camera/robot actions, deploy, service stop/start, V4L2 changes, config writes, firmware flashing or Git push without explicit current approval.
- Treat all network addresses in scripts/docs as stale defaults/examples until confirmed for the current session.
- Do not use the retired text camera UART protocol when the combined `robot_core`/`mega_fw` stack owns `/dev/serial0`. Confirm integration profile; the documented combined-stack arrangement uses camera `--no-serial`.
- Never hard-code gate colours or fixed RGB/HSV/LAB thresholds. G1/G2 calibrate from samples on the actual field. G3 is the ball in the user's stated semantics; do not modify G3 when working only on gate detection.
- Preserve exact RGB/BGR and coordinate-transform contracts. Do not infer fisheye projection from the marketing string “180°”; the vendor nominal specification recorded in the audit is about 195° HFOV / 123° VFOV, and per-device calibration is still required.
- Reuse buffers, use RAII, avoid unsafe ownership/races, use bounded thread count, and profile before speculative optimisation.

## Verification discipline

Before marking any task complete, run its named targeted tests, then the relevant broader suite. Record OS, compiler, CMake version, preset, dependencies, commands, output and skipped tests. Hardware claims require real hardware evidence. Use `superpowers/verification-before-completion/SKILL.md` before final claims.

## Mandatory gate-feature workflow

For every gate/vision feature, follow `docs/GATE_AND_CAMERA_OPTIMIZATION_WORKFLOW_RU.md` and use `docs/GATE_FEATURE_EXECUTION_PROMPT_RU.md` as the per-feature task prompt after approval. The user explicitly requires a camera optimization pass, independent code review, verification and a complete self-contained ZIP checkpoint **after each implemented function**, not merely at the end of the gate subsystem.

Also follow the latest user prompt supplement for the full 12-stage project sequence and performance evidence (average/minimum FPS, processing latency, per-stage time, RAM, CPU, dropped frames, ASan/UBSan, warnings and clang-tidy when available). Do not treat short smoke as stability evidence or trade detection quality for FPS. Do not batch multiple gate features before profiling/review/archive. Capture comparable before/after pipeline measurements; preserve detector accuracy and uncertainty semantics. If real Pi profiling is unavailable, mark Pi performance unverified. The workflow itself is not a generic authorization. For this gate/camera scope, the user explicitly approved the architecture and commanded implementation on 2026-11-23; that approval gate is satisfied. Continue only this agreed source/test/docs/checkpoint scope. Pi deployment, live camera/V4L2/runtime config, network/firewall, serial/UART, robot motion and firmware still require separate current approval.


## Current approved gate implementation increment — 2026-11-23

User explicitly approved the architecture and authorized implementation. The first increment adds adaptive field/carpet ROI masking that excludes wall/background outside the field while retaining a 24 px (at 640x360) goal-edge band, plus pre-clustering fragment preservation and additive JSON diagnostics. It does NOT yet implement a calibrated fisheye ray-LUT or geometric/multi-hypothesis gate model. User-provided sample frames and limits are in `tests/data/gate_field_samples/`. See `docs/superpowers/specs/2026-11-21-fisheye-gate-detection-design.md` §17 and `docs/superpowers/plans/2026-11-23-field-region-and-fragment-preservation.md`.

Remote Pi deployment/live camera/V4L2, saved color-calibration writes, network/firewall, serial, robot and firmware remain outside the current authorization; do not perform them. User will run the supplied commands on the field.
