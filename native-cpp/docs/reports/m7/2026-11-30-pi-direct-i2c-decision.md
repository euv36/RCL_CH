# M7A decision update — direct Pi I²C acquisition

**Date:** 2026-11-30  
**Source:** explicit user clarification in the project conversation.

## Decision

I²C sensor data is delivered directly to Raspberry Pi. For the M7A sensor path, Pi is the I²C master/controller and reads the relevant devices directly. Nano is not an I²C polling proxy and does not relay these samples to Pi through USB `T_ENC`. The decision applies to the planned ADS7828 encoder SIN/COS acquisition, PCF8574 INDEX inputs, and MPU6050 DMP heading path. Other pre-existing Arduino↔Pi USB/serial functions are unaffected and remain outside this decision.

## What this closes

- Pi-vs-Nano I²C master selection is closed in favour of direct Pi acquisition.
- A new USB `T_ENC` transport is not required for these I²C sensor samples.
- The M7A implementation plan must use Pi-owned I²C readers and one Pi runtime polling owner.

## What remains unverified

This decision is not evidence that the physical assembly has been inspected or tested. Gate 0B must still verify the actual schematic/BOM, Pi-side level-shifter direction and voltage domains, device addresses, bus speed, ADS7828 channel mapping and sequential scan timing, PCF8574 pull-ups/polarity and INDEX pulse capture (polling vs interrupt/latch), MPU6050 wiring/address/DMP configuration, and the single runtime process that owns the bus. No I²C/GPIO access or hardware test was performed by recording this decision.

## Documents updated

- `docs/superpowers/specs/2026-11-30-m7a-robot-pose.md`
- `docs/superpowers/plans/2026-11-30-m7a-robot-pose.md`

M7B is unchanged. M7A remains DRAFT until its other software and hardware decisions are approved.
