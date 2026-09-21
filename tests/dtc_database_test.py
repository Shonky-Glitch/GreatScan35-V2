"""Generator validation plus native decoder/lookup tests (real data and fixtures).

Usage: python tests/dtc_database_test.py [--compiler /path/to/c++]
       python tests/dtc_database_test.py --zig /path/to/zig
"""
import argparse
import csv
import importlib.util
from pathlib import Path
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("generator", ROOT / "tools/generate_dtc_database.py")
generator = importlib.util.module_from_spec(spec)
spec.loader.exec_module(generator)


def write_csv(path, rows):
    with path.open("w", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["code", "description"])
        writer.writerows(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="c++")
    parser.add_argument("--zig")
    args = parser.parse_args()
    compiler = [args.zig, "c++", "-target", "x86_64-windows-gnu"] if args.zig else [args.compiler]
    content, counts, _ = generator.generate(ROOT / "data")
    assert content == (ROOT / "src/core/dtc_database_generated.h").read_text(encoding="utf-8")
    assert counts["FORD_DTC_DATABASE"] == 989
    # Windows may briefly lock a just-executed binary during antivirus scanning.
    with tempfile.TemporaryDirectory(prefix="greatscan-dtc-tests-", ignore_cleanup_errors=True) as temporary:
        temp = Path(temporary)
        bad = temp / "invalid.csv"
        for rows in ([('P0218', '')], [('P4218', 'bad')], [('p0218', 'bad')],
                     [('P0218:49', 'bad')], [('P0218', 'a'), ('P0218', 'b')],
                     [('P0218', 'bad\x00text')], [('P0218', 'bad\ntext')]):
            write_csv(bad, rows)
            try:
                generator.read_codes(bad)
            except ValueError:
                pass
            else:
                raise AssertionError(f"Accepted invalid input: {rows!r}")
        fixtures = (
            [('P0218', 'Confirmed fixture')],
            [('U0001', 'Quoted "reference", \\ UTF-8: é'), ('B0001', 'Shared fixture'), ('P0218', 'Ford fixture')],
            [('C0001', 'Shared fixture'), ('B0001', 'Generic overridden'), ('P0218', 'Generic fixture')],
        )
        for (filename, _), rows in zip(generator.TABLES, fixtures):
            write_csv(temp / filename, rows)
        fixture, _, _ = generator.generate(temp)
        assert fixture.count('0x0218') == 3
        (temp / "fixture.h").write_text(fixture, encoding="utf-8")
        common = compiler + ['-std=c++17', '-Wall', '-Wextra', '-Werror', '-Isrc/core']
        core = ['src/core/dtc.cpp', 'src/core/dtc_decoder.cpp', 'src/core/dtc_database.cpp']
        for name, flags in [('real', []), ('fixture', ['-DDTC_TEST_FIXTURE', '-DDTC_DATABASE_GENERATED_HEADER="fixture.h"', '-I' + str(temp)])]:
            exe = temp / (name + '.exe')
            subprocess.run(common + flags + ['tests/dtc_database_test.cpp'] + core + ['-o', str(exe)], cwd=ROOT, check=True)
            subprocess.run([str(exe)], check=True)
        # Check every imported row through the firmware lookup, including endpoints.
        rows = generator.read_codes(ROOT / 'data/ford_dtc_database.csv')
        checks = ['#include <cassert>', '#include <cstring>', '#include "dtc_database.h"', 'int main() {']
        for code, description in rows.items():
            key = generator.code_key(code)
            literal = ''.join(f'\\{byte:03o}' for byte in description.encode('utf-8'))
            checks.append(f'assert(std::strcmp(lookupDtcDescription({{{key >> 8}, {key & 255}, 0x49, 8}}).text, "{literal}") == 0);')
        checks.append('}')
        (temp / 'all_rows.cpp').write_text('\n'.join(checks), encoding='utf-8')
        exe = temp / 'all_rows.exe'
        subprocess.run(common + [str(temp / 'all_rows.cpp')] + core + ['-o', str(exe)], cwd=ROOT, check=True)
        subprocess.run([str(exe)], check=True)
        exe = temp / 'native_smoke.exe'
        subprocess.run(common + ['tests/native_smoke.cpp', 'src/core/isotp.cpp', 'src/core/decoders.cpp', 'src/core/trip_computer.cpp'] + core + ['-o', str(exe)], cwd=ROOT, check=True)
        subprocess.run([str(exe)], check=True)
    print('DTC tests passed: generator validation, all 989 rows, all 65536 base codes, priority, pooled strings, raw/status retention, and native regressions.')


if __name__ == '__main__':
    main()
