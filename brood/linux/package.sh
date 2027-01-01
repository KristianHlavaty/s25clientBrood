#!/bin/bash
# Arguments: stripped install prefix, Windows manifest, output directory
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"
name=Brood-Swarm-v40-Linux-x86_64
mkdir -p "$3"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
base=$tmp/$name
mkdir "$base"
cp -r "$1" "$base/payload"
cp Play-Brood.sh "$base/payload/"
cp README.txt install.py Install-Brood.sh "$base/"
chmod +x "$base/Install-Brood.sh" "$base/payload/Play-Brood.sh"
python3 - "$base" "$2" <<'PY'
from pathlib import Path
import sys, hashlib, json
base = Path(sys.argv[1])
payload = base / "payload"
assert not (payload/"S2").exists() and not (payload/"UserData").exists()
files = {}
for path in sorted(payload.rglob("*")):
    assert not path.is_symlink()
    if path.is_file():
        with path.open("rb") as f:
            files[str(path.relative_to(payload))] = hashlib.file_digest(f, "sha256").hexdigest()
required = json.loads(Path(sys.argv[2]).read_text())["requiredGameFiles"]
(base/"manifest.json").write_text(json.dumps(dict(files=files,requiredGameFiles=required),indent=2))
PY
tar --owner=0 --group=0 -C "$tmp" -czf "$3/$name.tar.gz" "$name"
(cd "$3" && sha256sum "$name.tar.gz" > "$name.tar.gz.sha256")
