# DTC description sources

The CSV files are the human-editable masters, with exactly two columns:
`code,description`. Use UTF-8, uppercase five-character base codes, and normal
CSV quoting for descriptions containing commas or quotes. Suffixes do not belong
in this base-description database. The generator rejects duplicate codes,
invalid codes, empty descriptions, and control characters.

Lookup priority is:

1. `px2_confirmed_dtc_database.csv` (`PX2_CONFIRMED`)
2. `ford_dtc_database.csv` (`FORD_REFERENCE`)
3. `generic_dtc_database.csv` (`GENERIC`)
4. `Description unavailable` (`UNKNOWN`)

The PX2 and generic masters are intentionally empty. No verified PX2 description
source or existing standardized description table was supplied. Only add entries
to the confirmed master when supporting PX2 evidence exists.

## Ford reference import

Source: [Extensive Trouble Code List, Ranger-Forums](https://www.ranger-forums.com/general-ford-ranger-discussion-15/extensive-trouble-code-list-166445/),
post `2194853`, downloaded 2026-09-21. The post describes its coverage as Ford-wide,
including Rangers. This is a description reference, not proof that a code applies
to PX2, a specific module, or the connected vehicle.

Imported 995 source rows as **989 unique P codes**. The supplied post contains no
B, C, or U entries. Their decoding works; missing descriptions use the fallback.
P0576 appeared twice with identical text and was collapsed. P1501, P1791, P1792,
P1793, and P1890 each had two different descriptions. Both are retained in a single
`Reference alternatives: ... / ...` description; neither was arbitrarily selected
as the PX2 meaning. Source wording, including unusual entries and spelling, was
preserved. Descriptions have not been independently validated against Ford service
information. No failure-type definitions were imported.

The downloaded UTF-8 HTML snapshot used for this import had SHA-256
`c453d0516472ba4019a439f9c364a6b512367f31a0c646d7f737e82f7a151c29`.
The HTML is not a build input; the CSV is the retained master.

To repeat the initial extraction from a saved UTF-8 HTML page:

```sh
python tools/import_ranger_reference.py /path/to/reference.html
```

This extraction overwrites the Ford CSV and should only be used deliberately;
ordinary future edits belong in the CSV. It restricts extraction to the source
post, validates every list row, collapses identical duplicates, and retains
conflicting alternatives.

After editing any CSV, regenerate and check in the firmware header:

```sh
python tools/generate_dtc_database.py
python tools/generate_dtc_database.py --check
```

The checked-in header permits offline firmware builds without a generator build
dependency. Always run `--check` before building after CSV edits. To generate
isolated tables for another source or tests, use `--data-dir` and `--output`.

The generator sorts encoded 16-bit base keys and shares identical UTF-8 strings
across all three tables. Each ESP32 index entry occupies eight bytes (32-bit pool
offset, 16-bit key, alignment padding). Each table has one sentinel for empty-table
and end-of-search handling. Binary search returns a pointer into the shared
`PROGMEM` pool using ESP32's memory-mapped flash. The whole database is never
copied into RAM. This implementation targets ESP32, not AVR flash access.
