"""Transcode the original STR movie to a DSi bitmap and stereo PCM stream."""
from array import array
import ctypes
from ctypes.util import find_library
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile


def movie_data(disc, name):
    ffmpeg = shutil.which("ffmpeg")
    lz4 = find_library("lz4")
    if not ffmpeg or not lz4:
        raise ValueError("movie preparation needs FFmpeg and the LZ4 shared library")
    compress = ctypes.CDLL(lz4).LZ4_compress_default
    compress.argtypes = (ctypes.c_char_p, ctypes.c_void_p, ctypes.c_int, ctypes.c_int)
    compress.restype = ctypes.c_int
    frame_bytes = 256*192*2
    packed = ctypes.create_string_buffer(frame_bytes+frame_bytes//255+16)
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
                                           "-f", "s16le", "-"))
            rgb = Path(tmp)/"frames.dat"
            subprocess.run((*args, "-map", "0:v:0", "-filter_threads", "1",
                            "-vf", f"scale=256:192:force_original_aspect_ratio={fit},format=bgr555le",
                            "-pix_fmt", "bgr555le", "-threads", "1", "-f", "rawvideo", str(rgb)),
                           check=True)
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
                size = compress(opaque.tobytes(), packed, frame_bytes, len(packed))
                if size <= 0:
                    raise ValueError("LZ4 failed to pack a movie frame")
                data.extend(struct.pack("<I", size))
                data.extend(packed.raw[:size])
                data.extend(audio(index+lead))
    return data
