#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Fails if a setting does nothing: every key in data/schema.json must be read somewhere, or be stored in a KDE file.
import json, pathlib, re, sys
root = pathlib.Path(__file__).resolve().parent.parent
text = "\n".join(p.read_text(errors="ignore") for d in ("src", "qml/shell", "qml/org", "qml/settings", "lockscreen", "kwin", "login") for p in (root / d).rglob("*") if p.suffix in (".cpp", ".h", ".qml", ".js"))
dead = []
for s in json.loads((root / "data/schema.json").read_text()):
    k = s["key"]
    if "store" in s or (k.startswith("color") and k[5:6].isupper()):
        continue
    if not re.search(r'(Config\.%s\b|"%s")' % (k, k), text):
        dead.append(k)
names = set(re.findall(r"\bConfig\.([a-zA-Z0-9]+)\b(?!\()", text)) - {s["key"] for s in json.loads((root / "data/schema.json").read_text())}
names -= {n for n in names if n[0].isupper()} | {"schema", "changed", "historyChanged"}
print("settings nothing reads:", dead or "none"); print("names that are no setting:", sorted(names) or "none")
sys.exit(bool(dead or names))
