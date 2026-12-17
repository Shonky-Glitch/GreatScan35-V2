"""Import pinned, attributed reference data; no upstream scripts are executed."""
import argparse
import csv
import hashlib
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
COMMIT = "04c43d72e7db7197658b6f72fe582c5076d9eee8"

def is_generic(code):
    if code[1] == "0":
        return True
    if code[0] == "P":
        return code[1] == "2" or int(code[1:], 16) >= 0x3400
    return code[0] == "U" and code[1] == "3"

def import_codes(source):
    rows, conflicts, skipped = {}, set(), 0
    manifest = []
    for family in "PCBU":
        path = source / "data/source-data" / (family.lower() + "_codes.txt")
        raw = path.read_bytes()
        manifest.append(f"{path.name}: {hashlib.sha256(raw).hexdigest()}")
        for number, line in enumerate(raw.decode("utf-8-sig").splitlines(), 1):
            if not line.strip():
                continue
            match = re.fullmatch(r"([PCBU][0-3][0-9A-F]{3}) - (.+)", line.strip())
            if not match or match[1][0] != family:
                raise ValueError(f"{path}:{number}: malformed entry")
            code, text = match.groups()
            if not is_generic(code) or re.search(r"\breserved\b|manufacturer[ -]controlled|manufacturer[ -]specific", text, re.I):
                skipped += 1
                continue
            if code in rows and rows[code] != text:
                conflicts.add(code)
            rows[code] = text
    for code in conflicts:
        del rows[code]
    return rows, manifest, skipped, conflicts

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    args = parser.parse_args()
    revision = subprocess.check_output(["git", "-C", str(args.source), "rev-parse", "HEAD"], text=True).strip()
    if revision != COMMIT:
        raise ValueError("Source revision differs from the reviewed pinned commit")
    rows, manifest, skipped, conflicts = import_codes(args.source)
    if len(rows) < 1000:
        raise ValueError("Unexpectedly small source; inspect before importing")
    target = ROOT / "data/generic_dtc_database.csv"
    with target.open("w", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["code", "description"])
        writer.writerows(sorted(rows.items()))
    licenses = ROOT / "data/licenses"
    licenses.mkdir(exist_ok=True)
    (licenses / "dtc-database-MIT.txt").write_bytes((args.source / "LICENSE").read_bytes())
    (licenses / "generic-dtc-source.txt").write_text(
        "Source: https://github.com/Wal33D/dtc-database\nCommit: " + COMMIT + "\n" +
        "License: MIT; see dtc-database-MIT.txt\nImported: " + str(len(rows)) +
        " generic reference descriptions\nExcluded OEM/reserved rows: " + str(skipped) +
        "\nExcluded conflicting codes: " + ", ".join(sorted(conflicts)) + "\n" + "\n".join(manifest) + "\n",
        encoding="utf-8")
    print(f"Imported {len(rows)} generic references; excluded {skipped} OEM/reserved entries and {len(conflicts)} conflicts.")

if __name__ == "__main__":
    main()
