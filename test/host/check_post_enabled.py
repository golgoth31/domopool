#!/usr/bin/env python3
"""Source invariants for the cross-task POST policy flag."""

from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / "lib/Anetwork/src/Anetwork.cpp").read_text()
failures = []

if "#include <atomic>" not in source:
    failures.append("Anetwork.cpp does not include <atomic>")
if not re.search(r"static\s+std::atomic<bool>\s+postEnabled\s*\{\s*true\s*\}", source):
    failures.append("postEnabled is not a std::atomic<bool> initialized to true")

authorize = re.search(
    r"static bool authorizeRequest\(.*?\n\}", source, re.DOTALL
)
if not authorize or "postEnabled.load(std::memory_order_acquire)" not in authorize.group(0):
    failures.append("HTTP authorization does not acquire-load postEnabled")

stores = re.findall(
    r"postEnabled\.store\(config\.network\.allow_post,\s*std::memory_order_release\)",
    source,
)
if len(stores) != 2:
    failures.append("startup and handleNetwork must both release-store postEnabled")
if re.search(r"(?<![:\w])postEnabled\s*=", source):
    failures.append("postEnabled still has an unsynchronized plain assignment")

if failures:
    for failure in failures:
        print(f"FAIL: {failure}", file=sys.stderr)
    sys.exit(1)

print("OK: postEnabled atomic acquire/release invariants passed")
