"""Convert school event XA tracks to planar 16-bit PCM."""
from array import array
import struct
import sys


def stereo_xa(track, lba, sectors, file_number, channel):
    # The USA voice bank interleaves eight 37.8 kHz stereo streams.
    pcm = [array("h"), array("h")]
    history = [(0, 0), (0, 0)]
    filters = ((0, 0), (60, 0), (115, -52), (98, -55))
    for i in range(sectors):
        track.seek((lba + 8*i)*2352 + 16)
        data = track.read(8 + 18*128)
        submode = 0xe4 if i == sectors-1 else 0x64
        subheader = bytes((file_number, channel, submode, 1))
        if len(data) != 8+18*128 or data[:8] != subheader*2:
            raise ValueError("unexpected XA voice sector")
        for offset in range(8, len(data), 128):
            block = data[offset:offset+128]
            for unit in range(8):
                side = unit % 2
                old, older = history[side]
                parameter = block[4+unit]
                if parameter >> 4 >= len(filters) or (parameter & 15) > 12:
                    raise ValueError("invalid XA voice predictor")
                f0, f1 = filters[parameter >> 4]
                shift = 12 - (parameter & 15)
                for sample in range(28):
                    nibble = (block[16+sample*4+unit//2] >> (side*4)) & 15
                    value = (((nibble ^ 8)-8) << shift) + ((old*f0 + older*f1 + 32) >> 6)
                    value = max(-32768, min(32767, value))
                    pcm[side].append(value)
                    old, older = value, old
                history[side] = old, older
    if sys.byteorder != "little":
        for channel_pcm in pcm:
            channel_pcm.byteswap()
    return pcm[0].tobytes() + pcm[1].tobytes()


# USA 1.1 g_FileXaLoc entries for the first two voice banks.
XA_START = {1: 0x99bf, 2: 0xa227}


def dialogue(disc, pages, ranges, *, bank=2):
    """Pack subtitle pages and independent stereo XA cues for one timeline."""
    start = XA_START[bank]
    clips = [stereo_xa(disc.track, start+lba, sectors, file, channel)
             for lba, sectors, file, channel in ranges]
    header = struct.pack("<4sHH", b"SHDL", len(pages), len(clips))
    lengths = struct.pack(f"<{len(clips)}I", *(len(clip)//2 for clip in clips))
    return header + lengths + b"".join(pages) + b"".join(clips)


def restroom_stall_audio(disc):
    # MAP1_S02 event 15 plays USA gSDXATable[56] from XA bank 2.
    # The table's range includes padding after the EOF on sector 144.
    audio = stereo_xa(disc.track, 0xa227+3, 144, 10, 3)
    return struct.pack("<4sI", b"SHRS", len(audio)//2) + audio


def map_dialogue(disc, body, pages, commands):
    """Resolve the USA map script's SD_Call commands through gSDXATable."""
    ranges = []
    bank = None
    for command in commands:
        if command & 0xf000 != 0x1000:
            raise ValueError("expected XA voice command")
        entry = 0x800aa894-0x80024b60 + (command & 0xfff)*12
        number, sector, length = struct.unpack_from("<3I", body, entry)
        if number not in XA_START or (bank is not None and bank != number):
            raise ValueError("unsupported or mixed XA bank")
        bank = number
        file_number, channel = length >> 24, sector >> 24
        lba = sector & 0xffffff
        # The table includes padding. Stop at the selected channel's
        # EOF marker, bounded by the runtime's largest voice buffer.
        for i in range(113):
            disc.track.seek((XA_START[bank]+lba+8*i)*2352+16)
            header = disc.track.read(4)
            if header == bytes((file_number, channel, 0xe4, 1)):
                ranges.append((lba, i+1, file_number, channel))
                break
            if header != bytes((file_number, channel, 0x64, 1)):
                raise ValueError("unexpected XA voice channel")
        else:
            raise ValueError("missing XA voice end marker")
    return dialogue(disc, pages, ranges, bank=bank)
