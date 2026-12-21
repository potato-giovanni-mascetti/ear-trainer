#!/usr/bin/env python3
"""
sf2tool - inspect and subset SoundFont 2 (.sf2) files.

Pure standard library, no dependencies.

Usage examples
--------------
List all presets (bank:program, name):
    python scripts/sf2tool.py list assets/soundfonts/GeneralUser.sf2

Also show instruments / samples, or which instruments each preset uses:
    python scripts/sf2tool.py list file.sf2 --instruments --samples
    python scripts/sf2tool.py list file.sf2 --verbose

Filter the list by name:
    python scripts/sf2tool.py list file.sf2 --match piano

Make a new .sf2 that contains only some presets (and only the instruments
and sample data they need):
    python scripts/sf2tool.py subset in.sf2 out.sf2 -p 0:0 -p 0:24
    python scripts/sf2tool.py subset in.sf2 out.sf2 --match "piano" --match "guitar"
    python scripts/sf2tool.py subset in.sf2 out.sf2 -p 0:0 --renumber
    python scripts/sf2tool.py subset in.sf2 out.sf2 -f keep.txt
    python scripts/sf2tool.py subset in.sf2 out.sf2

With no -f, -p or --match, subset uses EarTrainer's keep file,
assets/soundfonts/GeneralUser-keep.txt (DEFAULT_KEEP_FILE below).

Keep file (-f/--keep-file), one entry per line; '#' starts a comment
unless it is followed by a digit:
    # sounds for the ear trainer
    0:0               # bank 0, program 0
    24                # program 24 in bank 0
    #12               # preset at index 12 in the file
    match: guitar     # every preset whose name contains "guitar"
    Grand Piano       # preset named exactly "Grand Piano" (case-insensitive)
Entries from keep files come first, then -p, then --match; with --renumber
that order decides the new program numbers.

Preset selectors for -p/--preset:
    BANK:PROGRAM   e.g. 0:0, 128:0 (bank 128 is usually percussion)
    PROGRAM        shorthand for bank 0
    #INDEX         the preset's index in the file (as shown by `list --index`)

The module can also be imported:
    from sf2tool import SoundFont
    sf = SoundFont.load("file.sf2")
    for p in sf.presets: print(p.bank, p.program, p.name)
    sf.subset([sf.presets[0]]).save("out.sf2")
"""

from __future__ import annotations

import argparse
import io
import os
import re
import struct
import sys
from dataclasses import dataclass, field
from typing import BinaryIO, Iterable

# Generator operators that reference other records
GEN_INSTRUMENT = 41
GEN_SAMPLE_ID = 53

# Keep file used by `subset` when no presets are selected on the command line:
# the one next to EarTrainer's SoundFont (also CMake's default).
DEFAULT_KEEP_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                 os.pardir, "assets", "soundfonts", "GeneralUser-keep.txt")

# Sample type flags
SAMPLE_MONO = 1
SAMPLE_RIGHT = 2
SAMPLE_LEFT = 4
SAMPLE_LINKED = 8
SAMPLE_ROM = 0x8000

# Spec requires at least 46 zero sample points after each sample
SAMPLE_PADDING = 46

PHDR = struct.Struct("<20sHHHIII")
BAG = struct.Struct("<HH")
MOD = struct.Struct("<HHhHH")
GEN = struct.Struct("<HH")
INST = struct.Struct("<20sH")
SHDR = struct.Struct("<20sIIIIIBbHH")


class SF2Error(Exception):
    pass


# --------------------------------------------------------------------------
# Data model
# --------------------------------------------------------------------------

@dataclass
class Zone:
    # (oper, amount) raw 16-bit values; amount is unsigned here, interpret as needed
    gens: list[tuple[int, int]] = field(default_factory=list)
    # (srcOper, destOper, amount, amtSrcOper, transOper)
    mods: list[tuple[int, int, int, int, int]] = field(default_factory=list)

    def get(self, oper: int) -> int | None:
        for op, amt in self.gens:
            if op == oper:
                return amt
        return None


@dataclass
class Sample:
    name: str
    start: int
    end: int
    loop_start: int
    loop_end: int
    sample_rate: int
    original_pitch: int
    pitch_correction: int
    sample_link: int
    sample_type: int

    @property
    def length(self) -> int:
        return self.end - self.start

    @property
    def type_name(self) -> str:
        t = self.sample_type
        base = {SAMPLE_MONO: "mono", SAMPLE_RIGHT: "right", SAMPLE_LEFT: "left",
                SAMPLE_LINKED: "linked"}.get(t & 0x7FFF, f"type{t & 0x7FFF}")
        return ("rom-" if t & SAMPLE_ROM else "") + base


@dataclass
class Instrument:
    name: str
    zones: list[Zone] = field(default_factory=list)

    def sample_ids(self) -> list[int]:
        return [z.get(GEN_SAMPLE_ID) for z in self.zones if z.get(GEN_SAMPLE_ID) is not None]


@dataclass
class Preset:
    name: str
    program: int
    bank: int
    library: int = 0
    genre: int = 0
    morphology: int = 0
    zones: list[Zone] = field(default_factory=list)

    def instrument_ids(self) -> list[int]:
        return [z.get(GEN_INSTRUMENT) for z in self.zones if z.get(GEN_INSTRUMENT) is not None]


@dataclass
class SoundFont:
    info_chunks: list[tuple[bytes, bytes]]  # raw (id, data) pairs of the INFO list
    smpl: bytes                              # 16-bit little-endian sample data
    sm24: bytes | None                       # optional low bytes for 24-bit samples
    presets: list[Preset]
    instruments: list[Instrument]
    samples: list[Sample]

    # ---------------------------------------------------------------- info
    def info(self, key: str) -> str | None:
        for cid, data in self.info_chunks:
            if cid.decode("latin-1") == key:
                if key == "ifil" or key == "iver":
                    major, minor = struct.unpack("<HH", data[:4])
                    return f"{major}.{minor:02d}"
                return _cstr(data)
        return None

    def set_info(self, key: str, value: str) -> None:
        data = value.encode("latin-1", "replace") + b"\0"
        cid = key.encode("ascii")
        for i, (c, _) in enumerate(self.info_chunks):
            if c == cid:
                self.info_chunks[i] = (cid, data)
                return
        self.info_chunks.append((cid, data))

    # ---------------------------------------------------------------- loading
    @classmethod
    def load(cls, path: str) -> "SoundFont":
        with open(path, "rb") as f:
            return cls.read(f)

    @classmethod
    def read(cls, f: BinaryIO) -> "SoundFont":
        riff, size, form = struct.unpack("<4sI4s", f.read(12))
        if riff != b"RIFF" or form != b"sfbk":
            raise SF2Error("not a SoundFont 2 file (missing RIFF/sfbk header)")
        body = f.read(size - 4)

        lists: dict[bytes, list[tuple[bytes, bytes]]] = {}
        for cid, data in _iter_chunks(body):
            if cid == b"LIST":
                lists[data[:4]] = list(_iter_chunks(data[4:]))
        for need in (b"INFO", b"sdta", b"pdta"):
            if need not in lists:
                raise SF2Error(f"missing LIST {need.decode()} chunk")

        sdta = dict(lists[b"sdta"])
        pdta = dict(lists[b"pdta"])
        for need in (b"phdr", b"pbag", b"pmod", b"pgen", b"inst", b"ibag", b"imod", b"igen", b"shdr"):
            if need not in pdta:
                raise SF2Error(f"missing pdta sub-chunk {need.decode()}")

        phdr = list(PHDR.iter_unpack(_trim(pdta[b"phdr"], PHDR.size)))
        pbag = list(BAG.iter_unpack(_trim(pdta[b"pbag"], BAG.size)))
        pmod = list(MOD.iter_unpack(_trim(pdta[b"pmod"], MOD.size)))
        pgen = list(GEN.iter_unpack(_trim(pdta[b"pgen"], GEN.size)))
        inst = list(INST.iter_unpack(_trim(pdta[b"inst"], INST.size)))
        ibag = list(BAG.iter_unpack(_trim(pdta[b"ibag"], BAG.size)))
        imod = list(MOD.iter_unpack(_trim(pdta[b"imod"], MOD.size)))
        igen = list(GEN.iter_unpack(_trim(pdta[b"igen"], GEN.size)))
        shdr = list(SHDR.iter_unpack(_trim(pdta[b"shdr"], SHDR.size)))

        def zones(bag_lo, bag_hi, bags, gens, mods):
            out = []
            for b in range(bag_lo, bag_hi):
                g0, m0 = bags[b]
                g1, m1 = bags[b + 1]
                out.append(Zone(gens=[tuple(x) for x in gens[g0:g1]],
                                mods=[tuple(x) for x in mods[m0:m1]]))
            return out

        presets = []
        for i in range(len(phdr) - 1):  # last record is the EOP terminal
            name, prog, bank, bag, lib, genre, morph = phdr[i]
            presets.append(Preset(_cstr(name), prog, bank, lib, genre, morph,
                                  zones(bag, phdr[i + 1][3], pbag, pgen, pmod)))

        instruments = []
        for i in range(len(inst) - 1):  # last record is EOI
            name, bag = inst[i]
            instruments.append(Instrument(_cstr(name), zones(bag, inst[i + 1][1], ibag, igen, imod)))

        samples = [Sample(_cstr(s[0]), *s[1:]) for s in shdr[:-1]]  # last is EOS

        return cls(info_chunks=lists[b"INFO"], smpl=sdta.get(b"smpl", b""),
                   sm24=sdta.get(b"sm24"), presets=presets,
                   instruments=instruments, samples=samples)

    # ---------------------------------------------------------------- saving
    def save(self, path: str) -> None:
        with open(path, "wb") as f:
            f.write(self.to_bytes())

    def to_bytes(self) -> bytes:
        info = b"INFO" + b"".join(_chunk(c, d) for c, d in self.info_chunks)
        sdta = b"sdta" + _chunk(b"smpl", self.smpl)
        if self.sm24 is not None:
            sdta += _chunk(b"sm24", self.sm24)

        def pack_zones(owners, make_header, terminal):
            hdr, bag, mod, gen = io.BytesIO(), io.BytesIO(), io.BytesIO(), io.BytesIO()
            nbag = ngen = nmod = 0
            for o in owners:
                hdr.write(make_header(o, nbag))
                for z in o.zones:
                    bag.write(BAG.pack(ngen, nmod))
                    nbag += 1
                    for g in z.gens:
                        gen.write(GEN.pack(*g))
                        ngen += 1
                    for m in z.mods:
                        mod.write(MOD.pack(*m))
                        nmod += 1
            hdr.write(terminal(nbag))
            bag.write(BAG.pack(ngen, nmod))
            gen.write(GEN.pack(0, 0))
            mod.write(MOD.pack(0, 0, 0, 0, 0))
            return hdr.getvalue(), bag.getvalue(), mod.getvalue(), gen.getvalue()

        phdr, pbag, pmod, pgen = pack_zones(
            self.presets,
            lambda p, b: PHDR.pack(_name(p.name), p.program, p.bank, b, p.library, p.genre, p.morphology),
            lambda b: PHDR.pack(_name("EOP"), 0, 0, b, 0, 0, 0))
        inst, ibag, imod, igen = pack_zones(
            self.instruments,
            lambda i, b: INST.pack(_name(i.name), b),
            lambda b: INST.pack(_name("EOI"), b))
        shdr = b"".join(SHDR.pack(_name(s.name), s.start, s.end, s.loop_start, s.loop_end,
                                  s.sample_rate, s.original_pitch, s.pitch_correction,
                                  s.sample_link, s.sample_type) for s in self.samples)
        shdr += SHDR.pack(_name("EOS"), 0, 0, 0, 0, 0, 0, 0, 0, 0)

        pdta = b"pdta" + b"".join(_chunk(c, d) for c, d in [
            (b"phdr", phdr), (b"pbag", pbag), (b"pmod", pmod), (b"pgen", pgen),
            (b"inst", inst), (b"ibag", ibag), (b"imod", imod), (b"igen", igen),
            (b"shdr", shdr)])

        body = b"sfbk" + _chunk(b"LIST", info) + _chunk(b"LIST", sdta) + _chunk(b"LIST", pdta)
        return b"RIFF" + struct.pack("<I", len(body)) + body

    # ---------------------------------------------------------------- subsetting
    def subset(self, presets: Iterable[Preset], renumber: bool = False) -> "SoundFont":
        """Return a new SoundFont containing only the given presets plus the
        instruments, samples and sample data they reference.

        If renumber is True the kept presets are reassigned to bank 0,
        programs 0..N-1 in the given order.
        """
        presets = list(presets)

        # Instruments referenced by the presets (in first-use order)
        inst_map: dict[int, int] = {}
        for p in presets:
            for iid in p.instrument_ids():
                if iid >= len(self.instruments):
                    raise SF2Error(f"preset '{p.name}' references missing instrument {iid}")
                inst_map.setdefault(iid, len(inst_map))

        # Samples referenced by those instruments, plus stereo partners
        samp_order: list[int] = []
        samp_seen: set[int] = set()

        def add_sample(sid: int) -> None:
            while sid not in samp_seen and 0 <= sid < len(self.samples):
                samp_seen.add(sid)
                samp_order.append(sid)
                s = self.samples[sid]
                if s.sample_type & 0x7FFF in (SAMPLE_LEFT, SAMPLE_RIGHT, SAMPLE_LINKED):
                    sid = s.sample_link
                else:
                    break

        for old_iid in inst_map:
            for sid in self.instruments[old_iid].sample_ids():
                add_sample(sid)
        samp_map = {old: new for new, old in enumerate(samp_order)}

        # Copy sample data, compacting it. Headers that share the exact same
        # data range share it in the output as well.
        bps = 2
        smpl_out = bytearray()
        sm24_out = bytearray() if self.sm24 is not None else None
        range_map: dict[tuple[int, int], int] = {}
        new_samples: list[Sample] = []
        for old in samp_order:
            s = self.samples[old]
            ns = Sample(**vars(s))
            if not (s.sample_type & SAMPLE_ROM):
                key = (s.start, s.end)
                if key not in range_map:
                    range_map[key] = len(smpl_out) // bps
                    smpl_out += self.smpl[s.start * bps:s.end * bps]
                    smpl_out += b"\0" * (SAMPLE_PADDING * bps)
                    if sm24_out is not None:
                        sm24_out += self.sm24[s.start:s.end]
                        sm24_out += b"\0" * SAMPLE_PADDING
                delta = range_map[key] - s.start
                ns.start += delta
                ns.end += delta
                ns.loop_start += delta
                ns.loop_end += delta
            ns.sample_link = samp_map.get(s.sample_link, 0) if s.sample_type & 0x7FFF != SAMPLE_MONO else 0
            new_samples.append(ns)

        def remap_zones(zones, oper, mapping):
            out = []
            for z in zones:
                gens = [(op, mapping[amt]) if op == oper else (op, amt) for op, amt in z.gens]
                out.append(Zone(gens=gens, mods=list(z.mods)))
            return out

        new_insts = [None] * len(inst_map)
        for old, new in inst_map.items():
            src = self.instruments[old]
            new_insts[new] = Instrument(src.name, remap_zones(src.zones, GEN_SAMPLE_ID, samp_map))

        new_presets = []
        for n, p in enumerate(presets):
            np_ = Preset(p.name, p.program, p.bank, p.library, p.genre, p.morphology,
                         remap_zones(p.zones, GEN_INSTRUMENT, inst_map))
            if renumber:
                np_.bank, np_.program = 0, n
            new_presets.append(np_)

        # The spec wants presets sorted by bank then program
        if not renumber:
            new_presets.sort(key=lambda p: (p.bank, p.program))

        if len(smpl_out) % 2:
            smpl_out += b"\0"

        return SoundFont(info_chunks=list(self.info_chunks), smpl=bytes(smpl_out),
                         sm24=bytes(sm24_out) if sm24_out is not None else None,
                         presets=new_presets, instruments=new_insts, samples=new_samples)


# --------------------------------------------------------------------------
# RIFF helpers
# --------------------------------------------------------------------------

def _iter_chunks(data: bytes):
    pos = 0
    while pos + 8 <= len(data):
        cid, size = struct.unpack_from("<4sI", data, pos)
        pos += 8
        yield cid, data[pos:pos + size]
        pos += size + (size & 1)


def _chunk(cid: bytes, data: bytes) -> bytes:
    pad = b"\0" if len(data) & 1 else b""
    return cid + struct.pack("<I", len(data)) + data + pad


def _trim(data: bytes, rec: int) -> bytes:
    return data[:len(data) - len(data) % rec]


def _cstr(b: bytes) -> str:
    return b.split(b"\0", 1)[0].decode("latin-1").rstrip()


def _name(s: str) -> bytes:
    # 20 bytes; a full-length name need not be null-terminated
    return s.encode("latin-1", "replace")[:20].ljust(20, b"\0")


# --------------------------------------------------------------------------
# CLI
# --------------------------------------------------------------------------

# A selection entry: (kind, value, where) with kind one of
#   "id"    -> BANK:PROGRAM, PROGRAM or #INDEX
#   "match" -> case-insensitive substring of the preset name
#   "name"  -> case-insensitive exact preset name
# `where` describes the origin of the entry for error messages.
Selection = tuple[str, str, str]

_ID_RE = re.compile(r"^(#\d+|\d+(:\d+)?)$")


def read_keep_file(path: str) -> list[Selection]:
    """Parse a text file listing the presets to keep.

    One entry per line:
        0:0               bank 0, program 0
        24                program 24 in bank 0
        #12               the preset at index 12 in the file
        match: guitar     every preset whose name contains "guitar"
        Grand Piano       the preset named exactly "Grand Piano" (case-insensitive)
    Blank lines are ignored. A '#' that is not followed by a digit starts a
    comment, either on its own line or after an entry ("0:0  # piano").
    """
    entries: list[Selection] = []
    with open(path, encoding="utf-8-sig") as f:
        for lineno, raw in enumerate(f, 1):
            line = re.sub(r"(^|\s)#(?!\d).*$", "", raw).strip()
            if not line:
                continue
            where = f"{path}:{lineno}"
            lower = line.lower()
            if lower.startswith("match:"):
                entries.append(("match", line[6:].strip(), where))
            elif lower.startswith("name:"):
                entries.append(("name", line[5:].strip(), where))
            elif _ID_RE.match(line.replace(" ", "")):
                entries.append(("id", line.replace(" ", ""), where))
            else:
                entries.append(("name", line, where))
    return entries


def select_presets(sf: SoundFont, entries: Iterable[Selection]) -> list[Preset]:
    """Resolve selection entries to presets, in order, without duplicates."""
    chosen: list[Preset] = []

    def add(p: Preset):
        if not any(p is c for c in chosen):
            chosen.append(p)

    for kind, value, where in entries:
        if kind == "id":
            if value.startswith("#"):
                idx = int(value[1:])
                if not 0 <= idx < len(sf.presets):
                    raise SF2Error(f"{where}: preset index {idx} out of range "
                                   f"(0..{len(sf.presets) - 1})")
                found = [sf.presets[idx]]
            else:
                if ":" in value:
                    bank, prog = (int(x) for x in value.split(":", 1))
                else:
                    bank, prog = 0, int(value)
                found = [p for p in sf.presets if p.bank == bank and p.program == prog]
                if not found:
                    raise SF2Error(f"{where}: no preset at bank {bank}, program {prog}")
        elif kind == "match":
            found = [p for p in sf.presets if value.lower() in p.name.lower()]
            if not found:
                raise SF2Error(f"{where}: no preset name contains '{value}'")
        elif kind == "name":
            found = [p for p in sf.presets if p.name.lower() == value.lower()]
            if not found:
                raise SF2Error(f"{where}: no preset named '{value}'")
        else:
            raise SF2Error(f"{where}: unknown selection kind '{kind}'")
        for p in found:
            add(p)

    return chosen


def _fmt_size(n: int) -> str:
    for unit in ("B", "KB", "MB", "GB"):
        if n < 1024 or unit == "GB":
            return f"{n:.1f} {unit}" if unit != "B" else f"{n} B"
        n /= 1024
    return str(n)


def cmd_list(args) -> int:
    sf = SoundFont.load(args.file)
    m = args.match.lower() if args.match else None

    print(f"File:        {args.file}")
    print(f"Name:        {sf.info('INAM') or '-'}")
    print(f"Version:     {sf.info('ifil') or '-'}")
    print(f"Sample data: {_fmt_size(len(sf.smpl) + len(sf.sm24 or b''))}"
          f"{' (24-bit)' if sf.sm24 else ''}")
    print(f"Counts:      {len(sf.presets)} presets, {len(sf.instruments)} instruments, "
          f"{len(sf.samples)} samples")
    print()

    order = sorted(range(len(sf.presets)), key=lambda i: (sf.presets[i].bank, sf.presets[i].program))
    print("Presets:")
    for i in order:
        p = sf.presets[i]
        if m and m not in p.name.lower():
            continue
        idx = f"#{i:<4} " if args.index else ""
        print(f"  {idx}{p.bank:3d}:{p.program:<3d}  {p.name}")
        if args.verbose:
            for iid in dict.fromkeys(p.instrument_ids()):
                inst = sf.instruments[iid] if iid < len(sf.instruments) else None
                n = len(inst.sample_ids()) if inst else 0
                print(f"           - inst {iid}: {inst.name if inst else '?'} ({n} sample zones)")

    if args.instruments:
        print("\nInstruments:")
        for i, inst in enumerate(sf.instruments):
            if m and m not in inst.name.lower():
                continue
            print(f"  {i:4d}  {inst.name}  ({len(inst.sample_ids())} sample zones)")

    if args.samples:
        print("\nSamples:")
        for i, s in enumerate(sf.samples):
            if m and m not in s.name.lower():
                continue
            dur = s.length / s.sample_rate if s.sample_rate else 0
            print(f"  {i:4d}  {s.name:<20} {s.type_name:<7} {s.sample_rate:>6} Hz  "
                  f"{dur:6.2f}s  key {s.original_pitch}")
    return 0


def cmd_subset(args) -> int:
    sf = SoundFont.load(args.input)
    entries: list[Selection] = []
    keep_files = args.keep_file or []
    if not (keep_files or args.preset or args.match):
        keep_files = [os.path.normpath(DEFAULT_KEEP_FILE)]
        print(f"Using the default keep file {keep_files[0]}")
    for f in keep_files:
        entries += read_keep_file(f)
    entries += [("id", v.strip(), f"-p {v}") for v in args.preset or []]
    entries += [("match", v, f"--match {v}") for v in args.match or []]
    chosen = select_presets(sf, entries)
    if not chosen:
        raise SF2Error("no presets selected (use -f/--keep-file, -p/--preset and/or --match)")

    out = sf.subset(chosen, renumber=args.renumber)
    if args.name:
        out.set_info("INAM", args.name)
    data = out.to_bytes()
    with open(args.output, "wb") as f:
        f.write(data)

    print(f"Wrote {args.output}")
    print(f"  {len(out.presets)} presets, {len(out.instruments)} instruments, {len(out.samples)} samples")
    for p in out.presets:
        print(f"    {p.bank:3d}:{p.program:<3d}  {p.name}")
    orig = os.path.getsize(args.input)
    print(f"  size: {_fmt_size(len(data))} (original {_fmt_size(orig)})")
    return 0


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="Inspect and subset SoundFont 2 (.sf2) files.")
    sub = ap.add_subparsers(dest="cmd", required=True)

    lp = sub.add_parser("list", help="list presets (and optionally instruments/samples)")
    lp.add_argument("file")
    lp.add_argument("-i", "--instruments", action="store_true", help="also list instruments")
    lp.add_argument("-s", "--samples", action="store_true", help="also list samples")
    lp.add_argument("-v", "--verbose", action="store_true", help="show instruments used by each preset")
    lp.add_argument("--index", action="store_true", help="show preset file indices (for #INDEX selectors)")
    lp.add_argument("-m", "--match", help="only show entries whose name contains this text")
    lp.set_defaults(func=cmd_list)

    sp = sub.add_parser("subset", help="write a new .sf2 with only the selected presets")
    sp.add_argument("input")
    sp.add_argument("output")
    sp.add_argument("-f", "--keep-file", action="append", metavar="TXT",
                    help="text file listing presets to keep, one per line; repeatable "
                         "(see read_keep_file for the format). With no -f, -p or --match: "
                         "assets/soundfonts/GeneralUser-keep.txt")
    sp.add_argument("-p", "--preset", action="append",
                    help="preset to keep: BANK:PROGRAM, PROGRAM (bank 0) or #INDEX; repeatable")
    sp.add_argument("-m", "--match", action="append",
                    help="keep presets whose name contains this text (case-insensitive); repeatable")
    sp.add_argument("--renumber", action="store_true",
                    help="reassign kept presets to bank 0, programs 0..N-1 in selection order")
    sp.add_argument("--name", help="set the bank name (INAM) of the new file")
    sp.set_defaults(func=cmd_subset)

    args = ap.parse_args(argv)
    try:
        return args.func(args)
    except (SF2Error, OSError, ValueError) as e:
        print(f"error: {e}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
