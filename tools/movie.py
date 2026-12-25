"""Transcode the original STR movie to a DSi bitmap and stereo PCM stream."""
from array import array
import ctypes
from ctypes.util import find_library
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile


def bundled(*names):
    if hasattr(sys, "_MEIPASS"):
        for name in names:
            path = Path(sys._MEIPASS) / "bin" / name
            if path.is_file():
                return str(path)
    return None


def ffmpeg_path():
    return (os.environ.get("SH1DSI_FFMPEG")
            or bundled("ffmpeg.exe" if os.name == "nt" else "ffmpeg")
            or shutil.which("ffmpeg"))


def lz4_compressor(frame_bytes):
    try:
        from lz4.block import compress
    except ImportError:
        pass
    else:
        return lambda data: compress(data, store_size=False)

    library = (os.environ.get("SH1DSI_LZ4")
               or bundled("liblz4.dll", "lz4.dll", "liblz4.dylib", "liblz4.so.1", "liblz4.so")
               or find_library("lz4"))
    if not library:
        raise ValueError("movie preparation needs the LZ4 shared library or Python lz4")
    encode = ctypes.CDLL(library).LZ4_compress_default
    encode.argtypes = (ctypes.c_char_p, ctypes.c_void_p, ctypes.c_int, ctypes.c_int)
    encode.restype = ctypes.c_int
    packed = ctypes.create_string_buffer(frame_bytes+frame_bytes//255+16)

    def compress_frame(data):
        size = encode(data, packed, len(data), len(packed))
        if size <= 0:
            raise ValueError("LZ4 failed to pack a movie frame")
        return packed[:size]

    return compress_frame


def movie_data(disc, name):
    ffmpeg = ffmpeg_path()
    if not ffmpeg:
        raise ValueError("movie preparation needs FFmpeg")
    flags = subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0
    frame_bytes = 256*192*2
    compress = lz4_compressor(frame_bytes)
    lba, sectors = disc.movies[name]
    with tempfile.TemporaryDirectory() as tmp:
        source = Path(tmp)/"movie.str"
        disc.track.seek(lba*2352)
        raw = disc.track.read(sectors*2352)
        if len(raw) != sectors*2352:
            raise ValueError("truncated movie sectors")
        source.write_bytes(raw)
        args = (ffmpeg, "-nostdin", "-v", "error", "-f", "psxstr", "-i", str(source))
        # Keep the entire title sequence in frame, including the opening
        # text. The shorter in-game films retain their centered crop.
        fit = ("decrease:force_divisible_by=2:flags=area,pad=256:192:(ow-iw)/2:(oh-ih)/2"
               if name == "C1_20670" else "increase:force_divisible_by=2:flags=area,crop=256:192")
        try:
            pcm = subprocess.check_output((*args, "-map", "0:a:0", "-ac", "2", "-ar", "37800",
                                           "-f", "s16le", "-"), creationflags=flags)
            rgb = Path(tmp)/"frames.dat"
            subprocess.run((*args, "-map", "0:v:0", "-filter_threads", "1",
                            "-vf", f"scale=256:192:force_original_aspect_ratio={fit},format=bgr555le",
                            "-pix_fmt", "bgr555le", "-threads", "1", "-f", "rawvideo", str(rgb)),
                           check=True, creationflags=flags)
        except subprocess.CalledProcessError as error:
            raise ValueError("FFmpeg failed to decode the STR movie") from error
        frames, tail = divmod(rgb.stat().st_size, frame_bytes)
        if not frames or tail or not pcm or len(pcm) % 8:
            raise ValueError("invalid movie frame or PCM size")
        samples = array("h")
        samples.frombytes(pcm)
        # One stereo packet per 15 Hz frame. Lead the picture by half
        # the audio ring so the player can refill it with sequential reads.
        lead = 16
        block = 2 * (37800 // 15)
        channels = [samples[i::2].tobytes() for i in range(2)]
        if frames < lead or len(channels[0]) > frames*block:
            raise ValueError("unexpected movie audio duration")

        def audio(index):
            start = index*block
            return b"".join(c[start:start+block].ljust(block, b"\0") for c in channels)

        data = bytearray(struct.pack("<4sII", b"SMV3", frames, lead))
        for index in range(lead):
            data.extend(audio(index))
        with rgb.open("rb") as video:
            for index in range(frames):
                pixels = array("H", video.read(frame_bytes))
                if len(pixels)*2 != frame_bytes:
                    raise ValueError("short movie frame")
                if sys.byteorder == "big":
                    pixels.byteswap()
                opaque = array("H", (p | 0x8000 for p in pixels))
                if sys.byteorder == "big":
                    opaque.byteswap()
                packed = compress(opaque.tobytes())
                data.extend(struct.pack("<I", len(packed)))
                data.extend(packed)
                data.extend(audio(index+lead))
    return data
