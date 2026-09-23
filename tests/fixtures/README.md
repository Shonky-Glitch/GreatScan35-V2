# Century Bluetooth fixture

`century_voltage_frames.hex` contains the 74 complete normal live-data responses
from the owner's C12-100XLi+ capture on 2026-09-23. Each line is one reassembled
FFE1 notification value, without the ATT/HCI headers. No phone diagnostic report,
device addresses or unrelated Bluetooth traffic are included.

All frames start `7E 00 FF 32 31 37`, contain 55 bytes and validate against
CRC-16/MODBUS (initial FFFF, reflected polynomial A001, little-endian trailer).
Observed pack voltage is 13.510–13.530 V. The test's explicit 13.530 V sample is
capture record 876. The first notification in the original capture lacked the
three-byte prefix; it is excluded from this fixture and rejected by the decoder.

`century_load_samples.txt` pairs four later packets with the exact voltage,
current and temperature text read from the Century app during microwave tests:

| Voltage | Current | Temperature |
| --- | --- | --- |
| 13.21 V | -15.328 A | 22 C |
| 13.14 V | -1.202 A | 22 C |
| 12.86 V | -92.638 A | 23 C |
| 13.08 V | -1.168 A | 23 C |

These verify the signed little-endian milliamps at offsets 17–20. Temperature
bytes 49–52 agree in all observed packets, including the 22-to-23 C change.
We cannot determine the app's selection/aggregation rule from identical values;
the decoder therefore suppresses temperature if those bytes disagree. Negative
temperature encoding and a charging-current comparison are still unverified.
The load report contained 609 valid live frames including earlier history;
only the four independent app-screen matches are added here as expected values.

`century_soc_samples.txt` contains live-packet examples with byte 33 at 98 and
96, matching Basic Info screenshots before and after the load tests respectively.
The later 96% screenshot was taken after reopening the app; it is not a
simultaneous voltage/current match with that packet. Across the report, all 63
standard 2A19 notifications remained at 100%. That service is therefore excluded
from the battery gauge; it would mask the observed charge decrease.

A follow-up capture after the reported failed update attempt also matches the app
at 13.22 V, -2.921 A, 23 C and 95% charge. This is the fifth current/temperature
sample and third SOC sample. The returned version string remains
`V01-T06-F012001`; there is no evidence here of a successful battery update.
