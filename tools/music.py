# SPDX-License-Identifier: GPL-3.0-only
# KDT playback and volume rules adapted from libsd. Copyright (C) 2026 shdecompilations.
"""Compile the USA 1.1 field scores into native channel events and one PCM bank per song."""
import math
import struct

from room import MAP_NAMES, ROUTE_OVERLAYS, SCHOOL_IPDS
from vab import decode_vag, sample_data, tone_rate, tone_row


def events(data):
    # libsd/smf_mid.c readtrack2. A high argument bit chains another command
    # at this time. CA/CB release the previous key without a velocity byte.
    magic, size, division, tracks = struct.unpack_from("<4sIII", data)
    if magic != b"KDT1" or division != 480 or not 1 <= tracks <= 32 or size > len(data):
        raise ValueError("unsupported KDT header")
    pos = 16 + tracks*2
    for track, length in enumerate(struct.unpack_from(f"<{tracks}H", data, 16)):
        stream = iter(data[pos:pos+length])
        pos += length
        if pos > size:
            raise ValueError("truncated KDT track")
        tick = channel = key = 0
        chained = False
        while True:
            if not chained:
                delta = 0
                while True:
                    byte = next(stream)
                    delta = delta*128 + (byte & 127)
                    if byte < 128:
                        break
                tick += delta
            cmd = next(stream)
            if cmd == 0xff:
                break
            if cmd in (0xca, 0xcb):
                chained = cmd == 0xcb
                cmd, arg = key, 0
            else:
                value = next(stream)
                chained, arg = value >= 128, value & 127
            if cmd == 0xc6:
                channel = arg
            elif cmd < 128:
                key = cmd
            yield tick, track, channel, cmd, arg


def instrument(vab, tone, pcm, halve):
    vag, = struct.unpack_from("<H", vab, tone+22)
    raw = sample_data(vab, vag)
    flags = raw[1::16]
    end = next(i for i, flag in enumerate(flags) if flag & 1)
    loop = bool(flags[end] & 2)
    repeat = 0
    if loop:
        start, = (i for i, flag in enumerate(flags[:end+1]) if flag & 4)
        repeat = start * 14  # ARM7 repeat point in 32-bit words.
    samples = decode_vag(raw, looping=loop)
    if halve:
        # High notes in Track 3 exceed the ARM7 16-bit rate field. Filter
        # pairs and halve both the playback rate and the loop offset.
        if len(samples) % 8 or repeat % 2:
            raise ValueError("unaligned half-rate instrument")
        samples = b"".join(struct.pack("<h", (a+b)//2) for a, b in struct.iter_unpack("<hh", samples))
        repeat //= 2
    offset = len(pcm)
    pcm.extend(samples)
    # These tones sustain at full level. Approximate the SPU exponential
    # attack (quarter speed above 0x6000) and release at 60 updates/s.
    adsr1, adsr2 = struct.unpack_from("<HH", vab, tone+16)
    if adsr1 & 0x80ff != 0x80ff or adsr2 & 0xffe0 not in (0xdfe0, 0x5880, 0x5fc0):
        raise ValueError("unsupported music envelope")
    attack = (7 - ((adsr1 >> 8) & 3)) * 2**(11 - ((adsr1 >> 10) & 31))
    step = min(32768, round(attack*44100/60))
    # SPU ADSR2 bit 5 selects exponential release. The opening also
    # uses linear releases, including a very slow tail on one-shot samples.
    release = 44100/60 * 2**(11 - (adsr2 & 31))
    if adsr2 & 32:
        decay, subtract = round(math.exp(-release/4096)*32768), 0
    else:
        decay, subtract = 0, max(1, min(32768, round(8*release)))
    return struct.pack("<IIHHHH", offset, len(samples), repeat, step, decay, subtract)


def score(kdt, vab, layers):
    commands = sorted(events(kdt), key=lambda event: event[:2])
    tempo, = (2*(a+1) for t, _, _, c, a in commands if c == 0xc7 and not t)

    # SdSetTickMode(1), SMF division 480. Quantize absolute positions once,
    # avoiding accumulated error from rounding the individual MIDI deltas.
    def frame(tick):
        return round((tick//4) * 256*7328*60 / (tempo*4233600))

    start, end = (frame(t) for t, _, _, c, a in commands if c == 0xe3 and a in (20, 30))
    pcm = bytearray()
    samples, held = {}, {}
    notes, bends = [], []
    control = [{0x8a: 64, 0x87: 127, 0x8b: 127, 0xc8: 64} for _ in layers]

    def rate(tone, key, bend):
        delta = 0
        if bend < 64:
            delta = (bend-64)*vab[tone+12]*2
        elif bend > 64:
            delta = (bend-63)*vab[tone+13]*2
        return tone_rate(vab, tone, key + delta/128)

    for tick, _, channel, cmd, arg in commands:
        time = frame(tick)
        cc = control[channel]
        if cmd >= 128:
            if cmd == 0xc8:
                for (ch, key), voices in held.items():
                    if ch == channel:
                        for index, tone in voices:
                            bends.append([time, index, rate(tone, key, arg)])
            elif cmd not in (0x81, 0x86, 0x87, 0x8a, 0x8b, 0x8f, 0xc6, 0xc7, 0xc9, 0xdb, 0xe2, 0xe3, 0xf6):
                raise ValueError(f"unsupported music command {cmd:#x}")
            cc[cmd] = arg
        elif not arg:
            # T2 retriggers a key on the same channel before releasing it.
            voices = held.get((channel, cmd))
            if not voices:
                raise ValueError("unmatched field score note off")
            index, _ = voices.pop(0)
            if not voices:
                del held[channel, cmd]
            notes[index][1] = max(1, time-notes[index][0])
        else:
            program = cc[0xc9]
            tone = tone_row(vab, program, cmd)
            if tone not in samples:
                samples[tone] = len(samples)
            layer = layers[channel]
            # volume_calc: the game replaces CC7 for mapped layers. DS pan
            # splits the gain, while SPU center sends full level to both sides.
            level = 127 if layer else cc[0x87]
            gain = (vab[24]*127*cc[0x8b]*level) >> 14
            gain = gain*vab[33+program*16]*vab[tone+2] >> 14
            pan = cc[0x8a] + vab[25] + vab[36+program*16] + vab[tone+3] - 192
            gain = round((gain*arg >> 7) * 40/16384 * (128-abs(pan-64))/64)
            held.setdefault((channel, cmd), []).append((len(notes), tone))
            notes.append([time, 0, rate(tone, cmd, cc[0xc8]), samples[tone], layer, gain, pan])
    if any(n[0] < start or not n[1] for n in notes) or any(b[0] < start for b in bends):
        raise ValueError("expected a loop with a silent lead-in")
    half_rate = {n[3] for n in notes if n[2] > 65535}
    half_rate.update(notes[index][3] for _, index, hz in bends if hz > 65535)
    for note in notes:
        if note[3] in half_rate:
            note[2] //= 2
    for bend in bends:
        if notes[bend[1]][3] in half_rate:
            bend[2] //= 2
    bank = b"".join(instrument(vab, tone, pcm, index in half_rate) for tone, index in samples.items())
    if held or not 0 <= start < end or len(samples) > 9 or len(pcm) > 512*1024 or len(notes)+len(bends) > 3072:
        raise ValueError("invalid or oversized field score")
    header = struct.pack("<4sI6H", b"SHMU", len(pcm), len(samples), len(notes), len(bends), start, end, 0)
    return (header + bank +
            b"".join(struct.pack("<3H4B", *row) for row in notes) +
            b"".join(struct.pack("<3H", *row) for row in bends) +
            bytes(2*((len(notes)+len(bends)) % 2)) + pcm)


def field_music(disc, body):
    assets = {}
    sequences = [name for name in disc.files if name.endswith(".KDT")]
    routes = bytearray(len(MAP_NAMES))
    for overlay, name in ROUTE_OVERLAYS:
        data = disc.read(f"VIN/{name}.BIN")
        # MAP0_S01 uses BgmCmd_UpdateTrack and selects Track9 for the wake-up.
        routes[overlay] = 9 if name == "MAP0_S01" else data[24]
    # Map_RoomBgmInit also selects the attack and post-fight scores.
    for song in sorted((set(routes) - {0}) | {30, 6}):
        index = struct.unpack_from("<H", body, 0x800a9804-0x80024b60+2*song)[0]-32
        kdt = sequences[index]
        lba, = struct.unpack_from("<I", body, 0x800a9fec-0x80024b60+12*(86+index)+8)
        if index < 0 or disc.files[kdt][0] != lba:
            raise ValueError("music file order disagrees with g_AudioData")
        base = 0x800aa604-0x80024b60+16*(index+1)
        asset = f"song{song}.dat"
        assets[asset] = score(disc.read(kdt), disc.read(kdt[:-3]+"VAB"), body[base:base+16])

    # Map_RoomIdxGet uses an 8 x 7 grid. Runtime ids also distinguish
    # alternate versions of a room, so translate through the actual IPD cell.
    masks = bytearray(80)
    for prefix, overlay, addr in (("SC", 3, 0x800dcc14), ("SU", 5, 0x800e11d0)):
        data = disc.read(f"VIN/{dict(ROUTE_OVERLAYS)[overlay]}.BIN")
        grid = addr-0x800c9578
        for room, (kind, x, z) in SCHOOL_IPDS.items():
            if kind == prefix:
                room_index = data[grid+(x+4)*7+z+2]
                masks[room], = struct.unpack_from("<H", data, grid+56+8+2*room_index)
    assets["music.dat"] = b"SHM2" + routes + masks
    return assets
