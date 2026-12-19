"""Build places.bin from GeoNames cities15000 and Iranian cities500 (CC BY 4.0).
Download both zip files from https://download.geonames.org/export/dump/ into .pio/.
"""
from pathlib import Path
import struct
import zipfile

root = Path(__file__).resolve().parents[1]
places = {}
for dataset in ("cities15000", "cities500"):
    with zipfile.ZipFile(root / ".pio" / (dataset + ".zip")) as archive:
        with archive.open(dataset + ".txt") as rows:
            for row in rows:
                fields = row.decode("utf8").split("\t")
                if dataset == "cities500" and fields[8] != "IR":
                    continue
                name = fields[2].encode("ascii", "ignore")[:20].strip()
                if not name or fields[7] == "PPLX":
                    continue
                lat, lon = (round(float(v) * 180) for v in fields[4:6])
                places[fields[0]] = struct.pack("<hh", lat, lon) + name + b"\0"
with (root / "places.bin").open("wb") as target:
    for key in sorted(places):
        target.write(places[key])
    print(len(places), "places,", target.tell(), "bytes")
