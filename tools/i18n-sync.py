#!/usr/bin/python3
# Regera src/i18n/en.json (a lista de textos) a partir dos qsTr()/tr() das fontes. Os textos-fonte estão em português.
import json, re, sys, pathlib
root = pathlib.Path(sys.argv[1])
found = {}
pat = re.compile(r'''(?<![A-Za-z0-9_.])(?:qsTr|tr)\(\s*("(?:[^"\\]|\\.)*"|'(?:[^'\\]|\\.)*')''')
for f in sorted(list((root/"src").rglob("*.qml")) + list((root/"src").rglob("*.cpp")) + list((root/"src").rglob("*.js"))):
    for m in pat.finditer(f.read_text()):
        lit = m.group(1)
        text = json.loads(lit) if lit[0] == '"' else json.loads('"' + lit[1:-1].replace('"','\\"') + '"')
        found[text] = text
out = {k: found[k] for k in sorted(found)}
(root/"src/i18n/en.json").write_text(json.dumps(out, ensure_ascii=False, indent=2) + "\n")
print(len(out), "textos")
