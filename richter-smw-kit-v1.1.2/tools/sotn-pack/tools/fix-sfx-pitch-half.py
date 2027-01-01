#!/usr/bin/env python3
"""Final SFX pitch bake + fade/pad (the step that produced the live WAVs).

Historical label: "partial pitch bake".  The archived docstring said k=0.75,
but the archived code (and the live bytes) use ``K = 0.90``:
``f = 2 ** ((note - tone_center) / 12 * K)``.  This file keeps the code's
0.90 and documents the discrepancy.

Source: ``raw_37800_base/`` (factor-1 PCM from ``extract-sfx.py``); if that
backup directory is absent it is created from the current ``*.wav`` files
(the same one-time backup the archived ``fix_sfx_pitch.py`` performed).
Output overwrites ``*.wav`` in the same directory with fade + 30 ms pad.

Usage:
  python tools/fix-sfx-pitch-half.py [--dir DIR]

Env: SOTN_SFX_OUT
Default: ../assets/sfx_samples
"""
import argparse
import json
import os
import shutil
import struct
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parent
SESSION = ROOT.parent
RATE = 37800
K = 0.90
FADE = int(0.035 * RATE)
PAD = int(0.030 * RATE)

def read_pcm(p):
    with wave.open(str(p),'rb') as w:
        n=w.getnframes(); return list(struct.unpack('<%dh'%n, w.readframes(n)))
def write_pcm(p, pcm):
    with wave.open(str(p),'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE)
        w.writeframes(struct.pack('<%dh'%len(pcm), *pcm))
def resample(pcm, f):
    if f==1.0 or not pcm: return pcm
    out_len=max(1,int(round(len(pcm)/f))); out=[]
    for i in range(out_len):
        x=i*f; j=int(x); fr=x-j; j2=min(j+1,len(pcm)-1)
        out.append(int(pcm[j]*(1-fr)+pcm[j2]*fr))
    return out

def main(argv=None):
    ap = argparse.ArgumentParser(description="Bake SFX pitch, fade and pad")
    ap.add_argument("--dir", default=None)
    args = ap.parse_args(argv)
    OUT = Path(args.dir or os.environ.get("SOTN_SFX_OUT") or
               (SESSION / "assets/sfx_samples"))
    if not (OUT / "samples_manifest.json").is_file():
        raise SystemExit(f"{OUT}/samples_manifest.json missing; run extract-sfx.py first")
    m=json.load(open(OUT/'samples_manifest.json'))
    base=OUT/'raw_37800_base'
    if not base.is_dir():
        base.mkdir(parents=True)
        for wav in OUT.glob('*.wav'):
            shutil.copy2(wav, base/wav.name)
    notes={}
    for fname,e in m['files'].items():
        if not fname.endswith('.wav'): continue
        src=base/fname
        if not src.exists(): continue
        note=e.get('note'); center=e.get('tone_center')
        if isinstance(e.get('vabid'),int) and e.get('vabid')==9:
            continue  # mains rebuilt below
        if note is None or center is None: continue
        pcm=read_pcm(src)
        f=2.0**(((note-center)/12.0)*K)
        pcm=resample(pcm,f)
        # volume like before (step else config) * tone
        cv=e.get('config_volume',127)
        sv=e.get('step',{}).get('vol') if isinstance(e.get('step'),dict) else None
        bv=sv if sv is not None else cv
        g=(bv/127.0)*(e.get('tone_volume',127)/127.0)
        if g<0.999: pcm=[max(-32768,min(32767,int(x*g))) for x in pcm]
        peak=max((abs(x) for x in pcm),default=0)
        if peak>29000:
            s=29000/peak; pcm=[int(x*s) for x in pcm]
        # fade+pad
        n=len(pcm); fd=min(FADE,n//4 if n>10 else n)
        for i in range(fd):
            pcm[n-fd+i]=int(pcm[n-fd+i]*(1-(i+1)/fd))
        pcm+= [0]*PAD
        write_pcm(OUT/fname,pcm)
        notes[fname]=pcm
        print(fname, f'x{f:.4f} {len(pcm)}')
    # rebuild script mains from corrected notes + timer gaps
    TICK=RATE//60
    for sid_hex,pid in m['per_id'].items():
        if pid.get('kind')!='script-concat': continue
        concat=[]
        for idx,fn in enumerate(pid['note_files']):
            if fn not in notes: continue
            pcm=notes[fn]
            # strip pad (last PAD zeros) before gap concat? keep pad as separator; simpler: core = pcm without trailing pad zeros
            core=pcm[:len(pcm)-PAD] if len(pcm)>PAD else pcm
            concat.extend(core)
            step=m['files'].get(fn,{}).get('step',{}) or {}
            t=step.get('timer',0) if isinstance(step,dict) else 0
            if idx < len(pid['note_files'])-1 and t:
                concat.extend([0]*(t*TICK))
        n=len(concat); fd=min(FADE,n//4 if n>10 else n)
        for i in range(fd):
            concat[n-fd+i]=int(concat[n-fd+i]*(1-(i+1)/fd))
        concat+=[0]*PAD
        write_pcm(OUT/pid['file'],concat)
        print(pid['file'], 'rebuilt', len(concat))
if __name__=='__main__':
    main()
