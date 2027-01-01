"""Convert the user's Zaero cinematics for Enhanced's Theora player."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory


def frame_count(path):
    """Read the CIN frame headers, including the final command 2."""
    with path.open("rb") as f:
        _, _, rate, width, channels = struct.unpack("<5I", f.read(20))
        f.seek(256 * 256, 1)
        count = 0
        while True:
            command, = struct.unpack("<I", f.read(4))
            if command == 2:
                return count
            if command not in (0, 1):
                raise ValueError(f"Unknown CIN command in {path}")
            if command == 1:
                f.seek(768, 1)
            size, = struct.unpack("<I", f.read(4))
            samples = (count + 1) * rate // 14 - count * rate // 14
            f.seek(size + samples * width * channels, 1)
            count += 1


def convert(source, dest):
    with TemporaryDirectory() as work:
        videos = [source / "video" / f"{name}.cin" for name in ("intro", "outro")]
        with (source / "pak0.pak").open("rb") as f:
            magic, offset, length = struct.unpack("<4sII", f.read(12))
            if magic != b"PACK":
                raise ValueError("Invalid Zaero pak0.pak")
            f.seek(offset)
            for raw, pos, size in struct.iter_unpack("<56sII", f.read(length)):
                name = raw.partition(b"\0")[0]
                if name in (b"video/elogo.cin", b"video/zlogo.cin"):
                    f.seek(pos)
                    path = Path(work) / Path(name.decode()).name
                    path.write_bytes(f.read(size))
                    videos.append(path)
        if len(videos) != 4:
            raise ValueError("Missing Zaero logo cinematics")
        dest.mkdir(parents=True, exist_ok=True)

        def encode(path):
            output = dest / (path.stem + ".ogv")
            expected = frame_count(path)
            result = subprocess.run([
                "ffmpeg", "-nostdin", "-v", "error", "-n", "-i", str(path),
                "-c:v", "libtheora", "-q:v", "9", "-pix_fmt", "yuv420p",
                "-c:a", "libvorbis", "-q:a", "6", "-ar", "48000", "-ac", "2",
                str(output),
            ], stderr=subprocess.PIPE, text=True)
            if result.returncode:
                raise RuntimeError(result.stderr)
            # Some FFmpeg versions report the CIN end marker as a demux
            # error. Check decoded frames before accepting their output.
            actual = int(subprocess.check_output([
                "ffprobe", "-v", "error", "-count_frames", "-select_streams", "v:0",
                "-show_entries", "stream=nb_read_frames", "-of", "csv=p=0", str(output),
            ]))
            if actual != expected:
                raise ValueError(f"{output}: {actual}/{expected} frames; {result.stderr}")
            print(f"{output}: {actual}/{expected} frames")

        with ThreadPoolExecutor(max_workers=4) as pool:
            list(pool.map(encode, videos))


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: videos.py original_zaero_directory mod/video")
    convert(Path(sys.argv[1]), Path(sys.argv[2]))
