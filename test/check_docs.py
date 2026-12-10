#!/usr/bin/env python3
# Copyright 2025-2026 ExoSpaceLabs
# SPDX-License-Identifier: Apache-2.0
"""Check tracked Markdown inline links and extract runnable marked examples."""

import argparse
import posixpath
import re
import subprocess
from pathlib import Path
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parents[1]
FENCE = re.compile(r"^\s*(`{3,}|~{3,})(.*)$")
LINK = re.compile(
    r"\]\((?:<([^>]+)>|([^\s)]+))(?:\s+\"[^\"]*\")?\)"
    r"|(?:href|src)=\"([^\"]+)\""
    r"|^\s*\[[^\]]+\]:\s*(?:<([^>]+)>|([^\s]+))"
)
MARKER = re.compile(r"^\s*<!-- docs-check: ([a-z][a-z0-9_]*) -->\s*$")
REQUIRED = {"c_packet", "cpp_packet", "cpp_cuc", "c_stream_receiver"}


def sections(text):
    """Yield prose lines and fenced blocks, retaining source line numbers."""
    opening = None
    body = []
    for line_no, line in enumerate(text.splitlines(), 1):
        match = FENCE.match(line)
        if opening:
            if (match and match[1][0] == opening[1][0]
                    and len(match[1]) >= len(opening[1])
                    and not match[2].strip()):
                yield opening[0], opening[2], "\n".join(body)
                opening, body = None, []
            else:
                body.append(line)
        elif match:
            opening = (line_no, match[1], match[2].strip().lower())
        else:
            yield line_no, None, line
    if opening:
        raise ValueError(f"unclosed fenced block at line {opening[0]}")


def heading_ids(prose):
    ids = set()
    for _, line in prose:
        ids.update(re.findall(r'\bid="([^"]+)"', line))
        heading = re.match(r"^#{1,6}\s+(.+?)\s*#*\s*$", line)
        if not heading:
            continue
        label = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", heading[1])
        label = re.sub(r"<[^>]+>", "", label)
        base = re.sub(r"[^\w\- ]", "", label.lower()).replace(" ", "-")
        candidate, suffix = base, 1
        while candidate in ids:
            candidate = f"{base}-{suffix}"
            suffix += 1
        ids.add(candidate)
    return ids


def resolve(source, target):
    """Return tracked path and fragment; external URLs are out of scope."""
    url = urlsplit(target)
    if url.scheme or url.netloc:
        return None
    path = unquote(url.path)
    if not path:
        dest = source
    elif path.startswith("/"):
        dest = posixpath.normpath(path.lstrip("/"))
    else:
        dest = posixpath.normpath(posixpath.join(posixpath.dirname(source), path))
    return dest, unquote(url.fragment)


def collect():
    tracked = set(subprocess.check_output(
        ["git", "ls-files", "-z"], cwd=ROOT
    ).decode("utf-8").rstrip("\0").split("\0"))
    directories = {str(parent.as_posix()) for path in tracked
                   for parent in Path(path).parents}
    prose, headings, examples, errors = {}, {}, {}, []
    for path in sorted(p for p in tracked if p.lower().endswith(".md")):
        pending = None
        prose[path] = []
        try:
            for number, language, text in sections(
                    (ROOT / path).read_text(encoding="utf-8")):
                if language is None:
                    prose[path].append((number, text))
                    marker = MARKER.fullmatch(text)
                    if marker:
                        if pending:
                            errors.append(f"{path}:{pending[0]}: missing marked fence")
                        pending = (number, marker[1])
                    elif text.strip() and pending:
                        errors.append(f"{path}:{pending[0]}: marker must precede fence")
                        pending = None
                elif pending:
                    _, name = pending
                    if language not in {"c", "cpp"} or name in examples:
                        errors.append(f"{path}:{number}: invalid or duplicate example {name}")
                    elif not re.search(r"\bint\s+main\s*\(", text):
                        errors.append(f"{path}:{number}: example {name} needs main()")
                    else:
                        examples[name] = (language, text)
                    pending = None
            if pending:
                errors.append(f"{path}:{pending[0]}: missing marked fence")
        except (ValueError, OSError) as exc:
            errors.append(f"{path}: {exc}")
        headings[path] = heading_ids(prose[path])

    local = fragments = 0
    for path, lines in prose.items():
        for number, line in lines:
            for match in LINK.finditer(line):
                target = next(value for value in match.groups() if value is not None)
                try:
                    result = resolve(path, target)
                except ValueError as exc:
                    errors.append(f"{path}:{number}: invalid link {target}: {exc}")
                    continue
                if result is None:
                    continue
                dest, fragment = result
                local += 1
                if dest not in tracked and dest not in directories:
                    errors.append(f"{path}:{number}: missing target {target}")
                elif fragment and dest in headings:
                    fragments += 1
                    if fragment not in headings[dest]:
                        errors.append(f"{path}:{number}: missing heading {target}")
    missing = REQUIRED - examples.keys()
    if missing:
        errors.append("missing runnable examples: " + ", ".join(sorted(missing)))
    print(f"Markdown files: {len(prose)}, local links: {local}, "
          f"heading fragments: {fragments}, runnable examples: {len(examples)}")
    if errors:
        raise SystemExit("\n".join(errors))
    return examples


def extract(examples, directory):
    version = (ROOT / "VERSION").read_text(encoding="utf-8").strip()
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version):
        raise SystemExit("VERSION must contain MAJOR.MINOR.PATCH")
    directory.mkdir(parents=True, exist_ok=True)
    cmake = [
        "cmake_minimum_required(VERSION 3.16)",
        "project(CCSDSPackDocumentationExamples LANGUAGES C CXX)",
        "set(CMAKE_C_STANDARD 11)",
        "set(CMAKE_C_STANDARD_REQUIRED ON)",
        "set(CMAKE_C_EXTENSIONS OFF)",
        "set(CMAKE_CXX_STANDARD 17)",
        "set(CMAKE_CXX_STANDARD_REQUIRED ON)",
        "set(CMAKE_CXX_EXTENSIONS OFF)",
        f"find_package(CCSDSPack {version} EXACT CONFIG REQUIRED)",
        "enable_testing()",
    ]
    for name, (language, code) in sorted(examples.items()):
        source = f"{name}.{language}"
        (directory / source).write_text(code + "\n", encoding="utf-8")
        target = "ccsdspack::c" if language == "c" else "ccsdspack::CCSDSPack"
        cmake.extend([f"add_executable({name} {source})",
                      f"target_link_libraries({name} PRIVATE {target})",
                      f"add_test(NAME {name} COMMAND {name})"])
    (directory / "CMakeLists.txt").write_text("\n".join(cmake) + "\n",
                                              encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--extract-dir", type=Path)
    args = parser.parse_args()
    examples = collect()
    if args.extract_dir:
        extract(examples, args.extract_dir)


if __name__ == "__main__":
    main()
