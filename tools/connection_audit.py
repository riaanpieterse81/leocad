#!/usr/bin/env python3

import argparse
from collections import Counter, defaultdict
from pathlib import Path, PurePosixPath
import re
import sys
import zipfile


CONNECTOR_NAME = re.compile(r"(?:axle|axl|peg|conn|beam).*hol|^(?:connect|confric)", re.IGNORECASE)
GEOMETRY_ONLY_TITLE = re.compile(r"\b(?:edge|edges|tooth|perimeter|negative|rib|ring)\b", re.IGNORECASE)
REGISTRY_ENTRY = re.compile(r'\{\s*"([^"]+\.DAT)"')


def parse_arguments():
	parser = argparse.ArgumentParser(description="Audit connector-like LDraw primitive references used by a parts library.")
	parser.add_argument("library", type=Path, help="Path to an LDraw complete.zip archive")
	parser.add_argument("--limit", type=int, default=40, help="Maximum unregistered candidates to print (default: 40, 0 means all)")
	parser.add_argument("--all", action="store_true", help="Include registered primitives and likely geometry-only fragments in the detailed table")
	return parser.parse_args()


def read_registry(source_path):
	try:
		text = source_path.read_text(encoding="utf-8")
	except OSError as error:
		raise RuntimeError(f"cannot read connector registry {source_path}: {error}") from error

	return {match.group(1).upper() for match in REGISTRY_ENTRY.finditer(text)}


def read_text(archive, member):
	try:
		return archive.read(member).decode("utf-8-sig", errors="replace")
	except KeyError:
		return ""


def referenced_primitives(archive):
	counts = Counter()
	examples = defaultdict(set)

	for member in archive.namelist():
		path = PurePosixPath(member)
		if len(path.parts) < 3 or path.parts[0].lower() != "ldraw" or path.parts[1].lower() != "parts" or path.suffix.lower() != ".dat":
			continue

		for line in read_text(archive, member).splitlines():
			fields = line.split(maxsplit=14)
			if len(fields) != 15 or fields[0] != "1":
				continue

			name = fields[14].replace("\\", "/").upper()
			base_name = PurePosixPath(name).name
			if CONNECTOR_NAME.search(base_name):
				counts[base_name] += 1
				if len(path.parts) == 3:
					examples[base_name].add(path.name.upper())

	return counts, examples


def primitive_titles(archive):
	titles = {}

	for member in archive.namelist():
		path = PurePosixPath(member)
		if len(path.parts) < 3 or path.parts[0].lower() != "ldraw" or path.parts[1].lower() != "p" or path.suffix.lower() != ".dat":
			continue

		text = read_text(archive, member)
		first_line = text.splitlines()[0] if text else ""
		title = first_line[2:].strip() if first_line.startswith("0 ") else ""
		titles[path.name.upper()] = title

	return titles


def print_table(rows):
	print(f"{'USES':>6}  {'STATUS':<10}  {'PRIMITIVE':<20}  {'DESCRIPTION':<58}  EXAMPLE PARTS")
	print(f"{'-' * 6}  {'-' * 10}  {'-' * 20}  {'-' * 58}  {'-' * 30}")

	for count, status, name, title, examples in rows:
		print(f"{count:>6}  {status:<10}  {name:<20}  {title:<58}  {examples}")


def main():
	args = parse_arguments()
	source_root = Path(__file__).resolve().parents[1]
	registry = read_registry(source_root / "common" / "lc_partconnection.cpp")

	try:
		with zipfile.ZipFile(args.library) as archive:
			counts, examples = referenced_primitives(archive)
			titles = primitive_titles(archive)
	except (OSError, zipfile.BadZipFile) as error:
		print(f"connection audit: cannot read {args.library}: {error}", file=sys.stderr)
		return 1

	def example_text(name):
		return ", ".join(sorted(examples.get(name, ()))[:5]) or "-"

	registered = [(count, "registered", name, titles.get(name, "description unavailable"), example_text(name)) for name, count in counts.items() if name in registry]
	unregistered = [(count, name, titles.get(name, "description unavailable")) for name, count in counts.items() if name not in registry]
	candidates = [(count, "candidate", name, title, example_text(name)) for count, name, title in unregistered if not GEOMETRY_ONLY_TITLE.search(title)]
	geometry = [(count, "geometry", name, title, example_text(name)) for count, name, title in unregistered if GEOMETRY_ONLY_TITLE.search(title)]
	registered.sort(key=lambda row: (-row[0], row[2]))
	candidates.sort(key=lambda row: (-row[0], row[2]))
	geometry.sort(key=lambda row: (-row[0], row[2]))

	rows = candidates
	if args.all:
		rows = sorted(registered + candidates + geometry, key=lambda row: (-row[0], row[2]))

	if args.limit > 0:
		rows = rows[:args.limit]

	print(f"Registered connector primitives: {len(registry)}")
	print(f"Registered connector references: {sum(row[0] for row in registered)}")
	print(f"Unregistered semantic candidates: {len(candidates)} names / {sum(row[0] for row in candidates)} references")
	print(f"Likely geometry-only fragments: {len(geometry)} names / {sum(row[0] for row in geometry)} references")
	print()
	print_table(rows)
	return 0


if __name__ == "__main__":
	sys.exit(main())
