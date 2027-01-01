"""Use the original nine Zaero HUD images for the Enhanced selection wheel."""
from pathlib import Path
import struct
import sys


def highlighted(data):
    """Outline the selected 24x24 icon in the original indexed palette."""
    if struct.unpack_from("<4H", data, 4) != (0, 0, 23, 23) or data[65:68] != b"\x01\x18\x00":
        raise ValueError("Expected a single-plane 24x24 Zaero icon")
    pixels = bytearray()
    encoded = iter(data[128:-769])
    for token in encoded:
        if token >= 192:
            pixels.extend([next(encoded)] * (token & 63))
        else:
            pixels.append(token)
    if len(pixels) != 24 * 24:
        raise ValueError("Invalid PCX run lengths")
    palette = list(struct.iter_unpack("BBB", data[-768:]))
    gold = min(range(255), key=lambda i: sum((a-b)**2 for a, b in zip(palette[i], (255, 190, 48))))
    result = bytearray(data[:128])
    for i, pixel in enumerate(pixels):
        y, x = divmod(i, 24)
        if x in (0, 23) or y in (0, 23):
            pixel = gold
        if pixel >= 192:
            result.append(193)
        result.append(pixel)
    return result + data[-769:]


def extract(pak, output):
    icons = {f"pics/{name}.pcx" for name in (
        "w_sniper", "w_a2k", "i_visor", "w_flare", "w_enuke",
        "i_plasma", "w_sonic", "w_ired", "a_flares",
    )}
    output.mkdir(parents=True, exist_ok=True)
    with pak.open("rb") as f:
        magic, offset, length = struct.unpack("<4sII", f.read(12))
        if magic != b"PACK" or offset + length > pak.stat().st_size:
            raise ValueError(f"Invalid PACK directory: {pak}")
        f.seek(offset)
        for raw, pos, size in struct.iter_unpack("<56sII", f.read(length)):
            name = raw.partition(b"\0")[0].decode("latin1")
            if name in icons:
                f.seek(pos)
                data = f.read(size)
                if len(data) != size or not data.startswith(b"\x0a"):
                    raise ValueError(f"Invalid PCX: {name}")
                (output / Path(name).name).write_bytes(data)
                if name != "pics/a_flares.pcx":
                    (output / (Path(name).stem + "_selected.pcx")).write_bytes(highlighted(data))
                icons.remove(name)
    if icons:
        raise ValueError(f"Missing Zaero images: {sorted(icons)}")


if __name__ == "__main__":
    extract(Path(sys.argv[1]), Path(sys.argv[2]))
