"""Verify Enhanced console logs and decompress the saved campaign snapshots."""
import gzip
import json
from pathlib import Path
import re
import struct
import sys


MAPS = set("zbase1 zbase2 zdef1 zdef2 zdef3 zdef4 zwaste1 zwaste2 zwaste3 "
           "ztomb1 ztomb2 ztomb3 ztomb4 zboss".split())


def snapshots(path):
    with gzip.open(path) as f:
        magic, offset, length = struct.unpack("<4sII", f.read(12))
        if magic != b"PACK":
            raise ValueError(f"{path}: invalid PACK")
        f.seek(offset)
        for raw, pos, size in struct.iter_unpack("<56sII", f.read(length)):
            name = raw.partition(b"\0")[0].decode("ascii")
            if name != "game.ssv" and name not in {m + ".sav" for m in MAPS}:
                continue
            f.seek(pos)
            key = "zaero_game_v1" if name == "game.ssv" else "zaero_level_v1"
            payload = bytes.fromhex(json.loads(f.read(size))[key])
            if not payload:
                raise ValueError(f"{path}: empty {name}")
            if name.endswith(".sav"):
                yield name[:-4]


def check(log, saves):
    restored = set()
    current = loading = None
    for line in log.read_text(errors="replace").splitlines():
        if line.startswith("SpawnServer:"):
            current = loading = None
        if m := re.match(r"Zaero Enhanced: (\w+),", line):
            current = m[1]
        if m := re.match(r"SV_ReadLevelFile\((\w+)\)", line):
            loading = m[1]
        if line.startswith("Begin()") and current and current == loading:
            restored.add(current)
    written = set()
    for path in saves.glob("*.pak.gz"):
        written.update(snapshots(path))
    for label, found in (("saved", written), ("loaded", restored)):
        print(f"{label}: {len(MAPS & found)}/{len(MAPS)}; missing: {sorted(MAPS-found)}")
    return MAPS <= written and MAPS <= restored


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: check_campaign.py qconsole.log test_mod/save")
    sys.exit(0 if check(Path(sys.argv[1]), Path(sys.argv[2])) else 1)
