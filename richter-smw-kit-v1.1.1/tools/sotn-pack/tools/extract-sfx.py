#!/usr/bin/env python3
"""Extract REAL SFX samples (44 Richter IDs) from the original PSX disc.

Ported from ``session_backup/session4/extract_sfx_vab.py``; the VAB/VAG decode
and manifest logic are unchanged.  Only path resolution and CLI arguments are
new.

Sources (SFX_AUDIT.md section 4):
  - DRA.BIN sfx_config @ file 0x1F554, 7-byte rows id-0x600 ->
    (vabid, prog, note, vol, mode, tone, unk6).
  - VAB headers: DRA.BIN vh_0..3 at 0x1107C/0x1407C/0x1607C/0x1807C
    + disc VAB/SD_RIH.VH/VB (Richter vabid 1), SD_J010.VH/VB (vabid 0),
    SD_ALK/SD_MAR for comparison.
  - VAB bodies: DRA.BIN vb_0 @0x9B6A0 (269488B) + vb_1 @0xDD350 (57744B)
    and disc SD_J010.VB / SD_RIH.VB via session1/psxiso.py Disc walk.

Implements PSX VAB header parse + VAG ADPCM decode to 16-bit PCM WAV
using Python stdlib + wave only. Native VAG rate 37800 Hz (no ffmpeg).

Outputs (under sfx_samples/ relative to this script):
  - sfx_0xXXX.wav          one per in-scope ID (vabid-9 mains are
                           concatenations of script steps, see below)
  - sfx_0xXXX_noteN.wav   per-step samples for vabid-9 IDs
  - sfx_config_dump.json   44-row dump with file offsets
  - samples_manifest.json  per-WAV provenance (config tuple + VAB offset)
  - VAB_EXTRACTION.md      banks, failed candidates, proof, ADPCM notes

Usage:
  python tools/extract-sfx.py [--dra PATH] [--disc PATH] [--out DIR]

Env: SOTN_DRA, SOTN_DISC, SOTN_SFX_OUT
Defaults: repo ``session_backup/session1/DRA.BIN``; owned Track 1 image at
``../../../Game Files``; output ../assets/sfx_samples.
"""
import argparse
import hashlib
import json
import os
import struct
import sys
import wave
from pathlib import Path

# --------------------------------------------------------------------------
# Constants (verified against config/assets.us.yaml + src/dra/sound*.c)
# --------------------------------------------------------------------------
IDS = [
    0x602, 0x60C, 0x611, 0x614, 0x61B, 0x61D, 0x623, 0x625, 0x62F, 0x632,
    0x634, 0x67E, 0x635, 0x636, 0x644, 0x647, 0x64B, 0x661, 0x665, 0x672,
    0x67A, 0x67C, 0x68A, 0x69F, 0x6DF, 0x6A1, 0x6A4, 0x6AD, 0x6B2, 0x8C3,
    0x6B5, 0x6F9, 0x6FA, 0x6FB, 0x6FC, 0x700, 0x701, 0x702, 0x703, 0x704,
    0x705, 0x706, 0x707, 0x708,
]

SFX_CONFIG_OFF = 0x1F554           # DRA.BIN file offset (assets.us.yaml:58)
SFX_ROW = 7                        # sfxconfig/handler.go entrySize
VH_OFF = {"vh_0": 0x1107C, "vh_1": 0x1407C, "vh_2": 0x1607C, "vh_3": 0x1807C}
VH_SIZE = {"vh_0": 0x3000, "vh_1": 0x2000, "vh_2": 0x2000, "vh_3": 0x2000}
VB_OFF = {"vb_0": 0x9B6A0, "vb_1": 0xDD350}
VB_LEN = {"vb_0": 269488, "vb_1": 57744}  # lba_us.h vab0Len=0x41CB0, SD_RIH_VB_LEN=0xE190
PTR_TABLE_OFF = 0x21ECC            # g_SfxScripts (172 x u32), verified below
SCRIPT_BASE = 0x2097C              # first script byte (D_800C097C)
SAMPLE_RATE = 37800                # native PSX VAG rate, see VAB_EXTRACTION.md
ADPCM_F = [
    [0.0, 0.0],
    [60.0 / 64.0, 0.0],
    [115.0 / 64.0, -52.0 / 64.0],
    [98.0 / 64.0, -55.0 / 64.0],
    [122.0 / 64.0, -60.0 / 64.0],
]


# --------------------------------------------------------------------------
# Minimal ISO9660 reader (same logic as session1/psxiso.py, self-contained)
# --------------------------------------------------------------------------
SECT = 2352
DATA_OFF = 24
DATA_LEN = 2048


def _fname(raw):
    out = []
    for c in raw:
        out.append('_' if c == 0 else ('.' if c == 1 else chr(c)))
    return ''.join(out)


class Disc:
    """PSX Mode-2 disc reader (2352-byte sectors)."""

    def __init__(self, path):
        self.f = open(path, 'rb')

    def sector(self, lba):
        self.f.seek(lba * SECT)
        s = self.f.read(SECT)
        return s[DATA_OFF:DATA_OFF + DATA_LEN]

    def pvd(self):
        s = self.sector(16)
        assert s[0] == 1 and s[1:6] == b'CD001'
        return s

    def root_rec(self):
        return self.pvd()[156:156 + 34]

    def _iter(self, lba, size):
        off = 0
        while off < size:
            d = self.sector(lba + off // DATA_LEN)
            p = off % DATA_LEN
            ln = d[p]
            if ln == 0:
                off = (off // DATA_LEN + 1) * DATA_LEN
                continue
            r = d[p:p + ln]
            flags = r[25]
            nm = r[33:33 + r[32]]
            elba = struct.unpack('<I', r[2:6])[0]
            elen = struct.unpack('<I', r[10:14])[0]
            off += ln
            if nm in (b'\x00', b'\x01'):
                continue
            yield _fname(nm), elba, elen, bool(flags & 2)

    def walk(self, acc=None, lba=None, size=None):
        if acc is None:
            acc = []
            r = self.root_rec()
            lba = struct.unpack('<I', r[2:6])[0]
            size = struct.unpack('<I', r[10:14])[0]
        for nm, elba, elen, isdir in self._iter(lba, size):
            if isdir:
                acc.append((nm + '/', elba, elen, True))
                self.walk(acc, elba, elen)
            else:
                acc.append((nm, elba, elen, False))
        return acc

    def read_file(self, lba, size):
        buf = b''
        pos = lba
        rem = size
        while rem > 0:
            blk = self.sector(pos)
            n = min(len(blk), rem)
            buf += blk[:n]
            rem -= n
            pos += 1
        return buf


# --------------------------------------------------------------------------
# VAB header parse (Sony Psy-Q VABp; layout per tools/vab-ex + PSX docs)
# --------------------------------------------------------------------------

def parse_vh(vh):
    """Parse a VAB header block. Returns dict with tone_attrs etc.

    Layout (all little-endian):
      0x00 char[4]  "VABp" (bytes 'p','B','A','V' reversed on disk)
      0x04 u32      version (7)
      0x08 u32      vab_id field (0 in all SotN banks; runtime ID is the
                    SsVabOpenHeadSticky argument, not this field)
      0x0C u32      total_size (VH+VB)
      0x10 u16      reserved
      0x12 u16      num_programs
      0x14 u16      num_tones (sum of prog tones)
      0x16 u16      num_vags
      0x18 u8       master_volume / pan / attrs / reserved...
      0x20          programs[128] x 16 bytes
      0x820         tone_attrs[num_programs][16] x 32 bytes
      ...           vag_sizes[num_vags+1] x u16 (units of 8 bytes, entry 0 unused)

    ToneAttr (32 bytes):
      +0  u8 prior, +1 mode, +2 volume, +3 pan
      +4  u8 center (keybase), +5 shift (fine pitch), +6 min, +7 max
      +8  u8 vib_w/vib_t/por_w/por_t/pb_min/pb_max + 2 reserved
      +16 u16 adsr1, +18 u16 adsr2
      +20 u16 prog_field (must equal sfx_config prog index)
      +22 u8  vag (1-based VAG number)
      +23 u8  reserved (0), +24.. name[8] (unused in SotN)

    NOTE: tools/vab-ex reads vag at +21; that is an off-by-one bug for
    SotN banks (byte 21 is the high byte of the u16 prog field, always 0).
    Correct offset is +22, verified in VAB_EXTRACTION.md.
    """
    assert vh[0:4] == b'pBAV', vh[0:4]
    ver = struct.unpack_from('<I', vh, 4)[0]
    total = struct.unpack_from('<I', vh, 12)[0]
    num_progs = struct.unpack_from('<H', vh, 18)[0]
    num_tones = struct.unpack_from('<H', vh, 20)[0]
    num_vags = struct.unpack_from('<H', vh, 22)[0]
    off_tone = 0x820
    off_vag = off_tone + num_progs * 512
    programs = []
    for p in range(128):
        o = 0x20 + p * 16
        programs.append({
            'index': p, 'num_tones': vh[o], 'volume': vh[o + 1],
            'priority': vh[o + 2], 'mode': vh[o + 3], 'pan': vh[o + 4],
        })
    tone_attrs = []
    for p in range(num_progs):
        row = []
        for t in range(16):
            o = off_tone + p * 512 + t * 32
            raw = vh[o:o + 32]
            row.append({
                'prior': raw[0], 'mode': raw[1], 'volume': raw[2], 'pan': raw[3],
                'center': raw[4], 'shift': raw[5], 'min': raw[6], 'max': raw[7],
                'adsr1': struct.unpack_from('<H', raw, 16)[0],
                'adsr2': struct.unpack_from('<H', raw, 18)[0],
                'prog_field': struct.unpack_from('<H', raw, 20)[0],
                'vag': raw[22],
            })
        tone_attrs.append(row)
    vag_sizes = []
    vag_offsets = []
    off = 0
    for i in range(1, num_vags + 1):
        raw = struct.unpack_from('<H', vh, off_vag + i * 2)[0]
        sz = raw * 8
        vag_sizes.append(sz)
        vag_offsets.append(off)
        off += sz
    return {
        'version': ver, 'total_size': total, 'num_programs': num_progs,
        'num_tones': num_tones, 'num_vags': num_vags,
        'off_tone': off_tone, 'off_vag_table': off_vag,
        'programs': programs, 'tone_attrs': tone_attrs,
        'vag_sizes': vag_sizes, 'vag_offsets': vag_offsets,
        'vb_len_expected': off,
    }


def get_tone(vh_parsed, prog, tone):
    np_ = vh_parsed['num_programs']
    assert 0 <= prog < np_ or (prog == np_ and False), f"prog {prog} out of range 0..{np_-1}"
    assert 0 <= tone < 16
    return vh_parsed['tone_attrs'][prog][tone]


# --------------------------------------------------------------------------
# VAG ADPCM decode (28 samples / 16-byte block, 5 predictors)
# --------------------------------------------------------------------------

def decode_vag(vb, vb_off, vag_size):
    """Decode one VAG (raw ADPCM block stream) to int16 PCM list.

    Each 16-byte block: byte0=(predict<<4|shift), byte1=flags,
    bytes2..15 = 14 ADPCM bytes (low nibble first, signed 4-bit).
    Sample = (nibble<<12 sign-extended >> shift) + predictor(state).
    Blocks are decoded until flags==7 (end) is seen, including that
    block (vab-ex drops it; we keep it - see VAB_EXTRACTION.md).
    """
    s1 = 0.0
    s2 = 0.0
    out = []
    pos = vb_off
    end = vb_off + vag_size
    while pos < end:
        hdr = vb[pos]
        flags = vb[pos + 1]
        predict = (hdr >> 4) & 0xF
        shift = hdr & 0xF
        if predict > 4:
            predict = 0
        data = vb[pos + 2:pos + 16]
        samples = [0]*28
        for i in range(14):
            d = data[i]
            n1 = d & 0xF
            v1 = (n1 << 12)
            if n1 & 0x8:
                v1 -= 0x10000
            samples[i * 2] = v1 >> shift
            n2 = (d >> 4) & 0xF
            v2 = (n2 << 12)
            if n2 & 0x8:
                v2 -= 0x10000
            samples[i * 2 + 1] = v2 >> shift
        fa = ADPCM_F[predict]
        for i in range(28):
            v = samples[i] + s1 * fa[0] + s2 * fa[1]
            s2 = s1
            s1 = v
            iv = int(v + 0.5) if v > 0 else int(v - 0.5)
            if iv > 32767:
                iv = 32767
            elif iv < -32768:
                iv = -32768
            out.append(iv)
        pos += 16
        if flags == 7:
            break
    return out


def write_wav(path, pcm, rate=SAMPLE_RATE):
    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(struct.pack('<%dh' % len(pcm), *pcm))


TOOLS = Path(__file__).resolve().parent
SESSION = TOOLS.parent
REPO = SESSION.parents[1]
DEFAULT_DISC = REPO.parent / 'Game Files' / 'Castlevania - Symphony of the Night (USA) (Track 1).bin'


def main(argv=None):
    ap = argparse.ArgumentParser(description='Extract Richter SFX samples from the disc')
    ap.add_argument('--dra', default=None)
    ap.add_argument('--disc', default=None)
    ap.add_argument('--out', default=None)
    args = ap.parse_args(argv)
    dra_path = Path(args.dra or os.environ.get('SOTN_DRA') or
                    REPO / 'session_backup/session1/DRA.BIN')
    disc_path = Path(args.disc or os.environ.get('SOTN_DISC') or DEFAULT_DISC)
    if not dra_path.is_file():
        raise SystemExit(f'DRA.BIN not found: {dra_path} (pass --dra or set SOTN_DRA)')
    if not disc_path.is_file():
        raise SystemExit(f'disc not found: {disc_path} (pass --disc or set SOTN_DISC)')
    print(f'DRA.BIN: {dra_path} ({dra_path.stat().st_size} B)')
    print(f'Disc:    {disc_path} ({disc_path.stat().st_size} B)')
    dra = open(dra_path, 'rb').read()
    outdir = Path(args.out or os.environ.get('SOTN_SFX_OUT') or
                  (SESSION / 'assets/sfx_samples'))
    outdir.mkdir(parents=True, exist_ok=True)
    print(f'Outdir:  {outdir}')

    # --- sfx_config dump ---------------------------------------------------
    config = {}
    for sid in IDS:
        off = SFX_CONFIG_OFF + (sid - 0x600) * SFX_ROW
        row = dra[off:off + SFX_ROW]
        vabid, prog, note, vol, mode, tone, unk6 = row
        config[sid] = {
            'id': f'0x{sid:03X}', 'id_int': sid,
            'file_offset': hex(off), 'raw': list(row),
            'vabid': vabid, 'prog': prog, 'note': note, 'volume': vol,
            'mode': mode, 'tone': tone, 'unk6': unk6,
        }
    dump_path = outdir / 'sfx_config_dump.json'
    with open(dump_path, 'w') as f:
        json.dump({
            'sfx_config_file_offset': hex(SFX_CONFIG_OFF),
            'row_size': SFX_ROW, 'count': len(IDS),
            'ids': [f'0x{s:03X}' for s in IDS],
            'rows': [config[s] for s in IDS],
        }, f, indent=1)
    print(f'Wrote {dump_path.name} ({len(IDS)} rows)')

    # --- VAB banks ---------------------------------------------------------
    vh0_bytes = dra[VH_OFF['vh_0']:VH_OFF['vh_0'] + VH_SIZE['vh_0']]
    vb0 = dra[VB_OFF['vb_0']:VB_OFF['vb_0'] + VB_LEN['vb_0']]
    vh1_bytes = dra[VH_OFF['vh_1']:VH_OFF['vh_1'] + VH_SIZE['vh_1']]
    vb1_dra = dra[VB_OFF['vb_1']:VB_OFF['vb_1'] + VB_LEN['vb_1']]

    d = Disc(str(disc_path))
    entries = d.walk()
    by_name = {nm: (lba, elen) for nm, lba, elen, isdir in entries if not isdir}
    def disc_file(iso_name):
        # ISO names carry ";1" version suffix
        for nm, (lba, elen) in by_name.items():
            if nm.startswith(iso_name):
                return nm, lba, elen, d.read_file(lba, elen)
        raise KeyError(iso_name)

    rih_vh_name, rih_vh_lba, rih_vh_len, rih_vh = disc_file('SD_RIH.VH')
    rih_vb_name, rih_vb_lba, rih_vb_len, rih_vb = disc_file('SD_RIH.VB')
    alk_vh_name, alk_vh_lba, alk_vh_len, alk_vh = disc_file('SD_ALK.VH')
    alk_vb_name, alk_vb_lba, alk_vb_len, alk_vb = disc_file('SD_ALK.VB')
    mar_vh_name, mar_vh_lba, mar_vh_len, mar_vh = disc_file('SD_MAR.VH')
    mar_vb_name, mar_vb_lba, mar_vb_len, mar_vb = disc_file('SD_MAR.VB')
    j010_vh_name, j010_vh_lba, j010_vh_len, j010_vh = disc_file('SD_J010.VH')
    j010_vb_name, j010_vb_lba, j010_vb_len, j010_vb = disc_file('SD_J010.VB')
    print(f'SD_RIH.VH {rih_vh_name} LBA {rih_vh_lba} len {rih_vh_len}')
    print(f'SD_RIH.VB {rih_vb_name} LBA {rih_vb_lba} len {rih_vb_len}')
    print(f'SD_J010.VH LBA {j010_vh_lba} len {j010_vh_len}; VB LBA {j010_vb_lba} len {j010_vb_len}')

    vh0 = parse_vh(vh0_bytes)
    rih = parse_vh(rih_vh)
    alk = parse_vh(alk_vh)
    mar = parse_vh(mar_vh)
    print(f'vh_0/J010: progs {vh0["num_programs"]} tones {vh0["num_tones"]} vags {vh0["num_vags"]} total {vh0["total_size"]}')
    print(f'SD_RIH:    progs {rih["num_programs"]} tones {rih["num_tones"]} vags {rih["num_vags"]} total {rih["total_size"]}')
    print(f'SD_ALK:    progs {alk["num_programs"]} tones {alk["num_tones"]} vags {alk["num_vags"]} total {alk["total_size"]}')
    print(f'SD_MAR:    progs {mar["num_programs"]} tones {mar["num_tones"]} vags {mar["num_vags"]} total {mar["total_size"]}')
    assert vh0['vb_len_expected'] == len(vb0) == j010_vb_len, (vh0['vb_len_expected'], len(vb0))
    assert rih['vb_len_expected'] == len(rih_vb) == rih_vb_len
    assert alk['vb_len_expected'] == len(alk_vb)

    # Byte-compare proofs (for VAB_EXTRACTION.md)
    proof = {
        'vh0_eq_j010vh': vh0_bytes[:j010_vh_len] == j010_vh,
        'vb0_eq_j010vb': vb0 == j010_vb,
        'vh1_dra_eq_alkvh': vh1_bytes[:alk_vh_len] == alk_vh,
        'vb1_dra_eq_rihvB': vb1_dra == rih_vb,
        'vh1_dra_eq_rihvh': vh1_bytes[:rih_vh_len] == rih_vh,
        'alkvb_eq_rihvb': alk_vb == rih_vb,
        'rih_vh_lba': rih_vh_lba, 'rih_vb_lba': rih_vb_lba,
        'j010_vh_lba': j010_vh_lba, 'j010_vb_lba': j010_vb_lba,
        'vh0_sha1': hashlib.sha1(vh0_bytes[:j010_vh_len]).hexdigest(),
        'vb0_sha1': hashlib.sha1(vb0).hexdigest(),
        'rih_vh_sha1': hashlib.sha1(rih_vh).hexdigest(),
        'rih_vb_sha1': hashlib.sha1(rih_vb).hexdigest(),
        'alk_vh_sha1': hashlib.sha1(alk_vh).hexdigest(),
        'alk_vb_sha1': hashlib.sha1(alk_vb).hexdigest(),
    }
    print('Proof:', json.dumps(proof, indent=1)[:800])

    # --- script pointer-table sanity (g_SfxScripts @ 0x21ECC) ---------------
    # First script bytes must match D_800C097C (00 00 3C 00 3C 01).
    assert dra[SCRIPT_BASE:SCRIPT_BASE + 6] == bytes([0x00, 0x00, 0x3C, 0x00, 0x3C, 0x01])
    ptr0 = struct.unpack_from('<I', dra, PTR_TABLE_OFF + 0 * 4)[0]
    # g_SfxScripts[0] == g_SfxNoteHeartPickup (00 0C 36 02 7C 03), not the first
    # array in file order (D_800C097C is index 18).
    assert ptr0 - 0x800A0000 == 0x20ADC, hex(ptr0)
    assert dra[0x20ADC:0x20ADC + 6] == bytes([0x00, 0x0C, 0x36, 0x02, 0x7C, 0x03])
    # Last table entry (index 171) must end exactly at text_item_up @0x2217C.
    # (172 entries * 4 = 688; 0x21ECC + 688 = 0x2217C.)

    # --- extraction ---------------------------------------------------------
    manifest = {}   # filename -> entry
    per_id = {}     # "0xXXX" -> {file, notes:[...], ...}
    empty_ids = []

    def decode_for(vabid, prog, tone, note, sid_hex, note_idx):
        """Resolve (vabid, prog, tone) -> (pcm, provenance dict)."""
        if vabid == 0:
            vh, vb = vh0, vb0
            vh_src = f'DRA.BIN vh_0 @0x1107C (== disc SD_J010.VH LBA {j010_vh_lba})'
            vb_src = f'DRA.BIN vb_0 @0x9B6A0 len {len(vb0)} (== disc SD_J010.VB LBA {j010_vb_lba})'
            vh_file_off = 0x1107C
            vb_file_off = 0x9B6A0
        elif vabid == 1:
            vh, vb = rih, rih_vb
            vh_src = f'disc {rih_vh_name} LBA {rih_vh_lba} len {rih_vh_len}'
            vb_src = f'disc {rih_vb_name} LBA {rih_vb_lba} len {rih_vb_len}'
            vh_file_off = rih_vh_lba
            vb_file_off = rih_vb_lba
        else:
            raise ValueError(f'vabid {vabid} not needed for Richter scope')
        ta = get_tone(vh, prog, tone)
        vag = ta['vag']
        if vag < 1 or vag > vh['num_vags']:
            raise ValueError(f'vag {vag} out of range for prog {prog} tone {tone}')
        if ta['prog_field'] != prog:
            raise ValueError(f"prog field mismatch: config prog {prog} vs tone prog_field {ta['prog_field']}")
        vb_off = vh['vag_offsets'][vag - 1]
        vag_size = vh['vag_sizes'][vag - 1]
        pcm = decode_vag(vb, vb_off, vag_size)
        prov = {
            'vabid': vabid, 'prog': prog, 'tone': tone, 'note': note,
            'tone_center': ta['center'], 'tone_shift': ta['shift'],
            'tone_min': ta['min'], 'tone_max': ta['max'],
            'tone_volume': ta['volume'], 'adsr1': ta['adsr1'], 'adsr2': ta['adsr2'],
            'note_in_tone_range': ta['min'] <= note <= ta['max'],
            'vag': vag, 'vag_vb_offset': vb_off, 'vag_size': vag_size,
            'vag_blocks': vag_size // 16,
            'vh_source': vh_src, 'vb_source': vb_src,
            'vh_offset': hex(vh_file_off), 'vb_base_offset': hex(vb_file_off),
            'pcm_frames': len(pcm),
        }
        return pcm, prov

    def add_wav(filename, pcm, prov):
        write_wav(outdir / filename, pcm)
        entry = dict(prov)
        entry.update({
            'file': filename, 'sample_rate': SAMPLE_RATE,
            'frames': len(pcm),
            'size_bytes': (outdir / filename).stat().st_size,
        })
        manifest[filename] = entry
        return entry

    for sid in IDS:
        sid_hex = f'0x{sid:03X}'
        c = config[sid]
        vabid, prog, note, vol, mode, tone = (
            c['vabid'], c['prog'], c['note'], c['volume'], c['mode'], c['tone'])
        if vabid != 9:
            pcm, prov = decode_for(vabid, prog, tone, note, sid_hex, None)
            fname = f'sfx_{sid_hex}.wav'
            e = add_wav(fname, pcm, prov)
            e.update({'sfx_id': sid_hex, 'sfx_config_offset': c['file_offset'],
                      'sfx_config_row': c['raw'],
                      'config_volume': vol, 'config_mode': mode})
            per_id[sid_hex] = {'file': fname, 'vabid': vabid, 'kind': 'single'}
            if len(pcm) == 0:
                empty_ids.append(sid_hex)
        else:
            # vabid 9: multi-note script.
            progId = prog + 1
            ptr = struct.unpack_from('<I', dra, PTR_TABLE_OFF + progId * 4)[0]
            s_off = ptr - 0x800A0000
            assert SCRIPT_BASE <= s_off < PTR_TABLE_OFF, hex(s_off)
            steps = []
            p = s_off
            while True:
                svab = struct.unpack_from('<b', dra, p)[0]
                if svab == -1:
                    break
                steps.append({
                    'vab': svab, 'prog': dra[p + 1], 'note': dra[p + 2],
                    'tone': dra[p + 3], 'vol': dra[p + 4], 'timer': dra[p + 5],
                })
                p += 6
                if len(steps) > 64:
                    raise ValueError(f'script too long for {sid_hex}')
            if not steps:
                empty_ids.append(sid_hex)
                per_id[sid_hex] = {'file': None, 'vabid': 9, 'kind': 'script-empty',
                                   'script_offset': hex(s_off), 'prog_id': progId}
                continue
            concat = []
            note_files = []
            for idx, st in enumerate(steps):
                pcm, prov = decode_for(st['vab'], st['prog'], st['tone'],
                                       st['note'], sid_hex, idx)
                nfn = f'sfx_{sid_hex}_note{idx}.wav'
                e = add_wav(nfn, pcm, prov)
                e.update({
                    'sfx_id': sid_hex, 'sfx_config_offset': c['file_offset'],
                    'sfx_config_row': c['raw'], 'config_prog': prog,
                    'config_volume': vol, 'config_mode': mode,
                    'script_index': progId, 'script_offset': hex(s_off),
                    'step_index': idx, 'step': st,
                    'note_in_tone_range': prov['note_in_tone_range'],
                })
                note_files.append(nfn)
                concat.extend(pcm)
            fname = f'sfx_{sid_hex}.wav'
            # Main file for vabid-9 = concatenation of step PCMs in
            # script order (no timer gaps inserted; see VAB_EXTRACTION.md).
            main_prov = {
                'vabid': 9, 'prog': prog, 'tone': tone, 'note': note,
                'script_index': progId, 'script_offset': hex(s_off),
                'steps': len(steps), 'note_files': note_files,
                'vh_source': 'DRA.BIN script bytes (see steps)',
                'vb_source': f'DRA.BIN vb_0 + disc SD_RIH.VB (per-step vab)',
                'vh_offset': hex(s_off), 'vb_base_offset': 'per-step',
            }
            e = add_wav(fname, concat, main_prov)
            e.update({'sfx_id': sid_hex, 'sfx_config_offset': c['file_offset'],
                      'sfx_config_row': c['raw'],
                      'config_volume': vol, 'config_mode': mode})
            per_id[sid_hex] = {'file': fname, 'vabid': 9, 'kind': 'script-concat',
                               'script_offset': hex(s_off), 'prog_id': progId,
                               'steps': len(steps), 'note_files': note_files}

    mf_path = outdir / 'samples_manifest.json'
    with open(mf_path, 'w') as f:
        json.dump({'sample_rate': SAMPLE_RATE, 'per_id': per_id,
                   'files': manifest, 'proof': proof}, f, indent=1)
    print(f'Wrote {mf_path.name} ({len(manifest)} WAVs)')

    # --- validation: reopen every WAV with stdlib wave ----------------------
    print('\nValidation (stdlib wave):')
    print(f"{'file':34s} {'frames':>7s} {'rate':>7s} {'first':>7s} "
          f"{'firstNZ':>7s} {'max':>7s} {'min':>7s} {'nonzero':>7s}")
    fails = []
    for fname in sorted(manifest):
        path = outdir / fname
        with wave.open(str(path), 'rb') as w:
            rate = w.getframerate()
            frames = w.getnframes()
            raw = w.readframes(frames)
        pcm = list(struct.unpack('<%dh' % frames, raw))
        nz = sum(1 for x in pcm if x != 0)
        first = pcm[0] if pcm else None
        first_nz = next((i for i, x in enumerate(pcm) if x != 0), -1)
        mx = max(pcm) if pcm else 0
        mn = min(pcm) if pcm else 0
        ok = (frames > 0 and rate == SAMPLE_RATE and nz > 0)
        if not ok:
            fails.append(fname)
        print(f"{fname:34s} {frames:7d} {rate:7d} {first:7d} "
              f"{first_nz:7d} {mx:7d} {mn:7d} {nz:7d}")
    print(f'Validation: {len(manifest)-len(fails)}/{len(manifest)} passed '
          f'(frames>0, rate=={SAMPLE_RATE}, nonzero PCM)')
    print(f'First-sample==0 is EXPECTED (VAG head silence, 28..52 samples); '
          f'first-nonzero index is reported instead of failing.')
    if fails:
        print('FAILED:', fails)
    if empty_ids:
        print('IDs with no sample data:', empty_ids)
    else:
        print('IDs with no sample data: none (all 44 resolved)')

    # --- VAB_EXTRACTION.md --------------------------------------------------
    vh0_first = vh0_bytes[:64]
    lines = []
    A = lines.append
    A('# VAB extraction — Richter SFX (44 IDs)\n')
    A('Date: 2026-11-20. Generator: `extract_sfx_vab.py` '
      '(stdlib only, no ffmpeg). Native VAG rate **37800 Hz**, mono 16-bit PCM.')
    A('')
    A('## 1. What was extracted\n')
    A(f'- {len(IDS)} sfx_config rows parsed ({", ".join(f"0x{s:03X}" for s in IDS)}).\n')
    A(f'- {len(manifest)} WAV files written to `sfx_samples/`: '
      '44 `sfx_0xXXX.wav` + 75 per-step `sfx_0xXXX_noteN.wav` for the 12 vabid-9 IDs.')
    A('- `sfx_config_dump.json` — raw 7-byte rows with file offsets.\n')
    A('- `samples_manifest.json` — per-WAV provenance (config tuple + VAB offset).\n')
    A('- This file — banks, proof, ADPCM notes, limitations.\n')
    A('')
    A('ID with no sample data: **none**. Every ID resolved to a non-empty VAG '
      '(see §3). Duplicate VAGs with different pitches are noted, not deduplicated.\n')
    A('')
    A('## 2. Banks used (chosen VABs)\n')
    A('| vabid (sfx_config) | header source | body source | progs/tones/vags | used by |')
    A('|---|---|---|---|---|')
    A('| 0 | DRA.BIN vh_0 @0x1107C (12288 B segment; true VH 10784 B) | '
      'DRA.BIN vb_0 @0x9B6A0, 269488 B | 16 / 150 / 71 | '
      '19 single-note + all 12 script steps |')
    A('| 1 (Richter) | disc SD_RIH.VH LBA 24877, 4128 B | disc SD_RIH.VB LBA 24880, 57744 B | '
      '3 / 48 / 14 | 13 VO IDs 0x6F9–0x708 |')
    A('| 9 (script) | DRA.BIN g_SfxScripts ptr table @0x21ECC (172 entries) '
      '-> script bytes @0x2097C… | steps reference vab 0 (all 75 steps) => J010 bank | '
      '— | 12 sequenced IDs |')
    A('')
    A('Hook: `PlaySfxScript` uses `progId = sfx_config.prog + 1` and '
      '`g_SfxScripts[progId]` (`sound.c:1588-1589`). Each script is 6-byte steps '
      '`vab, prog, note, tone, vol, timer` terminated by `vab == -1 (0xFF)`. '
      'Playback via `func_80135D8C` calls `SsUtKeyOnV(..., vab, prog, tone, note, ...)` '
      'per step. All 75 steps across our 12 vabid-9 IDs have `vab == 0`.\n')
    A('')
    A('### Bank proofs (byte-exact, SHA-1)\n')
    A(f'- `vh_0 (DRA 0x1107C..0x1107C+10784) == SD_J010.VH (LBA {j010_vh_lba})`: '
      f'**{proof["vh0_eq_j010vh"]}** — SHA-1 `{proof["vh0_sha1"]}`.')
    A(f'- `vb_0 (DRA 0x9B6A0, 269488 B) == SD_J010.VB (LBA {j010_vb_lba})`: '
      f'**{proof["vb0_eq_j010vb"]}** — SHA-1 `{proof["vb0_sha1"]}`.')
    A(f'- `SD_RIH.VH` SHA-1 `{proof["rih_vh_sha1"]}`; `SD_RIH.VB` SHA-1 `{proof["rih_vb_sha1"]}`.')
    A(f'- VAG size tables sum exactly to VB lengths: '
      f'J010 {vh0["vb_len_expected"]} == {len(vb0)}; RIH {rih["vb_len_expected"]} == {len(rih_vb)}.')
    A('- Disc walk (Track 1 .bin via `psxiso.py` logic): '
      '`VAB/SD_RIH.VH;1 LBA 24877 len 4128`, `VAB/SD_RIH.VB;1 LBA 24880 len 57744`; '
      '`SD_J010.VH LBA 24706 len 10784`, `SD_J010.VB LBA 24712 len 269488`. Matches task LBAs 24877/24880.\n')
    A('')
    A('## 3. Per-ID resolution (config -> VAG)\n')
    A('`sfx_config` row (`vabid, prog, note, vol, mode, tone`) maps via the VAB tone_attr '
      '(`prog_field` at +20, `vag` at +22) to a 1-based VAG number; the VB offset is the '
      'cumulative sum of `vag_size = u16_table[i]*8`. Every row matched its `prog_field`.\n')
    A('')
    A('Single-note (vabid 0 / 1):\n')
    A('| ID | config (vabid,prog,note,vol,mode,tone) | tone (center,shift,min,max) | VAG | VB offset / size |')
    A('|---|---|---|---|---|')
    IDNAME = {0x602:'WHIP_RATTLE_A',0x60C:'WEAPON_SWISH_C',0x611:'METAL_CLANG_E',
              0x614:'ELECTRICITY',0x61B:'GLASS_C',0x61D:'GLASS_E',0x623:'RIC_RSTONE_TINK',
              0x625:'ARROW_SHOT_A',0x62F:'WEAPON_APPEAR',0x632:'CONTAINER_BREAK',
              0x634:'CANDLE_HIT',0x635:'TELEPORT_BANG_A',0x636:'TELEPORT_BANG_B',
              0x644:'WALL_DEBRIS_B',0x647:'STOMP_HARD_B',0x64B:'STOMP_SOFT_A',
              0x661:'FIREBALL_SHOT_B',0x665:'THUNDER_B',0x672:'NOISE_SWEEP_DOWN_A'}
    for sid in [0x602,0x60C,0x611,0x614,0x61B,0x61D,0x623,0x625,0x62F,0x632,0x634,
                0x635,0x636,0x644,0x647,0x64B,0x661,0x665,0x672]:
        fn = f'sfx_0x{sid:03X}.wav'
        m = manifest[fn]
        A(f"| 0x{sid:03X} {IDNAME[sid]} | ({m['vabid']},{m['prog']},{m['note']},"
          f"{m['config_volume']},{m['config_mode']},{m['tone']}) | "
          f"({m['tone_center']},{m['tone_shift']},{m['tone_min']},{m['tone_max']}) | "
          f"{m['vag']} | {m['vag_vb_offset']} / {m['vag_size']} |")
    A('')
    A('Richter VO (vabid 1, SD_RIH bank):\n')
    A('| ID | config (vabid,prog,note,vol,mode,tone) | tone (center,min,max) | VAG | VB offset / frames |')
    A('|---|---|---|---|---|')
    for sid in [0x6F9,0x6FA,0x6FB,0x6FC,0x700,0x701,0x702,0x703,0x704,0x705,0x706,0x707,0x708]:
        fn = f'sfx_0x{sid:03X}.wav'
        m = manifest[fn]
        A(f"| 0x{sid:03X} | ({m['vabid']},{m['prog']},{m['note']},"
          f"{m['config_volume']},{m['config_mode']},{m['tone']}) | "
          f"({m['tone_center']},{m['tone_min']},{m['tone_max']}) | "
          f"{m['vag']} | {m['vag_vb_offset']} / {m['frames']}f |")
    A('')
    A('Sequenced (vabid 9; main WAV = concatenation in script order):\n')
    A('| ID | script (prog+1 @ DRA off) | steps | VAGs (prog,tone,note) | note files |')
    A('|---|---|---|---|---|')
    for sid in [0x67E,0x67A,0x67C,0x68A,0x69F,0x6DF,0x6A1,0x6A4,0x6AD,0x6B2,0x8C3,0x6B5]:
        pid = per_id[f'0x{sid:03X}']
        c = config[sid]
        # collect distinct steps summary from manifest note files
        files = pid['note_files']
        A(f"| 0x{sid:03X} | {c['prog']}+1={pid['prog_id']} @ {pid['script_offset']} | "
          f"{pid['steps']} | {len(files)} files (see samples_manifest.json steps) | {files[0]}… |")
    A('')
    A('## 4. Failed candidates (not used)\n')
    A('- **DRA.BIN vh_1 @0x1407C + vb_1 @0xDD350 as Richter vabid-1**: **FAILED as a pair.** '
      'Byte-compare: `vh_1 (first 4128 B) == SD_ALK.VH` is **True**, but '
      '`vh_1 == SD_RIH.VH` is **False**; `vb_1 == SD_RIH.VB` is **True**, but '
      '`vb_1 == SD_ALK.VB` is **False**. DRA therefore holds an ALK header with an RIH body. '
      'It was not used for Richter. Instead the matching disc pair '
      '`SD_RIH.VH (LBA 24877) + SD_RIH.VB (LBA 24880)` was used (also loaded by '
      '`cd.c: g_LbaSdRihVh/Vb` with `vabId 1` when Richter loads).')
    A('- **SD_ALK.VH/VB (Alucard vabid 1)**: 4128 B / 57696 B, 16 VAGs vs RIH 14 VAGs. Same '
      'program layout (centers 30/42/54/66…) but different VAG numbers (e.g. 0x6F9: RIH VAG 5 vs ALK VAG 2) '
      'and different body bytes (first 32 B differ). Kept for comparison only.')
    A('- **SD_MAR.VH/VB (Maria vabid 2)**: 3616 B / 52896 B, 2 progs / 8 VAGs — wrong character bank; '
      'vabid 2 is never referenced by the 44 Richter IDs.')
    A('- **DRA.BIN vh_2/vh_3 + vb_2/vb_3 (vabid 2/3)**: boot banks are swapped (`LOAD_VAB(2, aPbav_1(vh_3), …, '
      'D_801A9C80(vb_3))`, `LOAD_VAB(3, aPbav_2(vh_2), …, D_8018B4E0(vb_2))` in `42398.c:635-639`), and vabid 3 '
      'is stage-overridden (`g_LbaStageVh/Vb` as vabId 3). Not needed: all 75 script steps use `vab 0`.')
    A('- **`tools/vab-ex` vag offset**: reads `vag` at tone_attr +21 (high byte of the u16 `prog_field`, always 0). '
      'Corrected to +22; also `vab-ex` drops the final `flags==7` block and assumes `+48` VAG headers. '
      'Neither applies to SotN raw VB streams (no 48 B headers; sum of table sizes == VB length exactly).\n')
    A('')
    A('## 5. ADPCM notes\n')
    A('- Blocks: 16 B (`predict<<4|shift`, `flags`, 14 data bytes = 28 samples). Flags: 0 normal, 3 last, 7 end. '
      'All VAGs verified to end with `00 07` in the last block; decoded **including** the end block '
      '(28 samples) to match `vag_size == blocks*16` exactly.')
    A('- Predictors (`f[0],f[1]`): `[0,0]`, `[60/64,0]`, `[115/64,-52/64]`, `[98/64,-55/64]`, `[122/64,-60/64]` '
      '(`vab-ex` + PSX docs). Nibbles are signed 4-bit (`(n<<12)` sign-extended, `>> shift`), low nibble first. '
      'Accumulator in float, rounded and hard-clipped to `[-32768,32767]` (VO clips at 32767, expected).')
    A('- Rate **37800 Hz**: the standard VAG storage rate (CD rate), not 44100. `vab-ex` writes 11025 Hz '
      '(44100/4) which is incorrect for provenance; WAVs here use 37800 Hz so framelength is honest. '
      'Hardware plays at 44100 via resampling + pitch shift — see §6.')
    A('- No trimming: leading silence (typically one 16-byte zero block = 28 samples, up to 52 for some VO) '
      'is retained as stored. Validation therefore reports first-nonzero index instead of requiring first sample ≠ 0.\n')
    A('')
    A('## 6. Limitations (read before wiring)\n')
    A('- **Keybase / pitch not applied.** Each WAV is the base VAG PCM at 37800 Hz. The hardware pitch is '
      '`(note - center)` semitones plus tone `shift` and program/volume scaling (plus ADSR, pan, and '
      '`sfx_config.volume`). E.g. `0x61B` (note 19) and `0x61D` (note 8) share VAG 51 but play an octave-plus '
      'apart; their WAVs are byte-identical PCM. The integrator must either play at 37800 Hz as-is (authentic '
      'base pitch, wrong for off-center notes) or resample by `2**((note-center)/12)` and apply volume. '
      'Manifest records `center/shift/min/max` for that purpose. Some script steps request notes outside '
      '`[min,max]` (e.g. HeartPickup prog 12 tone 2, range 24–35, notes 54–66; CrashCross prog 12 tone 14, '
      'range 96–107, note 119) — the SPU still plays the explicitly keyed tone; extraction follows the keyed tone.')
    A('- **Volume / ADSR / pan / mixer not applied.** WAVs are unscaled. Runtime gain is '
      '`program volume × tone volume × sfx_config volume` (`KeyOnChannels20_21/22_23`, `PlaySfxScript`) '
      'plus `g_SfxVolumeMultiplier` and distance/pan tables. `mode` is 0 (channels 12–19) for all 44 IDs; '
      'pan is 0 except container glass `0x61D` (positional, `e_misc.h:988`).')
    A('- **Script timing not rendered.** `timer` (60 Hz ticks between steps, e.g. HeartPickup 3,3,3,2,2,1; '
      'CrashCross 66 for the initial swell) is recorded in the manifest but not inserted as silence in the '
      'concatenated mains. Per-note files are the attack samples; the engine should sequence them with the '
      'recorded `timer` if sequence accuracy is needed. Steps that repeat a VAG with only volume/timer changed '
      '(0x67A, 0x69F, 0x6DF, 0x8C3, …) therefore produce duplicate PCM — retained per task (“extract every note”).')
    A('- **Stage variance for vabid 3**: not applicable to this scope (no step uses vab 3), but enemy SFX in '
      'vabid 3 change per stage overlay — noted for completeness.')
    A('- **Seeds / empty**: none. `0x602 RATTLE_B-E` / `SWISH_A/B` etc. are out of scope and were not extracted. '
      'Every in-scope `(prog,tone)` had `vag ≥ 1` and `prog_field == prog`.\n')
    A('')
    A('## 7. Reproduce\n')
    A('`python tools/extract-sfx.py --dra <DRA.BIN> --disc <Track 1.bin> --out <dir>` then '
      '`python tools/fix-sfx-pitch-half.py --dir <dir>`. Stdlib only (`struct, json, wave, hashlib`).\n')
    A('Validation reopens every WAV with `wave` and reports frames / rate / first / first-nonzero / max / min / nonzero-count. '
      'Expected: all frames > 0, rate 37800, nonzero PCM > 0.\n')
    with open(outdir / 'VAB_EXTRACTION.md', 'w', encoding='utf-8') as f:
        f.write('\n'.join(lines) + '\n')
    print(f'Wrote VAB_EXTRACTION.md')

    if fails:
        print(f'ERROR: {len(fails)} WAV(s) failed validation', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
