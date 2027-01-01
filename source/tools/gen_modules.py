#!/usr/bin/env python3
"""gen_modules.py -- generate ExtendRR's registry from per-folder manifests.

  python3 -I source/tools/gen_modules.py            write generated files
  python3 -I source/tools/gen_modules.py --check    fail when they are stale

Manifest version 1 owns module identity, defaults, descriptions, explicit
runtime order and C-source positions. Filesystem order never decides either.
Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REGISTRY = ROOT / "src/core/modules.c"
INDEX = ROOT / "src/core/modules.json"
BUILD = ROOT / "build.sh"
BUILD_SOURCES = ROOT / "src/generated_sources.sh"
CORE_SOURCES = ROOT / "src/core_sources.txt"
INCLUDE = 'SRCS=""\n. "$(dirname "$0")/src/generated_sources.sh"\n'


def load():
    modules, sources = [], []
    for path in sorted(ROOT.glob("src/**/module.json")):
        data = json.loads(path.read_text())
        if data.get("version") != 1:
            raise ValueError(f"{path}: expected version 1")
        positions = data.get("source_positions", {})
        for source in data.get("sources", []):
            if not re.fullmatch(r"(?:src|third_party)/[\w./-]+\.c", source) or not (ROOT / source).is_file():
                raise ValueError(f"{path}: invalid or missing source {source}")
            if source not in positions:
                raise ValueError(f"{path}: {source} has no source position")
            sources.append((positions[source], source))
        for module in data.get("modules", []):
            for field in ("id", "key", "default", "description", "order"):
                if field not in module:
                    raise ValueError(f"{path}: module lacks {field}")
            if not re.fullmatch(r"[a-z][a-z0-9_]*", module["id"] + module["key"]):
                raise ValueError(f"{path}: invalid module id or key")
            if module["default"] not in (0, 1):
                raise ValueError(f"{path}: default must be 0 or 1")
            modules.append((module["order"], module))
    modules.sort(key=lambda row: (row[0], row[1]["id"]))
    sources.sort(key=lambda row: (row[0], row[1]))
    modules = [module for _, module in modules]
    sources = [source for _, source in sources]
    for values, what in (([m["id"] for m in modules], "id"), ([m["key"] for m in modules], "key"),
                         ([m["order"] for m in modules], "order"), (sources, "source")):
        if len(set(values)) != len(values):
            raise ValueError(f"a module {what} or source is used twice")
    return modules, sources


def check_descriptors(modules):
    wanted = {module["id"]: module for module in modules}
    found = set()
    pattern = re.compile(r"const\s+xrr_module\s+xrr_mod_(\w+)\s*=\s*\{([^;]+)\};", re.S)
    for path in (ROOT / "src").rglob("*.c"):
        for match in pattern.finditer(path.read_text()):
            symbol, body = match[1], match[2]
            if symbol in found:
                raise ValueError(f"{symbol}: more than one descriptor")
            found.add(symbol)
            if symbol not in wanted:
                raise ValueError(f"{symbol}: descriptor has no manifest entry ({path})")
            parts = [part.strip() for part in body.split(",")]
            def field(name, at):
                named = re.search(rf"\.{name}\s*=\s*([^,]+)", body)
                value = named[1] if named else None if parts[0].startswith(".") else parts[at] if at < len(parts) else None
                return value.strip().strip('"') if value else None
            actual = (field("name", 0), int(field("def_on", 1) or 0))
            module = wanted[symbol]
            if actual != (module["key"], module["default"]):
                raise ValueError(f"{symbol}: manifest {module['key']}/{module['default']}, descriptor {actual} ({path})")
            if not actual[1] and any(re.search(rf'xrr_cfg_on\("{actual[0]}", 1\)', other.read_text()) for other in path.parent.glob("*.c")):
                raise ValueError(f"{symbol}: def_on 0, but its code reads {actual[0]} as on when the line is missing: the menu would say OFF while it runs ({path})")
    if found != set(wanted):
        raise ValueError(f"modules without descriptors: {sorted(set(wanted) - found)}")


def registry_text(modules):
    declarations = [f"extern const xrr_module xrr_mod_{m['id']};  /* {m['description']} */" for m in modules]
    pointers = [f"    &xrr_mod_{m['id']}," + (f" /* {m['note']} */" if m.get("note") else "") for m in modules]
    return """/* modules.c -- generated from the per-folder module.json files. Do not edit by hand.
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR). GPL-3.0-or-later.
 * Explicit manifest order preserves init and key priority, not filesystem order.
 */
#include "xrr.h"

""" + "\n".join(declarations) + "\n\nconst xrr_module *const xrr_modules[] = {\n" + "\n".join(pointers) + "\n    NULL\n};\n"


def sources_text(sources):
    lines = ["# Generated by tools/gen_modules.py from per-folder module.json files. Do not edit."]
    lines.extend(f'SRCS="$SRCS {source}"' for source in sources)
    return "\n".join(lines) + "\n"


DEPENDENCY = "# tools/gen_modules.py derives src/generated_sources.sh and src/core/modules.json from src/**/module.json.\n"


def build_text(text):
    marker = "# XZ Mods files:"
    if marker not in text:
        raise ValueError("build.sh has no XZ boundary")
    prefix, suffix = text.split(marker, 1)
    if INCLUDE not in prefix:
        start = prefix.find('SRCS="')
        if start < 0:
            raise ValueError("build.sh has no source assignment before the XZ boundary")
        prefix = prefix[:start] + INCLUDE
    prefix = "".join(line for line in prefix.splitlines(keepends=True) if line.startswith("# tools/gen_modules.py derives ") is False)
    return prefix + DEPENDENCY + marker + suffix


def outputs(modules, sources):
    index_modules = [{key: module[key] for key in ("id", "key", "default", "description", "order")} for module in modules]
    return {
        REGISTRY: registry_text(modules),
        INDEX: json.dumps({"version": 1, "modules": index_modules, "sources": sources}, indent=2) + "\n",
        BUILD_SOURCES: sources_text(sources),
        BUILD: build_text(BUILD.read_text()),
    }


def main():
    modules, sources = load()
    check_descriptors(modules)
    for path, content in outputs(modules, sources).items():
        if "--check" in sys.argv:
            if not path.exists() or path.read_text() != content:
                print(f"FAIL {path.relative_to(ROOT)} is stale: python3 -I source/tools/gen_modules.py")
                return 1
            print(f"PASS {path.relative_to(ROOT)}")
        else:
            path.write_text(content)
            print(f"wrote {path.relative_to(ROOT)}")
    print(f"{len(modules)} modules, {len(sources)} source files")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (ValueError, json.JSONDecodeError) as error:
        sys.exit(f"gen_modules: {error}")
