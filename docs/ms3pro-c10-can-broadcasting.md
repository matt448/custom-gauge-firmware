# MS3Pro CAN Broadcasting for the C-10 Gauges

This reference covers the planned C-10 wiring and CAN broadcast configuration. Simplified Dash carries both pressures after the wiring swap, and Advanced Real-Time Data Broadcasting group 31 supplies measured AFR.

## TunerStudio settings

- In **CAN Bus / Testmodes → CAN Parameters**, set **Master enable** to **On**.
- In **CAN Bus / Testmodes → Dash Broadcasting**, set **Enable** to **On** and **Configuration** to **Automatic**.
- Automatic mode on MS3 uses base ID `1512` (`0x5E8`) and sends each frame at **50 Hz**. The bus runs at **500 kbit/s** with **standard 11-bit identifiers** and **8-byte payloads**.
- The **Advanced** choice within the **Dash Broadcasting** dialog lets you change the base ID and transmit rate. The five frames still occupy consecutive IDs starting at that base. **CAN Real-Time Data Broadcasting** is a separate broadcast format with its own field layout.

## CAN payload layout

Byte offsets are zero-based within each frame. Decode 16-bit values as big-endian, interpret signed fields as two’s complement, then apply the scale. The decoded value is the raw value multiplied by the listed scale.

| CAN ID | Bytes | Signal | Raw type | Scale | Decoded unit |
|---|---|---|---|---:|---|
| `0x5E8` (1512) | 0–1 | Manifold absolute pressure (MAP) | int16 | 0.1 | kPa absolute |
| | 2–3 | Engine speed | uint16 | 1 | RPM |
| | 4–5 | Coolant temperature (CLT) | int16 | 0.1 | °F |
| | 6–7 | Throttle position (TPS) | int16 | 0.1 | % |
| `0x5E9` (1513) | 0–1 | Main injector pulse width 1 | uint16 | 0.001 | ms |
| | 2–3 | Main injector pulse width 2 | uint16 | 0.001 | ms |
| | 4–5 | Manifold air temperature (MAT/IAT) | int16 | 0.1 | °F |
| | 6–7 | Final ignition advance | int16 | 0.1 | °BTDC |
| `0x5EA` (1514) | 0 | Target AFR 1 | uint8 | 0.1 | AFR |
| | 1 | Measured AFR1 | uint8 | 0.1 | AFR |
| | 2–3 | EGO correction for cylinder 1 | int16 | 0.1 | % |
| | 4–5 | Exhaust gas temperature 1 (EGT1) | int16 | 0.1 | °F |
| | 6–7 | Sequential injector pulse width for cylinder 1 | int16 | 0.001 | ms |
| `0x5EB` (1515) | 0–1 | Battery voltage | int16 | 0.1 | V |
| | 2–3 | Generic Sensor 1 | int16 | 0.1 | Configured sensor unit |
| | 4–5 | Generic Sensor 2 | int16 | 0.1 | Configured sensor unit |
| | 6 | Knock retard | uint8 | 0.1 | ° |
| | 7 | Unassigned | | | |
| `0x5EC` (1516) | 0–1 | Vehicle speed 1 (VSS1) | uint16 | 0.1 | m/s |
| | 2–3 | Traction control timing retard | int16 | 0.1 | ° |
| | 4–5 | Launch timing | int16 | 0.1 | ° |
| | 6–7 | Unused | | | |

## C-10 gauge integration

- **Tachometer** reads `0x5E8`, bytes 2–3. In the simulator, `0B B8` at those offsets decodes to 3,000 RPM.
- **Coolant temperature** reads `0x5E8`, bytes 4–5. The decoded value is already in °F.
- **Voltmeter** reads `0x5EB`, bytes 0–1.
- **Speedometer** reads `0x5EC`, bytes 0–1. This requires a working VSS1 source configured in the MS3Pro. Multiply the decoded m/s by 2.236936 to display mph.

## Planned C-10 sensor wiring and tune

Swap the oil pressure and second wideband signal wires at the MS3Pro. Keep the fuel pressure and first wideband wiring in place.

| Signal | MS3Pro input after the swap | TunerStudio assignment | Gauge CAN source |
|---|---|---|---|
| Oil pressure | Analog In 1 | Generic Sensor 1 | Simplified Dash `0x5EB`, bytes 2–3 |
| Fuel pressure | Analog In 2 | Generic Sensor 2 | Simplified Dash `0x5EB`, bytes 4–5 |
| First wideband (Bank 1) | Dedicated O2 input | EGO1 | Group 31, byte for a cylinder assigned to EGO1 |
| Second wideband (Bank 2) | Analog In 3 | EGO2 | Group 31, byte for a cylinder assigned to EGO2 |

1. Move the existing oil pressure calibration from Generic Sensor 3 to Generic Sensor 1 and set its source to Analog In 1. Check for tune settings, such as oil pressure protection or programmable outputs, that reference Generic Sensor 3 and update any that should follow oil pressure.
2. Keep fuel pressure configured as Generic Sensor 2 with Analog In 2 as its source.
3. Set the EGO2 source to Analog In 3. Verify the AFR/EGO Sensor Mapping and confirm that both wideband readings match their intended banks.
4. Keep Dash Broadcasting enabled in Automatic mode. Check that the oil and fuel pressures in the CAN frames agree with TunerStudio.

Both pressure values are signed 16-bit big-endian integers scaled by 0.1 in the configured pressure units.

## Advanced Real-Time Data Broadcasting group 31

In **CAN Bus / Testmodes → CAN Realtime Data Broadcasting**, enable real-time broadcasting and use base ID `1520` (`0x5F0`). Enable **group 31 at 20 Hz** as a starting rate. Its standard CAN ID is **`0x60F`** (1551 decimal) at that base. **Group 13 can stay off** because Simplified Dash now carries both pressures.

| Payload byte | Measured AFR channel |
|---|---|
| 0 | AFR1 (cylinder 1) |
| 1 | AFR2 (cylinder 2) |
| 2–7 | AFR3 through AFR8 (cylinders 3 through 8), in order |

Each AFR is an unsigned byte scaled by 0.1. For example, `0x93` decodes to 14.7 AFR. The AFR channel number refers to the cylinder. Select a byte for each bank according to the tune’s **AFR/EGO Sensor Mapping**.

### CAN traffic and ECU load

Automatic Simplified Dash sends 250 frames per second (five frames at 50 Hz). Group 31 adds 20 frames per second, or about **0.5 percentage points** of utilization on a 500 kbit/s CAN bus. The combined 270 frames per second use roughly **6–7%** of the bus, depending on bit stuffing and excluding other traffic. These figures estimate CAN airtime. Published ECU CPU-load measurements for this MS3Pro 1.6.2 configuration were unavailable.

## References

- [MegaSquirt CAN broadcast protocol, sections 1 and 2](https://www.msextra.com/doc/pdf/Megasquirt_CAN_Broadcast.pdf)
- [MegaSquirt-3 TunerStudio reference, section 17.13](https://www.msextra.com/doc/pdf/Megasquirt3_TunerStudio_MS_Lite_Reference-1.5.pdf#page=291)
- [MegaSquirt-3 TunerStudio reference, section 17.4](https://www.msextra.com/doc/pdf/Megasquirt3_TunerStudio_MS_Lite_Reference-1.5.pdf#page=283)
