"""Convert one-shot PS1 VAB tones to PCM for native sound channels."""
from array import array
import struct
import sys


def decode_vag(data, *, looping=False):
    coefficients = ((0, 0), (60, 0), (115, -52), (98, -55), (122, -60))
    pcm = array("h")
    prev = older = 0
    for off in range(0, len(data), 16):
        param, flags = data[off:off + 2]
        shift, filter_id = param & 15, param >> 4
        if filter_id >= 5 or shift > 12:
            raise ValueError("unsupported SPU ADPCM predictor")
        a, b = coefficients[filter_id]
        for packed in data[off + 2:off + 16]:
            for nibble in (packed & 15, packed >> 4):
                sample = ((nibble ^ 8) - 8) << (12 - shift)
                sample += (prev*a + older*b + 32) >> 6
                older, prev = prev, max(-32768, min(32767, sample))
                pcm.append(prev)
        if flags & 1:
            if bool(flags & 2) != looping:
                raise ValueError("unexpected SPU sample end marker")
            if sys.byteorder == "big":
                pcm.byteswap()
            return pcm.tobytes()
    raise ValueError("unterminated VAG sample")


def tone_row(vab, program, note):
    count = vab[32 + program * 16]
    rows = 0x820 + 512 * sum(bool(vab[32 + i * 16]) for i in range(program))
    matches = [rows + 32*i for i in range(count)
               if vab[rows + 32*i + 6] <= note <= vab[rows + 32*i + 7]]
    if len(matches) != 1:
        raise ValueError("expected one VAB tone per note")
    return matches[0]


def sample_data(vab, vag):
    programs = struct.unpack_from("<H", vab, 18)[0]
    offsets = 0x820 + programs * 512
    sizes = struct.unpack_from("<256H", vab, offsets)
    start = offsets + 512 + sum(sizes[:vag]) * 8
    return vab[start:start + sizes[vag]*8]


def tone_rate(vab, tone, note):
    center, fine = vab[tone + 4:tone + 6]
    pitch = int(4096 * 2 ** ((note - center + fine / 128) / 12))
    return round(44100 * pitch / 4096)


def convert_tones(vab, notes, samples):
    unique = {}
    tones = bytearray()
    for program, note, level in notes:
        tone = tone_row(vab, program, note)
        vag = struct.unpack_from("<H", vab, tone + 22)[0]
        if vag not in unique:
            pcm = decode_vag(sample_data(vab, vag))
            unique[vag] = len(samples), len(pcm)
            samples.extend(pcm)
        rate = tone_rate(vab, tone, note)
        volume = vab[tone + 2] * vab[33 + program * 16] // 127
        volume = volume * level // 127
        tones.extend(struct.pack("<IIHBB", *unique[vag], rate, volume, vab[tone + 3]))
    return tones


def statue_sound(vab):
    # Sfx 1433 uses MAP1_S01's ambient program 0, note 50, at half volume.
    tone = tone_row(vab, 0, 50)
    vad = sample_data(vab, struct.unpack_from("<H", vab, tone+22)[0])
    starts = [i//16*28 for i in range(0, len(vad), 16) if vad[i+1] & 4]
    pcm = decode_vag(vad, looping=True)
    if len(starts) != 1 or not 0 < 2*starts[0] < len(pcm):
        raise ValueError("unexpected hand statue loop")
    volume = vab[tone+2] * vab[33] * 64 // (127*127)
    return struct.pack("<IHHBB2x", len(pcm), starts[0], tone_rate(vab, tone, 50),
                       volume, vab[tone+3]) + pcm


def append_field_loop(vab, note, level, tones, samples):
    tone = tone_row(vab, 0, note)
    raw = sample_data(vab, struct.unpack_from("<H", vab, tone+22)[0])
    pcm = decode_vag(raw, looping=True)
    starts = [i*28 for i, flags in enumerate(raw[1:len(pcm)//56*16:16]) if flags & 4]
    if len(starts) != 1 or not 0 < 2*starts[0] < len(pcm):
        raise ValueError(f"unexpected field loop at note {note}")
    volume = vab[tone+2] * vab[33] * level // (127*127)
    tones.extend(struct.pack("<IIHBB", len(samples), len(pcm), tone_rate(vab, tone, note),
                             volume, vab[tone+3]))
    samples.extend(pcm)
    return starts[0]


def field_banks(map_vab, base_vab, first_floor_vab, otherworld_vab, roof_vab, town_vab, opening_vab, cafe_vab, indoor_vab):
    # MAP1_S01 and g_Vab_InfoTable: SFX_PAIRS[1, 2] use BASE.VAB.
    samples = bytearray()
    notes = [(1, n, 127) for n in (48, 51, 52, 53, 54, 56, 59, 61)]
    tones = convert_tones(map_vab, notes + [(0, 60, 97), (0, 52, 127)], samples)
    # Event_DisplayMapMsgWithSfx starts the latch at half volume.
    # Gfx_MapMsg_Draw and its selection update use effects 1305–1307
    # at half volume, with a -10 level adjustment for move and cancel.
    tones.extend(convert_tones(base_vab, [(0, 53, 127), (0, 54, 107),
                                         (1, 54, 57), (1, 55, 57), (2, 54, 64),
                                         (0, 49, 59), (0, 50, 59), (0, 51, 64)], samples))
    # MAP1_S00 plays Sfx 1416 at the start of the placement and 1419 after it.
    tones.extend(convert_tones(first_floor_vab, [(0, 51, 127), (0, 54, 117),
                                                 (0, 55, 64), (0, 38, 64),
                                                 (1, 82, 107), (1, 83, 107)], samples))
    # Sfx 1430 is the boiler hum. Preserve the VAG repeat point for ARM7.
    boiler = append_field_loop(first_floor_vab, 56, 127, tones, samples)
    # MAP1_S00's clock entrance uses SFX pair 3, with no closing sample.
    tones.extend(convert_tones(first_floor_vab, [(0, 53, 127)], samples))
    # MAP1_S02's courtyard doors use BASE.VAB effects 1338 and 1339.
    tones.extend(convert_tones(base_vab, [(2, 50, 127), (2, 51, 127)], samples))
    # The side and east hall doors use pair 12 from the same BASE.VAB.
    tones.extend(convert_tones(base_vab, [(2, 48, 127), (2, 49, 127)], samples))
    # MAP1_S02 event 11 plays effects 1454 and 1343 at half volume.
    tones.extend(convert_tones(otherworld_vab, [(0, 39, 64)], samples))
    tones.extend(convert_tones(base_vab, [(2, 55, 64)], samples))
    # MAP1_S02's locked corridor door uses BASE.VAB effect 1344.
    tones.extend(convert_tones(base_vab, [(2, 56, 38)], samples))
    # MAP1_S03 connects the rooftop through sound pair 14.
    tones.extend(convert_tones(base_vab, [(2, 52, 127), (2, 53, 127)], samples))
    # Sfx 1461 uses MEP103 program 0, note 74, with a -30 level adjustment.
    tones.extend(convert_tones(roof_vab, [(0, 74, 49)], samples))
    # Sfx 1463 and 1462 are the valve's creak and clicks. Sfx 1465 loops.
    tones.extend(convert_tones(roof_vab, [(0, 73, 49), (0, 72, 44)], samples))
    water = append_field_loop(roof_vab, 52, 107, tones, samples)
    # MAP1_S03 key use plays BASE.VAB effect 1335 at half volume.
    tones.extend(convert_tones(base_vab, [(1, 73, 64)], samples))
    # MAP1_S02 uses sound pair 8 for the downstairs east stair door.
    tones.extend(convert_tones(otherworld_vab, [(1, 84, 87), (1, 85, 87)], samples))
    # MAP2_S00's alley gate uses SFX_PAIRS[11], effects 1396 and 1397.
    tones.extend(convert_tones(town_vab, [(1, 51, 127), (1, 52, 127)], samples))
    # MapEvent_DoorJammed plays BASE.VAB effect 1334 at half volume.
    tones.extend(convert_tones(base_vab, [(1, 72, 64)], samples))
    # Combat_HitApply plays the kick and stomp impact at 75% volume.
    tones.extend(convert_tones(base_vab, [(0, 62, 95)], samples))
    # MAP0_S00 program 0 plays Cheryl’s footsteps (note 5) and the gate (SFX 1354).
    tones.extend(convert_tones(opening_vab, [(0, 5, 67), (0, 51, 107)], samples))
    # MAP0_S00 starts Sfx 1361 at 9/16 volume after the crash, with a -20 level adjustment.
    ambience = append_field_loop(opening_vab, 61, 107*9//16, tones, samples)
    # MAP0_S00 runs 1359 alongside 1361 after the first alley gate.
    alley = append_field_loop(opening_vab, 58, 27, tones, samples)
    tones.extend(convert_tones(opening_vab, [(0, 53, 127), (0, 52, 127)], samples))
    wheel = append_field_loop(opening_vab, 57, 127, tones, samples)
    # MAP0_S01 door and two glass breaks. USA g_Vab_InfoTable 1357, 1373–1375.
    tones.extend(convert_tones(cafe_vab, [(0, note, 127) for note in (54, 56, 59, 62)], samples))
    loops = {24: boiler, 38: water, 48: ambience, 49: alley, 52: wheel}
    # MAP2_S00 func_800E9DD8 calls Sd_SfxPlay(1390, 0, 128). USA
    # g_Vab_InfoTable selects ambient program 0, note 59. In the house
    # vab_h[2] holds MAP001_2 (tone 11, VAG 7), not the outdoor bank.
    tones.extend(convert_tones(indoor_vab, [(0, 59, 64)], samples))
    # Keep the authored tone numbers stable across bank changes. Door pairs
    # straddle loads, so both halves stay in the common bank.
    groups = (
        ("common", [*range(10, 18), 22, 23, *range(25, 30), 32, 33, 34, *range(39, 46)]),
        ("keys", range(10)),
        ("medals", (18, 19)),
        ("boiler", (20, 21, 24)),
        ("slot", (30, 31)),
        ("roof", range(35, 39)),
        ("opening", range(46, 53)),
        ("cafe", range(53, 57)),
        ("locks", (57,)),
    )
    row = struct.Struct("<IIHBB")
    if sorted(i for _, ids in groups for i in ids) != list(range(len(tones) // row.size)):
        raise ValueError("field tone assignment mismatch")
    banks = {}
    for name, ids in groups:
        pcm = bytearray()
        offsets = {}
        rows = bytearray()
        for i in ids:
            offset, size, rate, volume, pan = row.unpack_from(tones, row.size * i)
            if offset not in offsets:
                offsets[offset] = len(pcm)
                pcm.extend(samples[offset:offset + size])
            rows.extend(row.pack(offsets[offset], size, rate, volume, pan))
        header = struct.pack("<4sIHH", b"SHF2", len(pcm), len(ids), 0)
        repeats = b"".join(struct.pack("<H", loops.get(i, 0)) for i in ids)
        banks[f"fx{name}.dat"] = header + bytes(ids) + repeats + rows + pcm
    return banks


def radio_bank(base):
    # USA 1.1 SD_Call, VAB table 41/42. Keep the SPU loop starts in samples.
    rows, pcm, repeats = bytearray(), bytearray(), []
    for note, level in ((51, 127 - 100), (52, 127 - 80)):
        tone = tone_row(base, 1, note)
        vag = struct.unpack_from("<H", base, tone + 22)[0]
        raw = sample_data(base, vag)
        data = decode_vag(raw, looping=True)
        starts = [i * 28 for i in range(len(data) // 56) if raw[16*i + 1] & 4]
        if len(starts) != 1:
            raise ValueError("expected one radio loop marker")
        repeats.append(starts[0])
        volume = base[tone+2] * base[33+16] * level // (127*127)
        rows.extend(struct.pack("<IIHBB", len(pcm), len(data), tone_rate(base, tone, note), volume, 64))
        pcm.extend(data)
    return struct.pack("<4sIHH", b"SHRA", len(pcm), *repeats) + rows + pcm
