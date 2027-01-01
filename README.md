# MegaSquirt Custom Gauges

Custom digital gauges for a 1964 Chevrolet C-10 running a MegaSquirt MS3Pro ECU. Each gauge uses an ESP32-P4 to receive live engine data over CAN and render a classic-style gauge face with an animated needle and digital readout.

The firmware builds as a tachometer, oil pressure, voltage, or water temperature gauge and supports two custom PCB designs: a 4-inch square gauge and a 2.1-inch round gauge. Both share the same CAN receiver, LVGL renderer, startup needle sweep, and backlight fade. The board and gauge type are selected at build time.

# Newhaven ESP32-P4 gauge driver

Native ESP-IDF firmware for the 4.0-inch square Newhaven
NHD-4.0-480480AF-MSXP and 2.1-inch round NHD-2.1-480480AF-ASXP gauge boards.
Both use a 480 x 480 panel, GPIO9 for active-low RESETX, GPIO8 for the
TPS92511 DIM input, and GPIO5/GPIO6 for CAN TX/RX.

## ESP-IDF requirement

This project uses **ESP-IDF v6.0.2**. The square board's ESP32-P4 is
revision v1.3, so the shared defaults retain pre-v3 support, a v1.0 minimum,
and a 360 MHz CPU. The current round board is revision v3.2; its preset
overrides those settings for v3.1 or later and 400 MHz. ESP-IDF treats the
two revision families as mutually incompatible. The driver selects the
legacy `PLL_F20M` DSI PHY reference clock for pre-v3 and the XTAL default
for v3. It uses the native `esp_lcd` MIPI DSI APIs:

- `esp_lcd_new_dsi_bus()`
- `esp_lcd_new_panel_io_dbi()`
- `esp_lcd_new_panel_dpi()`
- `esp_lcd_dpi_panel_get_frame_buffer()`

The reference installed example is
`examples/peripherals/lcd/mipi_dsi/main/mipi_dsi_lcd_example_main.c`.

## Build, flash, and monitor

Open an ESP-IDF PowerShell with ESP-IDF v6.0.2 active and run from the project
root. The script asks for the board, gauge, and COM port. It builds first and
flashes only if the build succeeds. It temporarily sets `IDF_TARGET` to
`esp32p4` and restores the previous shell value when finished. If a board's
existing build targets a different chip, the script moves that build to a
timestamped backup and creates a fresh configuration:

```powershell
.\tools\build-and-flash.ps1
```

There is no default board or gauge: in a fresh ESP-IDF shell, plain
`idf.py build` fails with selection instructions. An IDE-selected preset or
an existing CMake cache can reuse earlier choices; the script always asks.
The board presets have separate build directories and sdkconfig
files generated from `sdkconfig.defaults` and the round-specific overrides.
Both use 16 MB flash, the same PSRAM settings, and the same partition table.
The ESP-IDF extension may need its reconfigure task after changing presets
or preset settings.

Both presets select the ESP32-P4 target. For manual builds, if a previous
build selected a different target, back up any settings you need from that
board's build directory, then regenerate it with, for example:

```powershell
$env:IDF_TARGET = 'esp32p4'
idf.py --preset round-21 -DGAUGE_TYPE=oil-pressure set-target esp32p4
```

`set-target` cleans the selected build directory and its generated sdkconfig.
For manual builds, ensure the shell's `IDF_TARGET` is `esp32p4`; it takes
precedence over the preset.

For manual builds, explicitly choose a board preset and gauge type. Oil
pressure always uses Simplified Dash Generic Sensor 1; verify the ECU
assignment and units before using the reading. Previously cached
`GAUGE_OIL_SENSOR` selections are ignored and removed on reconfiguration.

```powershell
# 4-inch square, oil pressure from Generic Sensor 1
idf.py --preset square-40 -DGAUGE_TYPE=oil-pressure build
# Replace COMx with the board's serial port
idf.py --preset square-40 -DGAUGE_TYPE=oil-pressure -p COMx flash monitor

# 2.1-inch round, engine RPM
idf.py --preset round-21 -DGAUGE_TYPE=rpm build
idf.py --preset round-21 -DGAUGE_TYPE=rpm -p COMx flash monitor

# 2.1-inch round, battery voltage
idf.py --preset round-21 -DGAUGE_TYPE=voltage build
idf.py --preset round-21 -DGAUGE_TYPE=voltage -p COMx flash monitor

# 2.1-inch round, coolant temperature
idf.py --preset round-21 -DGAUGE_TYPE=water-temp build
idf.py --preset round-21 -DGAUGE_TYPE=water-temp -p COMx flash monitor
```

Exit the monitor with `Ctrl+]`. `GAUGE_BOARD` selects `square-40` or
`round-21`; other values fail configuration.

Host-side decoder and warning tests can be run from a Visual Studio Developer
PowerShell at the project root:

```powershell
New-Item -ItemType Directory -Force build\host-tests | Out-Null
Push-Location build\host-tests
cl /nologo /I..\..\tests\stubs /I..\..\main /DGAUGE_TYPE_VOLTAGE=1 ..\..\tests\test_gauge_signals.c ..\..\main\ms3_decoder.c ..\..\main\gauge_warning.c /Fe:test-voltage.exe
.\test-voltage.exe
cl /nologo /I..\..\tests\dip_switch_stubs /I..\..\main ..\..\tests\test_dip_switches.c ..\..\main\dip_switches.c /Fe:test-dip-switches.exe
.\test-dip-switches.exe
cl /nologo /I..\..\main ..\..\tests\test_display_rotation.c /Fe:test-display-rotation.exe
.\test-display-rotation.exe
Pop-Location
```

Repeat with `GAUGE_TYPE_RPM` for RPM, `GAUGE_TYPE_WATER_TEMP` for water
temperature, and without a gauge definition for oil pressure.

The round profile uses one DSI lane at 500 Mbps, an 18 MHz pixel clock,
horizontal front/back/sync timings of 40/60/20 and vertical timings of
10/10/6. The square profile retains its two lanes, 25 MHz clock, forced-HS
clock lane and existing timings. Both use unscaled 480 x 480
artwork, the same needle pivot, renderer, CAN receiver, startup sweep, and backlight
fade. The round panel physically clips the corners; there is no software mask.
The warning indicator is centered at (240, 150), above the needle pivot.
The digital readouts are centered below the needle pivot.
Check these on hardware before relying on them.

Round-board bench tests remain necessary: panel initialization, color and
orientation; LVGL refresh and tearing; readout and warning visibility;
backlight startup fade; and CAN-driven needle movement and timeout behavior.
On both boards, SW1 positions 1-6 connect to active-low GPIO31, GPIO30,
GPIO29, GPIO28, GPIO27, and GPIO26. At startup the firmware enables internal
pull-ups and logs each switch as `ON` (low) or `OFF` (high). It reads the
switches once; changing them later requires a reboot. SW1-5 and SW1-6 select
display rotation; gauge selection remains a build-time setting. If input
configuration fails, a warning is logged and startup uses 0 degrees.
The separate CAN termination switch
is not read. To check the mapping on hardware, boot with all six switches
OFF, then turn one switch ON at a time and reboot; verify the corresponding
label in the startup log.

| SW1-5 | SW1-6 | Rotation |
| --- | --- | --- |
| OFF | OFF | 0 degrees |
| OFF | ON | 90 degrees |
| ON | OFF | 180 degrees |
| ON | ON | 270 degrees |

SW1-1 through SW1-4 are logged but otherwise unused. The selected angle is
logged at startup and applies to the complete gauge scene. Angles follow
LVGL's pixel rotation: 90 degrees rotates the image counterclockwise and
270 degrees clockwise relative to the current upright image. A physical
clockwise panel mounting of 90 degrees is compensated by the 90-degree
setting. Confirm the direction on hardware before mounting.
For each board, reboot with all four SW1-5/SW1-6 combinations and verify the
logged angle, face, needle, readout, and warning indicator. Check upright
appearance at each physical mounting angle and smooth live needle movement
without visible tearing. Repeat the OFF/OFF case to check the original path.

## Flash storage and partitions

The module has 16 MiB of physical flash. [`sdkconfig.defaults`](sdkconfig.defaults)
pins `CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y` and selects the project-local
[`partitions.csv`](partitions.csv), so regenerating the ignored `sdkconfig`
retains the flash capacity and partition layout.

| Partition | Offset | Size | Purpose |
| --- | --- | --- | --- |
| `nvs` | `0x9000` | `0x6000` (24 KiB) | Existing settings/data, unchanged |
| `phy_init` | `0xF000` | `0x1000` (4 KiB) | Existing PHY data, unchanged |
| `factory` | `0x10000` | `0x400000` (4 MiB) | Application |

The partition table remains at `0x8000`. The factory application partition
has grown from 1 MiB to 4 MiB, giving the current roughly 746 KiB image ample
growth room. Its starting offset is unchanged. The remaining `0xBF0000` bytes
(11.9375 MiB), starting at `0x410000`, are unallocated for future storage.
OTA was not configured; this retains the single factory app and does not
introduce OTA slots or move existing data partitions.

The flash header capacity and application partition size are separate:
selecting 16 MiB alone would not enlarge the app partition. An existing
`sdkconfig` also retains its saved choices unless updated; this change updates
both the active configuration and regeneration defaults.

## CAN reception

The gauge uses the ESP32-P4's internal TWAI controller through U2, the external
TI TCAN3404-Q1 transceiver. It is not an SPI CAN interface. The application uses
only ESP-IDF **6.0.2's new public `esp_twai.h` / `esp_twai_onchip.h` API**;
it does not use or mix in the legacy `driver/twai.h` API.

### Wiring and bus termination

| Connection | MCU GPIO | Module pad | Transceiver connection |
| --- | --- | --- | --- |
| CAN_TX | **GPIO5** | 20 | U2 pin 1, TXD |
| CAN_RX | **GPIO6** | 21 | U2 pin 4, RXD |

Firmware uses GPIO numbers **5 and 6**, not pad numbers 20 and 21. U2 pin 3
is 3.3 V and pin 2 is ground; SHDN (pin 5) and STB (pin 8) are grounded.
There is no GPIO-controlled enable to configure. U2 pin 7 is CANH and pin 6
is CANL. Connect CANH/CANL with the appropriate twisted-pair bus wiring and a
common signal-ground reference between the gauge and ECU.

CAN needs **one 120-ohm terminator at each of the two physical bus ends**,
not one at every gauge. This PCB includes **R5, 120 ohms**: populate/use it
only when this board is a bus endpoint that needs termination. For multiple
gauges, intermediate boards must not add R5 termination. Account for any ECU
or other endpoint terminator already fitted. With the network unpowered,
two parallel 120-ohm terminations normally measure about 60 ohms across
CANH/CANL. Do not add a third terminator merely because another gauge is added.

### Configuration and behavior

[`main/can_config.h`](main/can_config.h) centralizes GPIOs, **500000 bit/s
Classical CAN**, operating mode, diagnostic rate, bounded queue sizes, and the
MegaSquirt realtime base ID. There is no CAN FD data-phase
configuration or bitrate switching.

Default `CAN_LISTEN_ONLY=0` is **normal CAN mode**. There are no application
frame transmissions, but the controller **acknowledges valid received frames**.
That ACK is essential if the ECU and this gauge are the only active nodes.
The installed driver requires a TX queue of at least one entry in normal
mode; the module allocates that minimum but never submits a transmit request.

Set `CAN_LISTEN_ONLY=1` for passive diagnostics. Listen-only sends **no ACK**:
another normal-mode receiver must acknowledge the ECU's transmissions.
Otherwise the ECU may retry and accumulate transmission errors; an ECU and a
listen-only gauge alone are not a correctly acknowledged network.

The receiver starts once after gauge-renderer initialization. A separate
priority-1 task receives/processes CAN without waiting in the rendering loop.
The full three-second startup sweep always completes, even if CAN traffic
is already present, followed by a 750 ms hold at the scale minimum. Reception
continues during the sweep and hold; afterward the smoothed needle follows the
selected fresh CAN value. If no message arrives, the sweep finishes at the
scale minimum. After two seconds without a valid gauge message, the target
returns to the scale minimum and a warning is logged once; reception of a
fresh value logs recovery and resumes tracking. The minimum on timeout is a
fallback, not a confirmed measurement. During the startup sweep and hold,
before the first sample, or when data is stale, the digital readouts show
`-- PSI`, `---- RPM`, `--.- V`, and `-- °F` for oil pressure, RPM, voltage,
and water temperature respectively. Otherwise, oil pressure and temperature
are shown as whole numbers, RPM uses four digits with leading zeros (capped at
9999), and voltage is shown to one decimal place. Digits and no-data dashes use
fixed-width cells to keep each readout and its unit from shifting.

The warning indicator is hidden when data is missing or stale. With fresh
data, the oil-pressure indicator is amber below 10 PSI and solid red below
5 PSI. The RPM indicator is yellow from 5000 to below 5500 RPM and solid red
at 5500 RPM and above. The voltage indicator is yellow at or below 11.8 V or
at or above 15.0 V, and solid red at or below 11.5 V or at or above 15.5 V.
It is hidden between the voltage warning thresholds.
The water-temperature indicator is yellow at or above 220 °F and solid red at
or above 240 °F; there is no low-temperature warning.
CAN startup failure is logged and published as `CAN_RECEIVER_FAILED`, not
passed to `ESP_ERROR_CHECK`, so the gauge continues rendering. Missing traffic
is a valid idle state, not an initialization failure.

The accept-all filter uses IDF's documented-in-source P4 HAL full-open case
(`id=0`, `mask=0`), including standard **and** extended identifiers and RTR.
The ISR copies each received frame into owned queue storage before returning.
Each record contains its identifier, STD/EXT flag, RTR flag, original DLC,
payload length/bytes, and a 1-MHz reception timestamp in microseconds.
RTR records have zero payload length even if their DLC requests data.
Classical DLC values above eight retain their raw DLC but expose at most
eight data bytes. Unexpected FD/BRS records are counted and not dispatched.

The RX queue holds 128 complete records; state transitions have a separate
16-entry queue. Both use static internal-DRAM storage. Callbacks perform
only ISR-safe reception, atomic counter updates, and nonblocking
`xQueueSendFromISR`; they do not log, allocate, decode, or block.
Task-context diagnostics default to one summary every **5 seconds**, at most
**3 raw frame samples** and **4 transition logs per interval**. Change
`CAN_DIAGNOSTICS_ENABLED` to disable routine summaries/samples; errors and
recovery requests still surface. Suppressed transition logs and dropped
state events are counted separately.

Diagnostics report cumulative received frames (including software queue
drops), frames/second averaged over the actual report interval, software
queue drops, receive errors, unexpected frame types, cumulative bus errors,
error flags, TEC/REC, controller state, recovery requests, and age of the last
received frame. Application counters remain cumulative across recovery even
though IDF resets its own bus-error history on recovery. ISR counters are
lock-free 32-bit values accumulated into task-owned 64-bit totals; the status
snapshot is updated approximately every 100 ms. Time-since-RX uses tick
differences and is intended for ordinary timeout intervals, not a bus idle
for an entire tick-counter wrap period.

The installed public driver does **not** expose hardware RX FIFO-overrun
counts. The logs explicitly label that measurement unavailable: zero software
queue drops does not prove that the hardware lost no frames.

On bus-off, the CAN task calls the installed driver's `twai_node_recover()`
once for that episode and waits for state-change/status evidence of recovery.
Hardware must observe 128 occurrences of 11 recessive bits. It does not
reinstall the driver, enqueue frames, or restart the display. Attempts for
different episodes are separated by at least 10 seconds, and a failed request
is not retried in a tight loop. A bus that never recovers remains visibly
`recovering`/`bus_off` in the periodic status.

### Expected logs and decoder interface

With or without an ECU, startup should include:

```text
can_rx: Classical CAN 500000 bit/s TX=GPIO5 RX=GPIO6 mode=normal (ACK enabled); no application TX
can_rx: Accept STD/EXT and RTR; RX queue=128; timestamps=1 MHz; hardware RX-overrun count unavailable
can_rx: Realtime broadcast reference base=1520 (0x5F0); decoding delegated to frame handler
```

With no traffic, summaries show `rx=0 rate=0.0 fps last_rx=never`, normally
`state=error_active`. An active controller does not establish that an ECU is
connected or broadcasting. When traffic arrives, counts/rate increase and
sample lines show `t=... us ID=0x... STD/EXT RTR=... DLC=... data=...`.
RTR lines explicitly say `<RTR: no payload>`. Bus errors/state transitions
point to checking bitrate, termination, wiring, ground reference, and ACKs;
the module does not interpret silence as a particular wiring fault.

[`main/can_receiver.h`](main/can_receiver.h) provides:

- `can_receiver_start(handler, context)`: called once; an optional handler
  receives owned frame records in the CAN task. The handler must return
  promptly and copy any record it retains. Main supplies a decoder handler
  and shares only the latest decoded value with the rendering task under a
  short critical section; the CAN task never calls the renderer.
- `can_receiver_get_status(&status)`: a task-safe status snapshot, including
  initialization errors and frame/drop/error counts, for a future UI.

[`main/ms3_decoder.c`](main/ms3_decoder.c) decodes **standard ID `0x5EB`**,
exactly eight payload bytes, with Generic Sensor 1 in bytes 2-3 as a signed
big-endian integer divided by ten. The C-10 tune assigns oil pressure in
**PSI** to this sensor; that assignment is not universal. Generic Sensor 2
in bytes 4-5 carries fuel pressure with the same scaling, but the firmware
does not currently decode or display it. Extended, RTR, wrong-ID, and
wrong-length frames do not update the oil reading or its timeout.
Values outside the face's 0-120 PSI range are clamped by the renderer, so the
needle remains at full scale for readings above 120 PSI. The CAN input and
digital readout still use the full 0-150 PSI sensor range.
The RPM gauge decodes standard ID `0x5E8` bytes 2-3 as unsigned big-endian
RPM and clamps the needle to 0-6000 RPM.
The voltage gauge decodes battery voltage from standard ID `0x5EB` bytes 0-1
as a signed big-endian integer divided by ten. Its needle is clamped to
10-16 V; its readout and warnings use the received value.
The water-temperature gauge decodes coolant temperature from standard ID
`0x5E8` bytes 4-5 as a signed big-endian integer in tenths of °F. Its needle
is clamped to 140-260 °F; its readout and warnings use the received value.
Freshness uses local task processing time, not the controller timestamp's
potentially different clock origin. Configure the ID and two-second timeout
in [`main/can_config.h`](main/can_config.h).

Do not add DCS reads to expose CAN status: post-panel-init
DCS reads previously forced command mode and blanked the display.

### MegaSquirt MS3 Pro 1.6.2 / TunerStudio setup

Reception does **not** enable broadcasting on the ECU. Use the actual MS3 Pro
**1.6.2 ECU definition** in TunerStudio and back up the tune before changing ECU
settings. For the needle decoder, use **Simplified Dash Broadcasting** and
confirm Generic Sensor 1 is Analog 1 oil pressure in PSI, encoded times ten.
The C-10 assigns Analog 2 fuel pressure to Generic Sensor 2. See the
[C-10 CAN reference](docs/ms3pro-c10-can-broadcasting.md) for the wiring,
tune, and dual-wideband configuration. Confirm sensor assignments and units
before treating the values as live pressures.

The two broadcast formats are different:

- Realtime broadcasting's default base is **1520 decimal (`0x5F0`)**.
  Group N uses standard 11-bit ID **base + N**, with big-endian multi-byte
  values and the realtime group's documented layout.
- Simplified Dash Broadcasting uses a different, fixed dash layout and its own
  default base identifiers. Do not apply realtime group offsets, scalings, or
  channel mappings to those frames. Only the RPM, coolant temperature,
  oil-pressure, and battery voltage mappings described above are currently decoded.
- `CAN_MS_REALTIME_BASE_ID` is reported in diagnostics; changing it neither
  configures the ECU nor restricts raw reception.

To run the MS3 simulator, install its dependencies from the repository root:

```powershell
python -m pip install -r tools\requirements-ms3.txt
python tools\ms3_simulator.py
```

The simulator sends only the `0x5E8` and `0x5EB` frames at approximately
20 Hz. Oil sweeps from 50 to 55 PSI, and fuel is fixed at 43.5 PSI.

In TunerStudio's **CAN-bus/Testmodes** menu (wording depends on the loaded ECU
definition), enable **Simplified Dash Broadcasting**, select a nonzero rate
(for example 20 Hz if offered), and verify the actual sensor payload against
the mapping above. Exact menu labels depend on the loaded definition.

For dual-wideband AFR, the C-10 reference calls for **CAN Realtime Data
Broadcasting** group 31 in that separate dialog. Group 13 is not needed for
the pressure gauges:

1. Enable realtime broadcasting; set/confirm the base identifier as **1520**,
   or choose another valid standard-ID base and account for it when inspecting frames.
   Keep the ECU's CAN-node ID separate from this broadcast base.
2. Enable the documented realtime data groups you want to inspect and choose
   a nonzero broadcast rate. Start with a small selection at a modest rate
   (for example 10 Hz if offered), not every group at its maximum rate.
3. Use the ECU's **500 kbit/s** CAN bus. If its definition exposes a bitrate
   option, confirm it matches; changing this gauge's bitrate cannot configure
   the ECU.
4. Burn/save the settings to the ECU and follow any ECU-definition prompt
   requiring a restart. Confirm actual IDs, payloads, and rates in the gauge's
   sampled CAN logs before selecting/scaling any sensor channel.

Reference: [MegaSquirt CAN broadcast protocol](https://www.msextra.com/doc/pdf/Megasquirt_CAN_Broadcast.pdf)
and the matching MS3 Pro 1.6.2/TunerStudio ECU definition. Realtime data,
including group 31, is not currently decoded by this firmware.

## 4-inch square hardware wiring

| LCD FFC pin | Function | Connection |
| --- | --- | --- |
| 4 | VDD | Regulated display logic supply; **do not exceed 3.3 V** |
| 5, 8, 11, 14 | GND | Common ground |
| 6, 7 | DN0, DP0 | ESP32-P4 dedicated DSI data lane 0 negative, positive |
| 9, 10 | CN, CP | ESP32-P4 dedicated DSI clock negative, positive |
| 12, 13 | DN1, DP1 | ESP32-P4 dedicated DSI data lane 1 negative, positive |
| 15 | RESETX | ESP32-P4 GPIO9; active low |
| 21 | IM0 | Tie high for MIPI DSI |
| 22 | IM1 | Tie low for MIPI DSI |
| 23 | IM3 | Tied high on this board; panel permits either level in MIPI DSI mode |
| 24 | LANSEL | Tie high for two-lane MIPI DSI |

IM0=1 and IM1=0 select MIPI DSI. IM3 is high on this board, and LANSEL=1
selects two data lanes. Both DSI data lanes are connected and configured.

Pins 1 (LED_K) and 2 (LED_A) require an **external constant-current backlight
driver**. The board's TPS92511DDA drives those pins; GPIO8 connects only to its
DIM input and is configured as 20 kHz, 10-bit PWM. Do not connect either LED
pin directly to an ESP32-P4 GPIO.

## Configuration

Panel profiles and shared display settings are in
[`main/display_config.h`](main/display_config.h).
On the square panel, RESETX on FFC pin 15 is configured for GPIO9, and
`NEWHAVEN_DISPLAY_RESET_GPIO_CONFIGURED` is enabled.

The reset sequence drives RESETX high, drives it low for 10 ms, releases it
high, then waits 120 ms before any DSI command transaction. It assumes the
specified external 10 kOhm pull-up to display logic VDD.
The panel's reset timing table specifies a minimum low pulse of 10 us, not
10 ms; the current 10 ms pulse provides margin. The earlier 1 ms pulse also
exceeded that minimum, so pulse width alone was not a demonstrated mismatch.

Compile-time settings include:

- `NEWHAVEN_DISPLAY_COLOR_ORDER`: RGB or BGR test-pixel byte order
- `NEWHAVEN_DISPLAY_RESET_GPIO` (GPIO9)
- `NEWHAVEN_DISPLAY_DIAGNOSTICS`: log DCS registers before panel initialization,
  host snapshots, refresh counters, MCU RESETX input readback, and link/LDO settings
- `NEWHAVEN_DISPLAY_HARDWARE_PATTERN_MS`: optional DSI host color-bar test;
  disabled (`0`) by default; use `5000` for a 5-second test
- `NEWHAVEN_DISPLAY_STARTUP_COLOR_TEST_MS`: optional black, red, green, blue,
  and white tests; disabled (`0`) by default; use `2000` for 2 seconds per color
  and keep above 1000 ms for refresh sampling
- `NEWHAVEN_BACKLIGHT_PWM_GPIO` (GPIO8)
- `NEWHAVEN_BACKLIGHT_DEFAULT_PERCENT` (0 through 100)
- `NEWHAVEN_DISPLAY_FB_COUNT`: exactly two PSRAM-backed framebuffers; other
  values fail at compile time because LVGL direct-mode tear avoidance requires both
- `NEWHAVEN_DISPLAY_PIXEL_FORMAT`: RGB888 (default) or RGB565

ESP-IDF v6.0.2 supports RGB888 and RGB565 for the ESP32-P4 MIPI DSI DPI
driver. RGB888 is the default. The driver allocates display framebuffers in
DMA-capable PSRAM; `sdkconfig.defaults` enables the board's PSRAM support.

Rotation is selected once at startup by SW1-5 and SW1-6. At 0 degrees the
existing LVGL port direct-mode, double-buffered DSI path is unchanged.
All four orientations use that same direct-mode, double-buffered DSI path,
with LVGL display rotation kept at zero. At nonzero angles the RGB565 face is
rotated once at startup into a 460,800-byte PSRAM image; at zero the embedded
image is used directly. The needle's start and end angles receive the startup
orientation offset. Each text cell, unit label, and warning widget is drawn
with its own counterclockwise transform about the `(240, 240)` canvas center,
so position and text/artwork orientation move together. Text pivots are
updated after layout changes to preserve centering as values change.
There is no separate full-screen render buffer, per-frame PPA rotation,
or custom flush callback. Hardware smoothness and tearing checks remain required.
The LVGL task and timer still run through `esp_lvgl_port`.
Diagnostic framebuffer helpers use the same startup angle; LVGL output
bypasses those helpers, so it is rotated only once. No panel MADCTL rotation
command is used for rotated modes.

The pre-v3 ESP32-P4 DSI PHY build is guarded at compile time and at startup;
the application accepts ESP32-P4 revisions v1.x and v2.x and rejects v3+.

The DSI PHY is powered before DSI bus creation through ESP32-P4 internal LDO
channel 3 at 2.5 V. This follows the installed ESP-IDF MIPI DSI LCD example
and Espressif's ST7701 MIPI test. It powers only `VDD_MIPI_DPHY`; it does not
power the LCD's VDD or the external backlight driver.

### Firmware diagnostics

Startup first logs raw DCS reads for display ID (0x04), DSI error count (0x05),
power mode (0x0A), address mode (0x0B), pixel format (0x0C), display mode
(0x0D), and self diagnostic (0x0F), only before panel initialization.
Read errors are reported without aborting these optional diagnostics.
ESP-IDF's DSI read API returning success does not validate the response.
Zero values are normal for registers such as the DSI error count. The ST7701SN
controller manual lists FF FF FF as the default display ID, so that value is
not an error or proof of communication. Pixel-format readback 0x70 reports
RGB888 in bits 6:4; its unused lower bits read zero even after writing 0x77.
Neither `00` nor `FF` is inherently invalid, and a zero parity-error count
does not prove video reception.

**Controlled no-post-init-read test:** the installed ESP-IDF 6.0.2
`mipi_dsi_hal_host_gen_read_short_packet()` selects command mode and does not
restore video mode. Previous logs showed video mode immediately after panel
initialization, but command mode during both visual tests after diagnostic
reads. All application DCS reads after `esp_lcd_panel_init()` returns have
therefore been removed, including post-initialization status and per-color
pixel/error/status reads. Pre-initialization reads remain. The managed driver's
ID read occurs inside panel initialization, before DPI initialization enables
video; no IDF or managed-component changes are needed.

After flashing, test from a fresh reboot. Host snapshots should report
`mode=command` after bus creation, then `mode=video` after panel initialization,
during hardware bars, and during the red framebuffer test. Snapshots only read
host registers and do not perform DCS transactions or restore/change mode.

Earlier captures established power mode changing from 0x08 to 0x9C and
pixel format reading 0x70. Those post-initialization DCS values are not sampled
in this test.
The ST7701SN documentation is inconsistent about availability of 0x06-0x08
over MIPI. Their previously observed all-zero responses are inconclusive and
must not be used to conclude that video is absent.

The display was confirmed working after removing post-initialization DCS
reads. Startup now proceeds directly from backlight initialization to the
gauge, with hardware bars and solid-color tests disabled. Pre-initialization
DCS reads, host snapshots, and the refresh counter remain enabled; visual-test
snapshots and counter-delta reports run only when those tests are re-enabled.
The optional tests fill and present every framebuffer through the existing
API. These tests preserve the initialization sequence, GPIO assignments,
lane count/rate, pixel format, clock settings, and video timings.

Visible hardware bars but no framebuffer colors would narrow
the investigation to the framebuffer/bridge path. Neither being visible leaves
panel commands, link configuration, and electrical connectivity under investigation.
MCU RESETX readback does not verify continuity to the panel. The LDO log is
the software voltage request, not a measurement of the internal module rail.

### ESP32-P4 host snapshots and refresh progress

With `NEWHAVEN_DISPLAY_DIAGNOSTICS` enabled, `dsi_host_diag` logs read-only
snapshots after DSI bus creation and after panel initialization. When the
optional visual tests are enabled, snapshots also run during hardware color
bars and the red framebuffer test. No framebuffer synchronization
changes are made. The square profile retains its existing initialization,
GPIOs, two lanes at 500 Mbps, 25 MHz RGB888 video, forced-HS clock mode,
and video timings.

The implementation uses the installed ESP-IDF 6.0.2 `soc` register structures.
`CONFIG_ESP32P4_SELECTS_REV_LESS_V3` selects `register/hw_ver1` in IDF's
`components/soc/CMakeLists.txt`; a runtime chip-revision check limits snapshots
to v1.x and bus 0. No hardcoded register addresses, opaque driver-handle casts,
PHY test-interface accesses, managed-component edits, or IDF edits are used.
Snapshot reads are skipped with a warning if the revision is unsupported or
the peripheral bus clock/reset state prevents safe access.

The logs report:

- RCC clock gates, reset, clock-source selection, and DPI divider.
- Host power and command/video mode; PHY enable/reset, PLL lock, clock-lane
  HS request/automatic control, lane count, stop states, and ULPS status.
- Programmed video packet size, virtual channel, RGB color coding, burst and
  low-power settings, hardware pattern settings, and horizontal/vertical
  timings. Horizontal host timings are **lane-byte clock cycles**, not pixels;
  vertical timings are lines. There is no separate host HFP register.
- Active (`ACT`) timing/configuration mirrors and shadow control, command and
  video FIFO status, bridge enable/DPI output, FIFO depth, and bridge underrun.

Bus creation already waited for PLL lock and initial lane stop states; the
snapshot is a later observation, not a new bring-up test. Stop bits need not
remain asserted while video/continuous clock is active. Clock control bits
and PLL lock do not measure physical waveforms, actual lane frequency, supply
voltage, or panel reception. Snapshots are sequential, not atomic or a trace.

**Host error-register limitation:** the installed hw_ver1 host headers label
`INT_ST0`/`INT_ST1` fields `RO` with descriptions `NA`, but do not establish
whether reading consumes/clears error latches. To honor the no-clear constraint,
diagnostics deliberately do **not** read them. Host ACK/DPHY, timeout, ECC/CRC,
packet, and FIFO error-latch values therefore remain unavailable, not zero.
Only header-defined FIFO/status fields and bridge underrun are decoded.
The bridge has explicit write-to-clear interrupt definitions and IDF reads
`INT_ST` separately from clearing it. Diagnostics read bridge RAW/ST/ENA once
per snapshot and never write clear/mask/force/configuration registers. The
existing IDF bridge ISR still clears its own interrupts, so a sampled zero
does not rule out earlier underruns. No interrupt history is claimed.

The application registers a startup-only `on_refresh_done` counter before
panel initialization. Hardware color tests run before LVGL starts, so this
counter is available for those tests. When LVGL adds its DSI display, the port
registers its own frame-completion callback; IDF replaces the entire callback
set. Runtime refresh timing therefore uses LVGL's refresh-ready event after
the port's DSI completion wait, not the startup counter.

On pre-v3 P4, IDF sets `MIPI_DSI_BRG_LL_EVENT_VSYNC` to zero and invokes
`on_refresh_done` from the DMA full-transfer completion callback. The new
callback only increments a lock-free 32-bit counter in internal DRAM and
returns false; it is in IRAM and performs no logging, allocation, waiting,
or DCS transactions. Task-context atomic loads report counter deltas over
approximately one second for hardware bars and the red framebuffer.
Sampling uses the existing test intervals; the normal gauge resumes afterward.

For example, a positive framebuffer delta means the host/DMA pipeline is
advancing; it does **not** prove the LCD received/displayed a frame. At the
square timing, roughly 60 callbacks per second is plausible during normal
framebuffer scanout, not a pass/fail threshold. A zero delta during host
patterns can be expected: IDF disables bridge DPI output while its host pattern
generator bypasses the bridge, so DMA completions can slow or stop. A small
nonzero pattern delta can include in-flight DMA. Check callback registration,
mode, PLL lock, FIFO/bridge state, and the test stage before interpreting zeros.

## Square video timing and lane configuration

| Setting | Value |
| --- | ---: |
| DSI data lanes | 2 (lanes 0 and 1) |
| Pixel clock | 25 MHz |
| Active resolution | 480 x 480 |
| Horizontal front porch | 150 |
| Horizontal back porch | 150 |
| Horizontal sync pulse | 10 |
| Vertical front porch | 20 |
| Vertical back porch | 20 |
| Vertical sync pulse | 10 |

These are Newhaven's published recommended MIPI timing values: 790 horizontal
clocks and 530 vertical lines per frame. The configured 500 Mbps lane rate
carries the 25 MHz RGB888 stream across both data lanes with DSI protocol
margin.

ESP-IDF v6.0.2 uses burst video with sync pulses. Video blanking permits
low-power transitions by default. These are driver defaults, not requirements
established by the Newhaven timing table.

### Square DSI clock A/B test

`NEWHAVEN_DISPLAY_DSI_CLOCK_FORCE_HS` in `main/display_config.h` selects the
clock-lane experiment:

- `0`: automatic HS/LP clock transitions (the round profile default).
- `1`: continuous high-speed clock (the square profile default).

Rebuild and flash after changing this setting. The boot log identifies the
selected mode. Leave the lane rate, video timing, low-power blanking settings,
and panel commands unchanged so only clock-lane behavior differs.

For this optional experiment, first re-enable the visual tests with intervals
of `5000` ms for hardware bars and `2000` ms per framebuffer color. After boot,
watch for the bars, five colors, then the gauge. If continuous clock produces an image, repeat with
`0` and then `1` to confirm the result is reproducible. If both modes remain
black, this test has not identified a fix; it does not prove a hardware fault
or verify the physical clock waveform. Measuring that waveform would require
suitable high-speed differential probing equipment.

## ST7701SN initialization status

This project depends on `espressif/esp_lcd_st7701` v2.0.2~2 from Espressif's
`esp-iot-solution` repository, commit
`b9b4cc9fa85345b46af366a002785e7c6e8ef45d`. It is an ESP32-P4-capable MIPI
DSI driver and accepts a custom `st7701_lcd_init_cmd_t` vendor command array.
Its MIPI initialization routine transmits each entry over the native DSI
command channel with `esp_lcd_panel_io_tx_param()`; no external SPI wiring is
used.

[`newhaven_display.c`](main/newhaven_display.c) contains the square ST7701SN
register sequence published by Newhaven for that panel, and the round ST7701S
sequence from the earlier round firmware:

<https://support.newhavendisplay.com/hc/en-us/community/posts/39646987900567-Any-initialization-code-for-NHD-4-0-480480AF-MSXP-CTP>

The published reference sends register commands through a separate command
transport. This project retains native ESP32-P4 MIPI DSI video output and sends
the panel register commands through the DSI DBI command channel.

The Newhaven sequence contains generic DCS commands (`0x11`, `0x29`, and
`0x36`), ST7701SN command-page/control commands, and its panel-specific
gamma, voltage, gate, and source settings. It preserves the published 120 ms
Sleep Out delay and 10 ms intermediate E8 delay. The port additionally waits
120 ms after Display On; that delay is not specified by the published example.
The managed driver also writes MADCTL and COLMOD before the vendor array,
and the application sends Display On again after initialization.

## Expected startup logs

With the Newhaven initialization sequence:

```text
I (....) backlight: Configured TPS92511DDA DIM PWM on GPIO8 at 20000 Hz
I (....) main: Starting Newhaven NHD-4.0-480480AF-MSXP bring-up
I (....) newhaven_display: Configuring and resetting RESETX
I (....) newhaven_display: Creating 2-lane MIPI DSI bus
I (....) newhaven_display: Creating MIPI DSI command interface
I (....) newhaven_display: Creating 480x480 MIPI DSI ST7701SN panel with 2 framebuffer(s)
I (....) newhaven_display: Initializing ST7701SN controller
I (....) newhaven_display: Sending Newhaven NHD-4.0-480480AF-MSXP ST7701 initialization sequence
```

The backlight is initialized at zero duty before display initialization. After
the gauge scene's first final LVGL flush returns (including the DSI port's
refresh-completion wait), the main loop starts a single nonblocking LEDC hardware
fade to `NEWHAVEN_BACKLIGHT_DEFAULT_PERCENT` (100%). The linear PWM duty ramp
uses `NEWHAVEN_BACKLIGHT_STARTUP_FADE_MS` (3000 ms); at 20 kHz and 10-bit duty,
LEDC quantization gives approximately 2967 ms. The final duty is held without
further updates, while CAN reception, rendering, and the startup needle sweep
continue normally.

`backlight_fade_to(percent, duration_ms)` keeps PWM details in the backlight
module. A zero duration uses the immediate brightness setter. Both APIs reject
competing updates during an active fade with `ESP_ERR_INVALID_STATE`; completion
is tracked by an ISR-safe callback. Initialization and fade failures are logged
and checked by the application. When optional hardware bars or startup color
tests are enabled, startup instead uses the existing immediate brightness
setting after display initialization so these diagnostic patterns remain visible.

On hardware, verify there is no full-brightness flash after firmware takes
control, a smooth approximately three-second fade, steady full brightness
afterward, and uninterrupted CAN processing and gauge animation.

The driver then starts MIPI DSI video output and initializes LVGL to display
the supplied needle sprite over the selected embedded gauge face. The
face is a centered 480 x 480, little-endian RGB565 image (460,800 bytes); its
source PNG may be smaller than the display. The needle is an RGBA8888 sprite.
Install the image converter's dependencies and generate the embedded assets
from their source PNGs from the repository root:

```powershell
python -m pip install -r tools\requirements-image-converter.txt
python tools\png_to_rgb565.py assets\oil_pressure.png --canvas-size 480 -o assets\oil_pressure.rgb565
python tools\png_to_rgb565.py assets\engine_rpm.png --canvas-size 480 -o assets\engine_rpm.rgb565
python tools\png_to_rgb565.py assets\voltage.png --canvas-size 480 -o assets\voltage.rgb565
python tools\png_to_rgb565.py assets\water_temp.png --canvas-size 480 -o assets\water_temp.rgb565
python tools\png_to_rgb565.py assets\needle.png --format rgba8888 -o assets\needle.rgba8888
```

Rebuild and flash after replacing an embedded source asset. LVGL redraws only
invalidated regions, using the little-endian RGB565 face directly from flash
at zero degrees and the startup-rotated PSRAM image otherwise. At every
rotation, the display controller's two
PSRAM-backed RGB888 framebuffers are used directly by LVGL in tear-avoiding
direct mode; no full-screen render copy is allocated. Nonzero rotation allocates
only a startup-rotated RGB565 face, not another RGB888 framebuffer.

## Gauge animation

The application starts with a synthetic sweep from the selected face's minimum
to its maximum (0-120 PSI, 0-6000 RPM, 10-16 V, or 140-260 °F) over approximately
1.5 seconds and returns to the minimum over the next 1.5 seconds.
The selected CAN value takes control only after the full sweep and a 750 ms
hold at the minimum complete, using
the latest fresh reading received during or after startup. The renderer smooths subsequent
needle movement with the existing 0.18-per-30-FPS smoothing coefficient,
time-adjusted for LVGL's 60-FPS update timer. Missing/stale data behavior
is described in the CAN section above. Only the startup sweep sets the
displayed value directly to reach both endpoints exactly.

The embedded needle sprite's pivot is `(5, 200)`: centered horizontally and 200 pixels
from its top edge. It therefore has a 200-pixel forward length and a 49-pixel
counterweight. Values map linearly from the scale minimum at 225 degrees (lower-left) to
the face maximum at -45 degrees (lower-right), following the face's counterclockwise
scale. LVGL's clockwise image rotation is mapped from the existing Cartesian
gauge angles, retaining the same sweep direction and pivot. Both endpoints
are offset by the selected DIP angle before interpolation. Consequently
`90 - (base_angle + orientation)` subtracts the orientation from LVGL's
clockwise sprite rotation: the 90-degree setting rotates the needle
counterclockwise, matching the face. Startup and CAN updates share this
calculation. Verify minimum, midpoint, and maximum against the rotated marks
on both boards, and check readout centering while changing digit counts.
The image transformation anti-aliasing flag is enabled; the needle is converted once at
startup to premultiplied ARGB8888 in PSRAM to keep filtered transparent edges
free of dark halos. A two-pixel transparent border is added on all sides of
the render image, making it 15 x 254 with a sprite-local pivot of `(7, 202)`.
Its position is derived from that pivot, preserving the canvas pivot, visible
tip position, and radial length. The border gives transformed draw bounds and
edge filtering room beyond the visible pixels; no full-sweep redraw is needed.

## LVGL graphics API

The project uses **LVGL 9.4.0** from the ESP Component Registry with
Espressif's `esp_lvgl_port` **2.9.0**. Both components support ESP-IDF 6.0.2
and ESP32-P4. The port's LVGL task is pinned to core 1. The CAN receive task
and gauge-data processing run on core 0; they publish value snapshots and do
not call LVGL. The LVGL task owns image, label, and warning objects. Public
text and warning APIs update small fixed-size models that the LVGL timer
applies, so routine updates do not allocate memory.

All gauges have digital readouts and warning indicators. Their values and
state are evaluated in the application task
and sent through the thread-safe model APIs. LVGL objects are created/updated
only by the LVGL task. The optional demo widgets remain behind
`GAUGE_DEMO_WIDGETS_ENABLED`, default `0`.
Readouts use Montserrat 16, with digits and dashes centered in equal-width
cells and a separate, fixed unit label after a 4 px gap. The readouts share
the same vertical position.

The little-endian RGB565 gauge image is rendered directly from flash at zero
degrees by LVGL's RGB888 software renderer. The needle uses its existing
11 x 250 RGBA8888 artwork with the padded render image and adjusted pivot
described above. Its transparency is premultiplied once during renderer
initialization; `lv_image_set_antialias()` enables filtered LVGL rotation.

Numeric readouts use persistent labels and fixed text buffers. The selected
LVGL font determines the text size; pass a custom `lv_font_t` to select
another font. Example:

```c
static gauge_text_t *speed_readout;

const gauge_text_config_t config = {
    .x = 0,
    .y = 120,
    .width = 180,
    .align = LV_ALIGN_CENTER,
    .text_align = LV_TEXT_ALIGN_CENTER,
    .color = lv_color_hex(0xFFFFFF),
    .font = LV_FONT_DEFAULT,
    .units = "MPH",
    .visible = false,
};
ESP_ERROR_CHECK(gauge_text_create(&config, &speed_readout));
ESP_ERROR_CHECK(gauge_text_set_float(speed_readout, 62.5f, 1));
ESP_ERROR_CHECK(gauge_text_set_visible(speed_readout, true));

/* Update this same label on later samples; it is not recreated. */
ESP_ERROR_CHECK(gauge_text_set_integer(speed_readout, 63));
```

For warning indicators, provide an image descriptor in `image_src` for a
custom icon, or leave it null for a circular indicator. Warning conditions
and thresholds remain in application data processing, not the graphics
layer:

```c
static gauge_warning_indicator_t *oil_warning;

const gauge_warning_config_t warning_config = {
    .x = -150,
    .y = -170,
    .align = LV_ALIGN_CENTER,
    .size = 18,
    .blink_interval_ms = 500,
    .warning_color = lv_color_hex(0xFFC107),
    .critical_color = lv_color_hex(0xF44336),
    .visible = false,
    .blink = true,
};
ESP_ERROR_CHECK(gauge_warning_indicator_create(&warning_config, &oil_warning));

/* Call only when the separately evaluated warning state changes. */
ESP_ERROR_CHECK(gauge_warning_indicator_set_state(oil_warning, GAUGE_WARNING_ACTIVE));
ESP_ERROR_CHECK(gauge_warning_indicator_set_visible(oil_warning, true));
/* Hide/clear it when the application reports recovery. */
ESP_ERROR_CHECK(gauge_warning_indicator_set_state(oil_warning, GAUGE_WARNING_CLEAR));
```

The pinned `esp_lvgl_port` 2.9.0 DSI completion compatibility patch is applied
to a generated copy under the build directory, never to `managed_components`.
CMake verifies the exact port version, expected source callback, and installed
ESP-LCD `on_refresh_done` API; it fails clearly if an assumption changes.

Set `GAUGE_PERFORMANCE_DIAGNOSTICS` to `1` in `display_config.h` for
startup logs of each framebuffer's actual heap allocation and periodic
five-second summaries of LVGL render time, completed refresh rate, free
internal heap, and free PSRAM. Per-core CPU
utilization is not currently reported: this build does not enable FreeRTOS
SMP runtime statistics, and the counter settings would need separate
validation before treating them as a reliable P4 measurement.

Hardware validation is still required to confirm panel appearance, smooth
filtered edges, and refresh stability on the target display.

## Troubleshooting

- **Blank display:** Confirm VDD is within range, the backlight driver is
  enabled independently, the reset GPIO is correct, IM straps are 1/0/1, and
  verify the panel supply rails and lane wiring.
- **White display:** Check RESETX wiring and the table's sleep-out/display-on
  sequence. A lit white panel can indicate that backlight power is present
  while the controller was never initialized.
- **Flickering display:** Verify DSI clock/data lane differential routing,
  the board's DSI PHY power source, PSRAM configuration, lane rate, and
  25 MHz pixel-clock timing.
- **Shifted or clipped image:** Recheck all porch and sync values in
  `display_config.h` and confirm the source PNG is exactly 480 x 480.
- **Swapped red and blue:** Change `NEWHAVEN_DISPLAY_COLOR_ORDER` and, once
  documented, add the corresponding ST7701SN controller color-order command
  to the verified initialization table.

# Newhaven example code
GitHub: https://github.com/newhavendisplay
List of Example Code: https://support.newhavendisplay.com/hc/en-us/categories/4409527834135-Example-Code/
4.0" Display initialization: https://support.newhavendisplay.com/hc/en-us/community/posts/39646987900567-Any-initialization-code-for-NHD-4-0-480480AF-MSXP-CTP