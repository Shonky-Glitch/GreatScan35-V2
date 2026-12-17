# DTC description sources

The CSV files are the human-editable masters, with exactly two columns:
`code,description`. Use UTF-8 and normal CSV quoting for descriptions containing
commas or quotes. The three base tables use uppercase five-character codes.
`ford_dtc_detail_database.csv` uses exact full codes such as `C0031:07`, including
the two-digit hexadecimal failure-type byte. The generator rejects duplicate
codes, invalid codes, empty descriptions, and control characters.

Lookup priority is:

1. `px2_confirmed_dtc_database.csv` (`PX2_CONFIRMED`)
2. Exact full-code match in `ford_dtc_detail_database.csv` (`FORD_REFERENCE`)
3. `ford_dtc_database.csv` (`FORD_REFERENCE`)
4. `generic_dtc_database.csv` (`GENERIC`)
5. `Description unavailable` (`UNKNOWN`)

The PX2-confirmed master is intentionally empty. Only add entries to that master
when supporting PX2 evidence exists. Generic OBD code views use the generic-only
lookup and never fall back to Ford descriptions for another manufacturer's codes.

## Generic reference import

Imported **9,248 generic reference descriptions** from the MIT-licensed
[Wal33D/dtc-database](https://github.com/Wal33D/dtc-database/tree/04c43d72e7db7197658b6f72fe582c5076d9eee8)
at commit `04c43d72e7db7197658b6f72fe582c5076d9eee8`, using only its four P/C/B/U
source lists. This is a community reference, not a purchased SAE database or
manufacturer service information. Source file hashes and the full MIT notice
are retained in `licenses/`.

The importer excludes manufacturer-controlled ranges and reserved labels. It
also excludes conflicting duplicate definitions instead of picking one; P3400
was the one conflicting code in this source. Unknown codes remain readable and
show `Description unavailable`. The presence of B/C/U descriptions does not make
their modules reachable through generic emissions OBD.

To reproduce from a checkout of the pinned source:

    python tools/import_generic_dtc.py /path/to/dtc-database
    python tools/generate_dtc_database.py

The importer copies data only and does not execute upstream tooling. Tests check
every imported description through the native generic lookup, along with
manufacturer-range exclusions, conflict handling and the existing Ford priority.

## Ford reference import

Source: [Extensive Trouble Code List, Ranger-Forums](https://www.ranger-forums.com/general-ford-ranger-discussion-15/extensive-trouble-code-list-166445/),
post `2194853`, downloaded 2026-09-21. The post describes its coverage as Ford-wide,
including Rangers. This is a description reference, not proof that a code applies
to PX2, a specific module, or the connected vehicle.

Imported 995 source rows as **989 unique P codes**. The supplied post contains no
B, C, or U entries. Later additions are recorded separately below.
P0576 appeared twice with identical text and was collapsed. P1501, P1791, P1792,
P1793, and P1890 each had two different descriptions. Both are retained in a single
`Reference alternatives: ... / ...` description; neither was arbitrarily selected
as the PX2 meaning. Source wording, including unusual entries and spelling, was
preserved. Descriptions have not been independently validated against Ford service
information. No failure-type definitions were imported from that forum post.

The downloaded UTF-8 HTML snapshot used for this import had SHA-256
`c453d0516472ba4019a439f9c364a6b512367f31a0c646d7f737e82f7a151c29`.
The HTML is not a build input; the CSV is the retained master.

To repeat the initial extraction from a saved UTF-8 HTML page:

```sh
python tools/import_ranger_reference.py /path/to/reference.html
```

This extraction overwrites the Ford CSV, including later additions, and should
only be used deliberately; ordinary future edits belong in the CSV. It restricts extraction to the source
post, validates every list row, collapses identical duplicates, and retains
conflicting alternatives.

## Ranger workshop reference additions, 3 November 2026

The Ford base table now contains **990 entries**, including the added `B1319`
automatic-transmission shift-interlock reference. The separate full-code table
contains **six exact references**: `B1319:11`, `B1319:15`, `C0031:01`, `C0031:07`,
`U3000:41` and `U3000:49`.

Source: the [Ford-authored 2015–2016 Ranger ICA workshop copy](https://pdfcoffee.com/ford-ranger-px-mkii-workshop-manual-pdf-free.html),
sections 307-05 (automatic shift interlock), 206-09 (ABS) and 211-02B (power
steering). Descriptions are brief paraphrases of those charts. These are workshop
references, not codes confirmed on the user's vehicle, and do not establish an
exhaustive PX2 catalogue. The PX2-confirmed table remains empty. See
[the source audit](../DTC_PX2_SOURCE_AUDIT.md) for applicability limits.

Exact matching preserves the difference between electrical/mechanical and
checksum/internal faults. An unlisted failure type falls back to the base
description. The raw failure-type and status bytes are retained. Generic OBD
continues using only the generic table, without borrowing these Ford definitions.

After editing any CSV, regenerate and check in the firmware header:

```sh
python tools/generate_dtc_database.py
python tools/generate_dtc_database.py --check
```

The checked-in header permits offline firmware builds without a generator build
dependency. Always run `--check` before building after CSV edits. To generate
isolated tables for another source or tests, use `--data-dir` and `--output`.

The generator sorts encoded 16-bit base keys and 24-bit full-code keys, sharing
identical UTF-8 strings across all four tables. Each ESP32 index entry occupies
eight bytes (32-bit pool offset plus a 16-bit base key with padding, or a 32-bit
full-code key). Each table has one sentinel for empty-table
and end-of-search handling. Binary search returns a pointer into the shared
`PROGMEM` pool using ESP32's memory-mapped flash. The whole database is never
copied into RAM. This implementation targets ESP32, not AVR flash access.
