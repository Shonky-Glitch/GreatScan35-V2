# Ford DTC description database implementation

## Result

Imported **989 unique codes** from 995 rows in the user-supplied Ranger-Forums
reference. All imported entries are `FORD_REFERENCE`, with no implication of
PX2-specific applicability. See [data/README.md](data/README.md) for source,
duplicate handling, coverage limitations, and regeneration instructions.

The existing overview is unchanged. Module detail now renders code, description,
and the existing status text, followed by the existing raw bytes/status mask.
An expandable Description reference field exposes the source. Both current and
saved scans receive descriptions when serialized. Existing saved baselines remain
compatible because no persisted structures or raw records changed.

## Layers and raw decoding

- Scanner: unchanged; it never calls description lookup.
- `DtcDecoder`: the top two bits of byte one select P/C/B/U; the next two bits
  select the first numeric digit. The remaining nibble and byte two form the
  remaining three hexadecimal digits. `formatBaseCode` emits the five-character
  base and `formatCode` emits `Pxxxx:xx` (or B/C/U).
- Description lookup: binary search by the first two raw bytes, independent of
  failure type and status. Priority is PX2_CONFIRMED, FORD_REFERENCE, GENERIC,
  then UNKNOWN / `Description unavailable`. The confirmed and generic tables
  are currently empty because no qualifying definitions were supplied.
- Display: only serializes returned records; no filtering on description hits.
  Reference text is escaped for JSON and HTML.

The third DTC byte always remains in `DtcRecord.low` and in the displayed hex
suffix, including `:00`. No Ford failure-type definitions are guessed. The
fourth raw byte remains status and is never used as the suffix. Raw payload,
module, bus, request/response IDs, and completion/scan timestamps retain their
existing storage and association with every returned record. Records from
different modules are not merged even when their codes match.

## Files added

- `data/ford_dtc_database.csv`: Ford master, `code,description`.
- `data/px2_confirmed_dtc_database.csv`: empty confirmed override master.
- `data/generic_dtc_database.csv`: empty generic fallback master.
- `data/README.md`: source provenance, caveats, format and development workflow.
- `src/core/dtc_decoder.h`, `src/core/dtc_decoder.cpp`: dedicated raw decoder.
- `src/core/dtc_database.h`, `src/core/dtc_database.cpp`: lookup and source API.
- `src/core/dtc_database_generated.h`: sorted flash tables and shared string pool.
- `tools/import_ranger_reference.py`: repeatable initial HTML extraction.
- `tools/generate_dtc_database.py`: CSV validation and compact C++ generation.
- `tests/dtc_database_test.cpp`, `tests/dtc_database_test.py`: native tests and runner.
- `DTC_DATABASE_IMPLEMENTATION.md`: this report.

Existing files changed: `src/core/dtc.cpp` delegates its existing formatter to
the decoder; `src/app/greatscan_runtime.cpp` adds description JSON fields and
reserves space for returned descriptions; `src/network/web_dashboard.cpp` changes
only module detail rendering; `run_native_tests.sh` links the new core sources;
`tests/dtc_ui.mjs` covers description rendering and preservation of records.

## Memory measurements

Built the unchanged HEAD (`a832826`) in an isolated temporary project and built
the final working firmware with the same `esp32-can-x2` environment/toolchain.

| Metric | Original | Updated | Increase |
| --- | ---: | ---: | ---: |
| Firmware flash | 836,881 B | 887,221 B | **50,340 B** |
| Static RAM | 56,288 B | 56,288 B | **0 B** |

The string pool occupies 41,305 bytes; the Ford index including its sentinel
occupies 7,920 bytes. Two empty fallback/override tables occupy eight bytes each.
ELF symbol inspection places all of these at `0x3C...` memory-mapped flash
addresses. No heap allocation happens in the lookup itself.

Static RAM is not total runtime RAM. JSON responses temporarily hold the
description/source fields for returned records. For these Ford entries the added
fields cost 54 bytes plus the escaped description length per record (descriptions
average about 43 characters and have a maximum of 108). The serializer reserves
that extra space up front; saved scans also use a temporary parsed report.
Heap/stack peaks on physical hardware have not been measured.

## Validation

Passed:

- Original and updated ESP32 firmware builds.
- Generator freshness and malformed/duplicate CSV rejection.
- All 989 CSV descriptions compared against native firmware lookup results.
- All 65,536 base representations tested for P/C/B/U decoding and lookup bounds.
- Real database hit/miss; fixture hits across all four families; PX2 overrides
  Ford and generic; Ford overrides generic; generic fallback; UNKNOWN fallback.
- Shared string addresses across priority tables; suffix/status preservation;
  multiple returned records and identical codes in separate module reports.
- Existing native module-profile, ISO-TP, DTC parser/baseline, gauge decoder,
  and trip-computer regressions.
- Dashboard detail hit/miss, escaped descriptions, reference source, separate
  module records, saved/current views, status-mask behavior, and no write actions.
- Web application contract checks and `git diff --check`.

Commands:

```sh
python tools/generate_dtc_database.py --check
python tests/dtc_database_test.py --compiler /path/to/c++
node tests/dtc_ui.mjs
pio run -e esp32-can-x2
```

On Windows, the test runner also supports `--zig /path/to/zig.exe`; validation
used a temporary Zig 0.14.1 compiler and Node 22.14.0 runtime. The web contract
check is `tests/web_app_contract.ps1`.

Source diff inspection confirms no changes to the 14-module scan, GWM access,
CAN1/CAN2 initialization/configuration, UDS `19 02 8F` requests, ISO-TP, module
addressing, status interpretation, live gauges, or persistent baseline layout.
The runtime modifications are limited to the description include and JSON
serialization. Firmware was subsequently uploaded to the connected ESP32-S3 on
COM8 using the ROM loader after the normal upload stub timed out. The boot files
and application flash hashes verified successfully, and the device was reset.
No physical vehicle scan was performed; a repeated on-vehicle 14/14 scan remains
the hardware acceptance check.
