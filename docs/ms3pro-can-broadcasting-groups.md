# MS3Pro CAN broadcasting reference

This reference covers all **64 Advanced Real-Time Data Broadcasting groups (00–63)** listed in the MS3Pro 1.6.2 TunerStudio definition, plus all **five Simplified Dash frames**. It uses the published wire tables for byte layout and calls out discrepancies with the vendor DBC or the 1.6.2 group labels where identified. Live frames from the C-10 were unavailable for validation.

## Bus and decoding

| Setting | Simplified Dash | Advanced Real-Time Data |
|---|---|---|
| TunerStudio menu under CAN Bus / Testmodes | Dash Broadcasting | CAN Realtime Data Broadcasting |
| Default base CAN ID | 1512 (`0x5E8`) | 1520 (`0x5F0`) |
| Frame ID | Base plus frame index, 0–4 | Base plus decimal group number, 0–63 |
| Update rate | 50 Hz per frame in MS3 Automatic mode | Off or 1, 2, 5, 10, 20, 50, or 100 Hz per group |

Both formats use standard 11-bit CAN identifiers, 500 kbit/s, and eight-byte payloads. The tables use zero-based payload offsets and inclusive byte ranges. Read multibyte values in big-endian order and sign-extend signed values before scaling. Multiply the raw value by the factor in the Scale column. The offset is zero for the listed numeric fields. Treat unassigned bytes as reserved. Raw flag fields use bit masks.

## C-10 gauge quick reference

| Reading | Frame | Bytes or mask |
|---|---|---|
| Tachometer | Simplified `0x5E8` | 2–3 |
| Coolant temperature | Simplified `0x5E8` | 4–5 |
| Battery voltage | Simplified `0x5EB` | 0–1 |
| Oil pressure after the planned wiring swap | Simplified `0x5EB` | 2–3, Generic Sensor 1 |
| Fuel pressure | Simplified `0x5EB` | 4–5, Generic Sensor 2 |
| Vehicle speed | Simplified `0x5EC` | 0–1, VSS1 |
| Dual widebands | Advanced group 31, `0x60F` | Pick one cylinder byte mapped to each EGO input |
| Full crank/cam sync | Advanced group 10, `0x5FA` | Byte 0, mask `0x80` |
| Sync-loss count and reason | Advanced group 43, `0x61B` | Bytes 0 and 1 |
| Check-engine fault flags | Advanced group 54, `0x626` | 2–3 |
| Check-engine fault code | Advanced group 51, `0x623` | 7 |

### Generic Sensor scaling

For Simplified `0x5EB` and Advanced groups 13–16, the 2016 protocol PDF says to multiply Generic Sensor values by **0.1**. Both published DBCs specify **0.01**. The 1.6.2 TunerStudio definition also uses 0.1 for its runtime Generic Sensor channels. That definition supports the PDF interpretation but describes serial runtime data. Before relying on pressure alerts, compare a captured CAN value with the same reading in TunerStudio. At 60.0 psi, raw **600** (`02 58`) confirms the 0.1 scale and raw **6000** (`17 70`) confirms 0.01.

## Simplified Dash Broadcasting

### Dash frame 0 · `0x5E8` · Engine, coolant, and throttle

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `map` | Manifold absolute pressure | int16 | 0.1 | kPa |
| 2–3 | `rpm` | Engine speed | uint16 | 1 | RPM |
| 4–5 | `clt` | Coolant temperature | int16 | 0.1 | °F |
| 6–7 | `tps` | Throttle opening | int16 | 0.1 | % |

### Dash frame 1 · `0x5E9` · Fuel pulse width, intake temperature, and spark

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `pw1` | Injector pulse width 1 | uint16 | 0.001 | ms |
| 2–3 | `pw2` | Injector pulse width 2 | uint16 | 0.001 | ms |
| 4–5 | `mat` | Intake air temperature | int16 | 0.1 | °F |
| 6–7 | `adv_deg` | Final spark advance | int16 | 0.1 | °BTDC |

### Dash frame 2 · `0x5EA` · AFR and cylinder 1 fuel delivery

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0 | `afrgt1` | Target AFR 1 | uint8 | 0.1 | AFR |
| 1 | `AFR1` | Measured AFR for cylinder 1 | uint8 | 0.1 | AFR |
| 2–3 | `EGOcor1` | Oxygen feedback correction 1 | int16 | 0.1 | % |
| 4–5 | `egt1` | Exhaust temperature channel 1 | int16 | 0.1 | °F |
| 6–7 | `pwseq1` | Cylinder 1 injector pulse width | int16 | 0.001 | ms |

### Dash frame 3 · `0x5EB` · Voltage, generic sensors, and knock

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `batt` | ECU battery voltage | int16 | 0.1 | V |
| 2–3 | `sensors1` | Calibrated generic channel 1 | int16 | 0.1 (PDF) / 0.01 (DBC) | Configured unit |
| 4–5 | `sensors2` | Calibrated generic channel 2 | int16 | 0.1 (PDF) / 0.01 (DBC) | Configured unit |
| 6 | `knk_rtd` | Timing retard from knock control | uint8 | 0.1 | ° |
| 7 | Reserved | Unassigned | — | — | — |

### Dash frame 4 · `0x5EC` · Vehicle speed and interventions

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `VSS1` | Vehicle speed channel 1 | uint16 | 0.1 | m/s |
| 2–3 | `tc_retard` | Traction-control timing retard | int16 | 0.1 | ° |
| 4–5 | `launch_timing` | Launch ignition timing | int16 | 0.1 | ° |
| 6–7 | Reserved | Reserved | — | — | — |

## Advanced Real-Time Data Broadcasting

### Group 00 · Engine speed and primary injection

Default standard CAN ID **`0x5F0`** (1520 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `seconds` | ECU uptime | uint16 | 1 | s |
| 2–3 | `pw1` | Injector pulse width 1 | uint16 | 0.001 | ms |
| 4–5 | `pw2` | Injector pulse width 2 | uint16 | 0.001 | ms |
| 6–7 | `rpm` | Engine speed | uint16 | 1 | RPM |

### Group 01 · Ignition, engine flags, and AFR targets

Default standard CAN ID **`0x5F1`** (1521 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `adv_deg` | Final spark advance | int16 | 0.1 | °BTDC |
| 2 | `squirt` | Injector event flags | uint8 | 1 | None |
| 3 | `engine` | Engine operating-state flags | uint8 | 1 | None |
| 4 | `afrgt1` | AFR target 1 | uint8 | 0.1 | AFR |
| 5 | `afrgt2` | AFR target 2 | uint8 | 0.1 | AFR |
| 6 | `wbo2_en1` | Reserved wideband-enable slot 1 | — | — | — |
| 7 | `wbo2_en2` | Reserved wideband-enable slot 2 | — | — | — |

### Group 02 · Air pressure and engine temperatures

Default standard CAN ID **`0x5F2`** (1522 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `baro` | Ambient barometric pressure | int16 | 0.1 | kPa |
| 2–3 | `map` | Manifold absolute pressure | int16 | 0.1 | kPa |
| 4–5 | `mat` | Intake air temperature | int16 | 0.1 | °F |
| 6–7 | `clt` | Coolant temperature | int16 | 0.1 | °F |

### Group 03 · Throttle, voltage, and legacy AFR

Default standard CAN ID **`0x5F3`** (1523 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `tps` | Throttle opening | int16 | 0.1 | % |
| 2–3 | `batt` | ECU battery voltage | int16 | 0.1 | V |
| 4–5 | `afr1_old` | Legacy measured AFR 1 | int16 | 0.1 | AFR |
| 6–7 | `afr2_old` | Legacy measured AFR 2 | int16 | 0.1 | AFR |

The two legacy AFR fields are deprecated on MS3. Use groups 31 and 32 for per-cylinder AFR.

### Group 04 · Knock and fuel corrections

Default standard CAN ID **`0x5F4`** (1524 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `knock` | Knock input level | int16 | 0.1 | % |
| 2–3 | `egocor1` | Oxygen feedback correction 1 | int16 | 0.1 | % |
| 4–5 | `egocor2` | Oxygen feedback correction 2 | int16 | 0.1 | % |
| 6–7 | `aircor` | Air density correction | int16 | 0.1 | % |

### Group 05 · Warmup, transient fuel, and barometric corrections

Default standard CAN ID **`0x5F5`** (1525 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `warmcor` | Warmup enrichment | int16 | 0.1 | % |
| 2–3 | `tpsaccel` | Throttle-triggered enrichment | int16 | 0.1 | % |
| 4–5 | `tpsfuelcut` | Throttle-triggered fuel-cut multiplier | int16 | 0.1 | % |
| 6–7 | `barocor` | Barometric fueling correction | int16 | 0.1 | % |

### Group 06 · Total fuel correction, VE, and idle position

Default standard CAN ID **`0x5F6`** (1526 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `totalcor` | Combined fuel correction | int16 | 0.1 | % |
| 2–3 | `ve1` | Volumetric efficiency 1 | int16 | 0.1 | % |
| 4–5 | `ve2` | Volumetric efficiency 2 | int16 | 0.1 | % |
| 6–7 | `iacstep` | Idle stepper position | int16 |  | step duty% |

### Group 07 · Cold timing and rates of change

Default standard CAN ID **`0x5F7`** (1527 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `cold_adv_deg` | Cold engine timing adjustment | int16 | 0.1 | ° |
| 2–3 | `TPSdot` | Throttle rate | int16 | 0.1 | %/s |
| 4–5 | `MAPdot` | Manifold pressure rate | int16 | 1 | kPa/s |
| 6–7 | `RPMdot` | Engine speed rate | int16 | 10 | RPM/s |

### Group 08 · Airflow and fuel load

Default standard CAN ID **`0x5F8`** (1528 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `MAFload` | Airflow-derived load | int16 | 0.1 | % |
| 2–3 | `fuelload` | Fuel table load | int16 | 0.1 | % |
| 4–5 | `fuelcor` | Fuel correction | int16 | 0.1 | % |
| 6–7 | `MAF` | Mass airflow | int16 | 0.01 | g/s |

### Group 09 · Legacy O₂ signals and ignition dwell

Default standard CAN ID **`0x5F9`** (1529 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `egoV1` | Legacy O₂ input voltage 1 | int16 | 0.01 | V |
| 2–3 | `egoV2` | Legacy O₂ input voltage 2 | int16 | 0.01 | V |
| 4–5 | `dwell` | Primary coil charge time | uint16 | 0.1 | ms |
| 6–7 | `dwell_trl` | Trailing coil charge time | uint16 | 0.1 | ms |

The two legacy O₂ voltage fields are deprecated on MS3. Groups 34–37 provide the multi-channel readings.

### Group 10 · ECU status flags

Default standard CAN ID **`0x5FA`** (1530 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0 | `status1` | Primary status flags | uint8 | 1 | None |
| 1 | `status2` | Secondary status flags | uint8 | 1 | None |
| 2 | `status3` | ECU status 3 | uint8 | 1 | None |
| 3 | `status4` | ECU status 4 | uint8 | 1 | None |
| 4–5 | `status5` | ECU status 5 | int16 | 1 | None |
| 6 | `status6` | ECU status 6 | uint8 | 1 | None |
| 7 | `status7` | ECU status 7 | uint8 | 1 | None |

`status1` bit 3 (`0x08`) means RPM synced. Bit 7 (`0x80`) means full RPM sync. The 1.6.2 TunerStudio Check Engine indicator checks `status7 & 0x40`. The CAN table places `status7` at byte 7. Verify that bit against the live TunerStudio indicator if you want to mirror the lamp exactly.

### Group 11 · Secondary load and predicted air temperature

Default standard CAN ID **`0x5FB`** (1531 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `fuelload2` | Secondary fuel load | int16 | 0.1 | % |
| 2–3 | `ignload` | Ignition load | int16 | 0.1 | % |
| 4–5 | `ignload2` | Secondary ignition load | int16 | 0.1 | % |
| 6–7 | `airtemp` | Calculated intake charge temperature | int16 | 0.1 | °F |

### Group 12 · Wall wetting

Default standard CAN ID **`0x5FC`** (1532 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–3 | `wallfuel1` | Wall-film fuel estimate 1 | int32 | 0.01 | µs |
| 4–7 | `wallfuel2` | Wall-film fuel estimate 2 | int32 | 0.01 | µs |

### Group 13 · Generic Sensors 1–4

Default standard CAN ID **`0x5FD`** (1533 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `sensors1` | Calibrated generic channel 1 | int16 | 0.1 (PDF) / 0.01 (DBC) | Configured unit |
| 2–3 | `sensors2` | Calibrated generic channel 2 | int16 | 0.1 (PDF) / 0.01 (DBC) | Configured unit |
| 4–5 | `sensors3` | Calibrated generic channel 3 | int16 | 0.1 (PDF) / 0.01 (DBC) | Configured unit |
| 6–7 | `sensors4` | Calibrated generic channel 4 | int16 | 0.1 (PDF) / 0.01 (DBC) | Configured unit |

### Group 14 · Generic Sensors 5–8

Default standard CAN ID **`0x5FE`** (1534 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `sensors5` | Calibrated generic channel 5 | int16 | 0.1 (PDF) / 0.01 (DBC) | Configured unit |
| 2–3 | `sensors6` | Calibrated generic channel 6 | int16 | 0.1 (PDF) / 0.01 (DBC) | Configured unit |
| 4–5 | `sensors7` | Calibrated generic channel 7 | int16 | 0.1 (PDF) / 0.01 (DBC) | Configured unit |
| 6–7 | `sensors8` | Calibrated generic channel 8 | int16 | 0.1 (PDF) / 0.01 (DBC) | Configured unit |

### Group 15 · Generic Sensors 9–12

Default standard CAN ID **`0x5FF`** (1535 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `sensors9` | Calibrated generic channel 9 | int16 | 0.1 (PDF) / 0.01 (DBC) | Configured unit |
| 2–3 | `sensors10` | Calibrated generic channel 10 | int16 | 0.1 (PDF) / 0.01 (DBC) | Configured unit |
| 4–5 | `sensors11` | Calibrated generic channel 11 | int16 | 0.1 (PDF) / 0.01 (DBC) | Configured unit |
| 6–7 | `sensors12` | Calibrated generic channel 12 | int16 | 0.1 (PDF) / 0.01 (DBC) | Configured unit |

### Group 16 · Generic Sensors 13–16

Default standard CAN ID **`0x600`** (1536 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `sensors13` | Calibrated generic channel 13 | int16 | 0.1 (PDF) / 0.01 (DBC) | Configured unit |
| 2–3 | `sensors14` | Calibrated generic channel 14 | int16 | 0.1 (PDF) / 0.01 (DBC) | Configured unit |
| 4–5 | `sensors15` | Calibrated generic channel 15 | int16 | 0.1 (PDF) / 0.01 (DBC) | Configured unit |
| 6–7 | `sensors16` | Calibrated generic channel 16 | int16 | 0.1 (PDF) / 0.01 (DBC) | Configured unit |

### Group 17 · Boost and airflow sensor voltage

Default standard CAN ID **`0x601`** (1537 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `boost_targ_1` | Boost target 1 | int16 | 0.1 | kPa |
| 2–3 | `boost_targ_2` | Boost target 2 | int16 | 0.1 | kPa |
| 4 | `boostduty` | Boost valve duty 1 | uint8 | 1 | % |
| 5 | `boostduty2` | Boost valve duty 2 | uint8 | 1 | % |
| 6–7 | `maf_volts` | MAF signal voltage | int16 | 0.001 | V |

The PDF marks the boost targets signed, while the vendor DBC marks them unsigned. Confirm the expected interpretation if your application needs values around the sign boundary.

### Group 18 · Sequential injection 1–4

Default standard CAN ID **`0x602`** (1538 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `pwseq1` | Cylinder 1 injector pulse width | int16 | 0.001 | ms |
| 2–3 | `pwseq2` | Cylinder 2 injector pulse width | int16 | 0.001 | ms |
| 4–5 | `pwseq3` | Cylinder 3 injector pulse width | int16 | 0.001 | ms |
| 6–7 | `pwseq4` | Cylinder 4 injector pulse width | int16 | 0.001 | ms |

### Group 19 · Sequential injection 5–8

Default standard CAN ID **`0x603`** (1539 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `pwseq5` | Cylinder 5 injector pulse width | int16 | 0.001 | ms |
| 2–3 | `pwseq6` | Cylinder 6 injector pulse width | int16 | 0.001 | ms |
| 4–5 | `pwseq7` | Cylinder 7 injector pulse width | int16 | 0.001 | ms |
| 6–7 | `pwseq8` | Cylinder 8 injector pulse width | int16 | 0.001 | ms |

### Group 20 · Sequential injection 9–12

Default standard CAN ID **`0x604`** (1540 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `pwseq9` | Cylinder 9 injector pulse width | int16 | 0.001 | ms |
| 2–3 | `pwseq10` | Cylinder 10 injector pulse width | int16 | 0.001 | ms |
| 4–5 | `pwseq11` | Cylinder 11 injector pulse width | int16 | 0.001 | ms |
| 6–7 | `pwseq12` | Cylinder 12 injector pulse width | int16 | 0.001 | ms |

### Group 21 · Sequential injection 13–16

Default standard CAN ID **`0x605`** (1541 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `pwseq13` | Cylinder 13 injector pulse width | int16 | 0.001 | ms |
| 2–3 | `pwseq14` | Cylinder 14 injector pulse width | int16 | 0.001 | ms |
| 4–5 | `pwseq15` | Cylinder 15 injector pulse width | int16 | 0.001 | ms |
| 6–7 | `pwseq16` | Cylinder 16 injector pulse width | int16 | 0.001 | ms |

### Group 22 · Exhaust gas temperatures 1–4

Default standard CAN ID **`0x606`** (1542 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `egt1` | Exhaust temperature channel 1 | int16 | 0.1 | °F |
| 2–3 | `egt2` | Exhaust temperature channel 2 | int16 | 0.1 | °F |
| 4–5 | `egt3` | Exhaust temperature channel 3 | int16 | 0.1 | °F |
| 6–7 | `egt4` | Exhaust temperature channel 4 | int16 | 0.1 | °F |

### Group 23 · Exhaust gas temperatures 5–8

Default standard CAN ID **`0x607`** (1543 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `egt5` | Exhaust temperature channel 5 | int16 | 0.1 | °F |
| 2–3 | `egt6` | Exhaust temperature channel 6 | int16 | 0.1 | °F |
| 4–5 | `egt7` | Exhaust temperature channel 7 | int16 | 0.1 | °F |
| 6–7 | `egt8` | Exhaust temperature channel 8 | int16 | 0.1 | °F |

### Group 24 · Exhaust gas temperatures 9–12

Default standard CAN ID **`0x608`** (1544 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `egt9` | Exhaust temperature channel 9 | int16 | 0.1 | °F |
| 2–3 | `egt10` | Exhaust temperature channel 10 | int16 | 0.1 | °F |
| 4–5 | `egt11` | Exhaust temperature channel 11 | int16 | 0.1 | °F |
| 6–7 | `egt12` | Exhaust temperature channel 12 | int16 | 0.1 | °F |

### Group 25 · Exhaust gas temperatures 13–16

Default standard CAN ID **`0x609`** (1545 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `egt13` | Exhaust temperature channel 13 | int16 | 0.1 | °F |
| 2–3 | `egt14` | Exhaust temperature channel 14 | int16 | 0.1 | °F |
| 4–5 | `egt15` | Exhaust temperature channel 15 | int16 | 0.1 | °F |
| 6–7 | `egt16` | Exhaust temperature channel 16 | int16 | 0.1 | °F |

### Group 26 · Nitrous system

Default standard CAN ID **`0x60A`** (1546 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0 | `nitrous1_duty` | Nitrous solenoid 1 duty | uint8 | 1 | % |
| 1 | `nitrous2_duty` | Nitrous solenoid 2 duty | uint8 | 1 | % |
| 2–3 | `nitrous_timer_out` | Nitrous elapsed timer | uint16 | 0.001 | s |
| 4–5 | `n2o_addfuel` | Added injector pulse width | int16 | 0.001 | ms |
| 6–7 | `n2o_retard` | Nitrous timing retard | int16 | 0.1 | ° |

### Group 27 · CAN pulse inputs

Default standard CAN ID **`0x60B`** (1547 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `canpwmin1` | Remote pulse input 1 | int16 | 1 | None |
| 2–3 | `canpwmin2` | Remote pulse input 2 | int16 | 1 | None |
| 4–5 | `canpwmin3` | Remote pulse input 3 | int16 | 1 | None |
| 6–7 | `canpwmin4` | Remote pulse input 4 | int16 | 1 | None |

### Group 28 · Idle target, throttle ADC, and calculation loads

Default standard CAN ID **`0x60C`** (1548 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `cl_idle_targ_rpm` | Target idle speed | uint16 | 1 | RPM |
| 2–3 | `tpsadc` | Raw throttle ADC count | int16 | 1 | None |
| 4–5 | `eaeload` | Wall-wetting model load | int16 | 0.1 | % |
| 6–7 | `afload` | AFR table load | int16 | 0.1 | % |

### Group 29 · Wall-wetting corrections and vehicle acceleration

Default standard CAN ID **`0x60D`** (1549 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `EAEfcor1` | Wall-wetting correction 1 | uint16 | 0.1 | % |
| 2–3 | `EAEfcor2` | Wall-wetting correction 2 | uint16 | 0.1 | % |
| 4–5 | `VSS1dot` | Speed channel 1 rate | int16 | 0.1 | m/s² |
| 6–7 | `VSS2dot` | Speed channel 2 rate | int16 | 0.1 | m/s² |

### Group 30 · Accelerometer, audio, and water injection

Default standard CAN ID **`0x60E`** (1550 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `accelx` | Longitudinal or configured X axis | int16 | 0.001 | m/s² |
| 2–3 | `accely` | Configured Y axis | int16 | 0.001 | m/s² |
| 4–5 | `accelz` | Configured Z axis | int16 | 0.001 | m/s² |
| 6 | `stream_level` | Audio level | uint8 | 1 | None |
| 7 | `water_duty` | Water injection duty | uint8 | 1 | % |

### Group 31 · Measured AFR 1–8

Default standard CAN ID **`0x60F`** (1551 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0 | `AFR1` | Measured AFR assigned to cylinder 1 | uint8 | 0.1 | AFR |
| 1 | `AFR2` | Measured AFR assigned to cylinder 2 | uint8 | 0.1 | AFR |
| 2 | `AFR3` | Measured AFR assigned to cylinder 3 | uint8 | 0.1 | AFR |
| 3 | `AFR4` | Measured AFR assigned to cylinder 4 | uint8 | 0.1 | AFR |
| 4 | `AFR5` | Measured AFR assigned to cylinder 5 | uint8 | 0.1 | AFR |
| 5 | `AFR6` | Measured AFR assigned to cylinder 6 | uint8 | 0.1 | AFR |
| 6 | `AFR7` | Measured AFR assigned to cylinder 7 | uint8 | 0.1 | AFR |
| 7 | `AFR8` | Measured AFR assigned to cylinder 8 | uint8 | 0.1 | AFR |

On this MS3Pro, AFR channels follow the tune’s cylinder-to-EGO assignments. The 1.6.2 TunerStudio menu label mentions AFR0 as well. The published wire layout and DBC allocate eight bytes to AFR1 through AFR8.

### Group 32 · Measured AFR 9–16

Default standard CAN ID **`0x610`** (1552 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0 | `AFR9` | Measured AFR assigned to cylinder 9 | uint8 | 0.1 | AFR |
| 1 | `AFR10` | Measured AFR assigned to cylinder 10 | uint8 | 0.1 | AFR |
| 2 | `AFR11` | Measured AFR assigned to cylinder 11 | uint8 | 0.1 | AFR |
| 3 | `AFR12` | Measured AFR assigned to cylinder 12 | uint8 | 0.1 | AFR |
| 4 | `AFR13` | Measured AFR assigned to cylinder 13 | uint8 | 0.1 | AFR |
| 5 | `AFR14` | Measured AFR assigned to cylinder 14 | uint8 | 0.1 | AFR |
| 6 | `AFR15` | Measured AFR assigned to cylinder 15 | uint8 | 0.1 | AFR |
| 7 | `AFR16` | Measured AFR assigned to cylinder 16 | uint8 | 0.1 | AFR |

### Group 33 · Generic PWM, gear, and status

Default standard CAN ID **`0x611`** (1553 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0 | `duty_pwm 1` | Generic PWM channel 1 duty | uint8 | 1 | % |
| 1 | `duty_pwm 2` | Generic PWM channel 2 duty | uint8 | 1 | % |
| 2 | `duty_pwm 3` | Generic PWM channel 3 duty | uint8 | 1 | % |
| 3 | `duty_pwm 4` | Generic PWM channel 4 duty | uint8 | 1 | % |
| 4 | `duty_pwm 5` | Generic PWM channel 5 duty | uint8 | 1 | % |
| 5 | `duty_pwm 6` | Generic PWM channel 6 duty | uint8 | 1 | % |
| 6 | `gear` | Reported gear | int8 | 1 | None |
| 7 | `status8` | ECU status 8 | uint8 | 1 | None |

The PDF marks gear signed and the DBC marks it unsigned. Check the live encoding of sentinel values before using them. The 1.6.2 group menu calls byte 7 `timingerr`, while the published wire table calls it `status8`.

### Group 34 · O₂ input voltages 1–4

Default standard CAN ID **`0x612`** (1554 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `EGOv1` | O₂ input 1 voltage | int16 | 0.00489 | V |
| 2–3 | `EGOv2` | O₂ input 2 voltage | int16 | 0.00489 | V |
| 4–5 | `EGOv3` | O₂ input 3 voltage | int16 | 0.00489 | V |
| 6–7 | `EGOv4` | O₂ input 4 voltage | int16 | 0.00489 | V |

### Group 35 · O₂ input voltages 5–8

Default standard CAN ID **`0x613`** (1555 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `EGOv5` | O₂ input 5 voltage | int16 | 0.00489 | V |
| 2–3 | `EGOv6` | O₂ input 6 voltage | int16 | 0.00489 | V |
| 4–5 | `EGOv7` | O₂ input 7 voltage | int16 | 0.00489 | V |
| 6–7 | `EGOv8` | O₂ input 8 voltage | int16 | 0.00489 | V |

### Group 36 · O₂ input voltages 9–12

Default standard CAN ID **`0x614`** (1556 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `EGOv9` | O₂ input 9 voltage | int16 | 0.00489 | V |
| 2–3 | `EGOv10` | O₂ input 10 voltage | int16 | 0.00489 | V |
| 4–5 | `EGOv11` | O₂ input 11 voltage | int16 | 0.00489 | V |
| 6–7 | `EGOv12` | O₂ input 12 voltage | int16 | 0.00489 | V |

### Group 37 · O₂ input voltages 13–16

Default standard CAN ID **`0x615`** (1557 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `EGOv13` | O₂ input 13 voltage | int16 | 0.00489 | V |
| 2–3 | `EGOv14` | O₂ input 14 voltage | int16 | 0.00489 | V |
| 4–5 | `EGOv15` | O₂ input 15 voltage | int16 | 0.00489 | V |
| 6–7 | `EGOv16` | O₂ input 16 voltage | int16 | 0.00489 | V |

### Group 38 · O₂ fuel corrections 1–4

Default standard CAN ID **`0x616`** (1558 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `EGOcor1` | Oxygen feedback correction 1 | int16 | 0.1 | % |
| 2–3 | `EGOcor2` | Oxygen feedback correction 2 | int16 | 0.1 | % |
| 4–5 | `EGOcor3` | Oxygen feedback correction 3 | int16 | 0.1 | % |
| 6–7 | `EGOcor4` | Oxygen feedback correction 4 | int16 | 0.1 | % |

### Group 39 · O₂ fuel corrections 5–8

Default standard CAN ID **`0x617`** (1559 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `EGOcor5` | Oxygen feedback correction 5 | int16 | 0.1 | % |
| 2–3 | `EGOcor6` | Oxygen feedback correction 6 | int16 | 0.1 | % |
| 4–5 | `EGOcor7` | Oxygen feedback correction 7 | int16 | 0.1 | % |
| 6–7 | `EGOcor8` | Oxygen feedback correction 8 | int16 | 0.1 | % |

### Group 40 · O₂ fuel corrections 9–12

Default standard CAN ID **`0x618`** (1560 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `EGOcor9` | Oxygen feedback correction 9 | int16 | 0.1 | % |
| 2–3 | `EGOcor10` | Oxygen feedback correction 10 | int16 | 0.1 | % |
| 4–5 | `EGOcor11` | Oxygen feedback correction 11 | int16 | 0.1 | % |
| 6–7 | `EGOcor12` | Oxygen feedback correction 12 | int16 | 0.1 | % |

### Group 41 · O₂ fuel corrections 13–16

Default standard CAN ID **`0x619`** (1561 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `EGOcor13` | Oxygen feedback correction 13 | int16 | 0.1 | % |
| 2–3 | `EGOcor14` | Oxygen feedback correction 14 | int16 | 0.1 | % |
| 4–5 | `EGOcor15` | Oxygen feedback correction 15 | int16 | 0.1 | % |
| 6–7 | `EGOcor16` | Oxygen feedback correction 16 | int16 | 0.1 | % |

### Group 42 · Vehicle speeds

Default standard CAN ID **`0x61A`** (1562 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `VSS1` | Vehicle speed channel 1 | uint16 | 0.1 | m/s |
| 2–3 | `VSS2` | Vehicle speed channel 2 | uint16 | 0.1 | m/s |
| 4–5 | `VSS3` | Vehicle speed channel 3 | uint16 | 0.1 | m/s |
| 6–7 | `VSS4` | Vehicle speed channel 4 | uint16 | 0.1 | m/s |

### Group 43 · Sync-loss diagnostics, SD logging, and timing error

Default standard CAN ID **`0x61B`** (1563 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0 | `synccnt` | Number of sync losses | uint8 | 1 | None |
| 1 | `syncreason` | Last sync-loss reason | uint8 | 1 | None |
| 2–3 | `sd_filenum` | SD log number | uint16 | 1 | None |
| 4 | `sd_error` | SD error code | uint8 | 1 | None |
| 5 | `sd_phase` | SD logging phase | uint8 | 1 | None |
| 6 | `sd_status` | SD status flags | uint8 | 1 | None |
| 7 | `timing_err` | Ignition timing error | int8 | 1 | % |

The counter and reason describe sync-loss events. Read group 10 for current sync state.

### Group 44 · Measured cam angles

Default standard CAN ID **`0x61C`** (1564 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `vvt_ang1` | Measured cam angle 1 | int16 | 0.1 | ° |
| 2–3 | `vvt_ang2` | Measured cam angle 2 | int16 | 0.1 | ° |
| 4–5 | `vvt_ang3` | Measured cam angle 3 | int16 | 0.1 | ° |
| 6–7 | `vvt_ang4` | Measured cam angle 4 | int16 | 0.1 | ° |

The 2016 protocol PDF specifies 0.1° per count for these values. The older DBC specifies 1° per count. Verify scaling against a known angle.

### Group 45 · Target cam angles

Default standard CAN ID **`0x61D`** (1565 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `vvt_target1` | Requested cam angle 1 | int16 | 0.1 | ° |
| 2–3 | `vvt_target2` | Requested cam angle 2 | int16 | 0.1 | ° |
| 4–5 | `vvt_target3` | Requested cam angle 3 | int16 | 0.1 | ° |
| 6–7 | `vvt_target4` | Requested cam angle 4 | int16 | 0.1 | ° |

The 2016 protocol PDF specifies 0.1° per count for these values. The older DBC specifies 1° per count. Verify scaling against a known angle.

### Group 46 · Cam-control duty and injection timing

Default standard CAN ID **`0x61E`** (1566 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0 | `vvt_duty1` | Cam actuator duty 1 | uint8 | 0.392 | % |
| 1 | `vvt_duty2` | Cam actuator duty 2 | uint8 | 0.392 | % |
| 2 | `vvt_duty3` | Cam actuator duty 3 | uint8 | 0.392 | % |
| 3 | `vvt_duty4` | Cam actuator duty 4 | uint8 | 0.392 | % |
| 4–5 | `inj_timing_pri` | Primary injection timing | int16 | 0.1 | °BTDC |
| 6–7 | `inj_timing_sec` | Secondary injection timing | int16 | 0.1 | °BTDC |

### Group 47 · Ethanol, throttle enrichment, and shaft speeds

Default standard CAN ID **`0x61F`** (1567 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `fuel_pct` | Ethanol content | int16 | 0.1 | % |
| 2–3 | `tps_accel` | Throttle-rate enrichment | int16 | 0.1 | % |
| 4–5 | `SS1` | Shaft speed channel 1 | uint16 | 10 | RPM |
| 6–7 | `SS2` | Shaft speed channel 2 | uint16 | 10 | RPM |

### Group 48 · Cylinder knock 1–8

Default standard CAN ID **`0x620`** (1568 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0 | `knock_cyl1` | Knock level for cylinder 1 | uint8 | 0.4 | % |
| 1 | `knock_cyl2` | Knock level for cylinder 2 | uint8 | 0.4 | % |
| 2 | `knock_cyl3` | Knock level for cylinder 3 | uint8 | 0.4 | % |
| 3 | `knock_cyl4` | Knock level for cylinder 4 | uint8 | 0.4 | % |
| 4 | `knock_cyl5` | Knock level for cylinder 5 | uint8 | 0.4 | % |
| 5 | `knock_cyl6` | Knock level for cylinder 6 | uint8 | 0.4 | % |
| 6 | `knock_cyl7` | Knock level for cylinder 7 | uint8 | 0.4 | % |
| 7 | `knock_cyl8` | Knock level for cylinder 8 | uint8 | 0.4 | % |

### Group 49 · Cylinder knock 9–16

Default standard CAN ID **`0x621`** (1569 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0 | `knock_cyl9` | Knock level for cylinder 9 | uint8 | 0.4 | % |
| 1 | `knock_cyl10` | Knock level for cylinder 10 | uint8 | 0.4 | % |
| 2 | `knock_cyl11` | Knock level for cylinder 11 | uint8 | 0.4 | % |
| 3 | `knock_cyl12` | Knock level for cylinder 12 | uint8 | 0.4 | % |
| 4 | `knock_cyl13` | Knock level for cylinder 13 | uint8 | 0.4 | % |
| 5 | `knock_cyl14` | Knock level for cylinder 14 | uint8 | 0.4 | % |
| 6 | `knock_cyl15` | Knock level for cylinder 15 | uint8 | 0.4 | % |
| 7 | `knock_cyl16` | Knock level for cylinder 16 | uint8 | 0.4 | % |

### Group 50 · Transient fueling and launch retard

Default standard CAN ID **`0x622`** (1570 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `map_accel` | MAP-rate enrichment | int16 | 0.1 | % |
| 2–3 | `total_accel` | Combined acceleration enrichment | int16 | 0.1 | % |
| 4–5 | `launch_timer` | Timer for launch retard | uint16 | 0.001 | s |
| 6–7 | `launch_retard` | Launch timing retard | int16 | 0.1 | ° |

The launch timer starts at byte 4, per the DBC and the PDF’s absolute offset of 404. The PDF’s within-group offset of 5 overlaps the next field.

### Group 51 · ECU port snapshots and CEL code

Default standard CAN ID **`0x623`** (1571 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0 | `porta` | Port A flags | uint8 | 1 | None |
| 1 | `portb` | Port B flags | uint8 | 1 | None |
| 2 | `porte` | Port E/H flags | uint8 | 1 | None |
| 3 | `portk` | Port K flags | uint8 | 1 | None |
| 4 | `portmj` | Port M/J flags | uint8 | 1 | None |
| 5 | `portp` | Port P flags | uint8 | 1 | None |
| 6 | `portt` | Port T flags | uint8 | 1 | None |
| 7 | `cel_errorcode` | Current check-engine code | uint8 | 1 | None |

### Group 52 · CAN I/O, knock retard, and fuel consumption

Default standard CAN ID **`0x624`** (1572 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0 | `canin1` | CAN input flags 1 | uint8 | 1 | None |
| 1 | `canin2` | CAN input flags 2 | uint8 | 1 | None |
| 2 | `canout` | CAN output flags | uint8 | 1 | None |
| 3 | `knk_rtd` | Timing retard from knock control | uint8 | 0.1 | ° |
| 4–5 | `fuelflow` | Fuel flow rate | uint16 | 1 | cc/min |
| 6–7 | `fuelcons` | Fuel consumed per distance | uint16 | 1 | l/km |

### Group 53 · Fuel pressure and temperature

Default standard CAN ID **`0x625`** (1573 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `fuel_press1` | Fuel pressure channel 1 | int16 | 0.1 | kPa |
| 2–3 | `fuel_press2` | Fuel pressure channel 2 | int16 | 0.1 | kPa |
| 4–5 | `fuel_temp1` | Fuel temperature channel 1 | int16 | 0.1 | °F |
| 6–7 | `fuel_temp2` | Fuel temperature channel 2 | int16 | 0.1 | °F |

### Group 54 · Charging, check-engine flags, and pump duty

Default standard CAN ID **`0x626`** (1574 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `batt_cur` | Measured battery current | int16 | 0.1 | A |
| 2–3 | `cel_status` | Primary check-engine fault flags | uint16 | 1 | None |
| 4 | `fp_duty` | Fuel pump output duty | uint8 | 0.392 | % |
| 5 | `alt_duty` | Alternator field duty | uint8 | 1 | % |
| 6 | `load_duty` | Alternator load feedback duty | uint8 | 1 | % |
| 7 | `alt_targv` | Requested charging voltage | uint8 | 0.1 | V |

A nonzero `cel_status` reports one or more primary CEL faults. Useful masks include `0x0004` for the coolant sensor, `0x0040` for RPM sync, `0x1000` for oil pressure, and `0x2000` for fuel pressure. See group 60 for the secondary CEL flags.

### Group 55 · ECU loop time and fuel trims

Default standard CAN ID **`0x627`** (1575 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `looptime` | Main-loop execution time | uint16 | 1 | µs |
| 2–3 | `fueltemp_cor` | Compensation for fuel temperature | uint16 | 0.1 | % |
| 4–5 | `fuelpress_cor` | Compensation for fuel pressure | uint16 | 0.1 | % |
| 6 | `ltt_cor` | Long-term fuel correction | int8 | 0.1 | % |
| 7 | `sp1` | Reserved | — | — | — |

`looptime` is the ECU’s main-loop time in microseconds. Comparing it under matched conditions with broadcasts enabled and disabled can help assess ECU overhead.

### Group 56 · Timing retards and anti-lag fuel

Default standard CAN ID **`0x628`** (1576 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `tc_retard` | Traction-control timing retard | int16 | 0.1 | ° |
| 2–3 | `cel_retard` | Check-engine strategy retard | int16 | 0.1 | ° |
| 4–5 | `fc_retard` | Overrun fuel-cut retard | int16 | 0.1 | ° |
| 6–7 | `als_addfuel` | Extra injector pulse width from anti-lag | int16 | 0.001 | ms |

The 1.6.2 TunerStudio menu labels the last item `ext`; the protocol PDF and older DBC list `als_addfuel` in bytes 6–7. Confirm this field on the ECU before relying on the published interpretation.

### Group 57 · Base timing and timing corrections

Default standard CAN ID **`0x629`** (1577 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `base_advance` | Base spark advance | int16 | 0.1 | ° |
| 2–3 | `idle_cor_advance` | Idle timing correction | int16 | 0.1 | ° |
| 4–5 | `mat_retard` | Intake temperature timing retard | int16 | 0.1 | ° |
| 6–7 | `flex_advance` | Flex fuel timing correction | int16 | 0.1 | ° |

### Group 58 · Ignition tables

Default standard CAN ID **`0x62A`** (1578 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `adv1` | Spark table 1 advance | int16 | 0.1 | ° |
| 2–3 | `adv2` | Spark table 2 advance | int16 | 0.1 | ° |
| 4–5 | `adv3` | Spark table 3 advance | int16 | 0.1 | ° |
| 6–7 | `adv4` | Spark table 4 advance | int16 | 0.1 | ° |

### Group 59 · Rev limit, anti-lag, external timing, and injector dead time

Default standard CAN ID **`0x62B`** (1579 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `revlim_retard` | Soft limiter timing retard | int16 | 0.1 | ° |
| 2–3 | `als_timing` | Anti-lag timing | int16 | 0.1 | ° |
| 4–5 | `ext_advance` | Externally requested advance correction | int16 | 0.1 | ° |
| 6–7 | `deadtime1` | Injector 1 dead time | int16 | 0.001 | ms |

### Group 60 · Launch timing, three-step timing, and secondary CEL flags

Default standard CAN ID **`0x62C`** (1580 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0–1 | `launch_timing` | Launch ignition timing | int16 | 0.1 | ° |
| 2–3 | `step3_timing` | Three-step ignition timing | int16 | 0.1 | ° |
| 4–5 | `vsslaunch_retard` | Speed-based launch retard | int16 | 0.1 | ° |
| 6–7 | `cel_status2` | Secondary check-engine fault flags | uint16 | 1 | None |

The TunerStudio reference documents `cel_status2` bit 0 for a water injection fault and bit 1 for engine shutdown.

### Group 61 · GPS position

Default standard CAN ID **`0x62D`** (1581 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0 | `gps_latdeg` | Latitude degrees | int8 | 1 | ° |
| 1 | `gps_latmin` | Latitude minutes | uint8 | 1 | min |
| 2–3 | `gps_latmmin` | Latitude fractional minutes in thousandths | uint16 | 1 | 0.001 arcmin |
| 4 | `gps_londeg` | Longitude degrees | uint8 | 1 | ° |
| 5 | `gps_lonmin` | Longitude minutes | uint8 | 1 | min |
| 6–7 | `gps_lonmmin` | Longitude fractional minutes in thousandths | uint16 | 1 | 0.001 arcmin |

### Group 62 · GPS status, altitude, speed, and course

Default standard CAN ID **`0x62E`** (1582 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0 | `gps_outstatus` | GPS output flags (bit 0 indicates west longitude) | uint8 | 1 | None |
| 1 | `gps_altk` | Altitude kilometer component | int8 | 1 | km |
| 2–3 | `gps_altm` | Altitude meter component | uint16 | 1 | m |
| 4–5 | `gps_speed` | GPS speed | uint16 | 0.1 | m/s |
| 6–7 | `gps_course` | GPS heading | uint16 | 0.1 | ° |

### Group 63 · Generic closed-loop controller duty

Default standard CAN ID **`0x62F`** (1583 decimal).

| Bytes | Field | Meaning | Raw type | Scale | Unit |
|---|---|---|---|---:|---|
| 0 | `generic_pid_duty 1` | Generic closed-loop duty 1 | uint8 | 0.392 | % |
| 1 | `generic_pid_duty 2` | Generic closed-loop duty 2 | uint8 | 0.392 | % |
| 2–7 | Reserved | Reserved | — | — | — |

## References

- [MegaSquirt CAN broadcast protocol, sections 1–2](https://www.msextra.com/doc/pdf/Megasquirt_CAN_Broadcast.pdf)
- [MegaSquirt Simplified Dash DBC](https://www.msextra.com/doc/pdf/Megasquirt_simplified_dash_broadcast.dbc)
- [MegaSquirt Real-Time Data Broadcasting DBC](https://www.msextra.com/doc/pdf/Megasquirt_CAN-2014-10-27.dbc)
- [MegaSquirt-3 TunerStudio reference, including status and CEL bit masks](https://www.msextra.com/doc/pdf/Megasquirt3_TunerStudio_MS_Lite_Reference-1.5.pdf)
- [MS3 1.6.2 firmware release](https://www.msextra.com/downloads/ms3-1-6-2-release-firmware/), `ms3pro.ini`, signature `MS3 Format 0601.16P`
