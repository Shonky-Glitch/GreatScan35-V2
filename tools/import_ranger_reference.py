#!/usr/bin/env python3
"""One-time import of a locally downloaded Ranger-Forums reference HTML page.

Preserve source wording, collapse identical repeats, and retain conflicting
alternatives without selecting a model-specific meaning. No network dependency.
"""
import argparse
import csv
from html.parser import HTMLParser
from pathlib import Path
import re


class ReferenceParser(HTMLParser):
    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.in_post = False
        self.depth = 0
        self.item = None
        self.rows = []

    def handle_starttag(self, tag, attrs):
        if tag == "div":
            if dict(attrs).get("id") == "post_message_2194853":
                self.in_post = True
            if self.in_post:
                self.depth += 1
        if self.in_post and tag == "li":
            self.item = []

    def handle_data(self, data):
        if self.item is not None:
            self.item.append(data)

    def handle_endtag(self, tag):
        if self.in_post and tag == "li" and self.item is not None:
            text = " ".join("".join(self.item).split())
            match = re.fullmatch(r"([PCBU][0-3][0-9A-F]{3})\s*-\s*(.+)", text)
            if not match:
                raise ValueError(f"Unrecognized reference row: {text}")
            self.rows.append(match.groups())
            self.item = None
        if self.in_post and tag == "div":
            self.depth -= 1
            if self.depth == 0:
                self.in_post = False


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("html", type=Path)
    parser.add_argument("--output", type=Path, default=Path(__file__).resolve().parents[1] / "data/ford_dtc_database.csv")
    args = parser.parse_args()
    source = ReferenceParser()
    source.feed(args.html.read_text(encoding="utf-8-sig"))
    if not source.rows:
        parser.error("Reference post missing or empty; refusing to overwrite CSV")
    codes = {}
    for code, description in source.rows:
        variants = codes.setdefault(code, [])
        if description not in variants:
            variants.append(description)
    with args.output.open("w", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["code", "description"])
        for code, variants in sorted(codes.items()):
            description = variants[0] if len(variants) == 1 else "Reference alternatives: " + " / ".join(variants)
            writer.writerow([code, description])
    print(f"Imported {len(source.rows)} rows as {len(codes)} unique codes")
    print("Conflicting alternatives: " + ", ".join(code for code, variants in codes.items() if len(variants) > 1))


if __name__ == "__main__":
    main()
