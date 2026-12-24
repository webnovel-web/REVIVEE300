"""Standalone reproducible builder for all DV2D73-A runtime modules and ROM cave resident.

Builds strictly from this source/ tree with zero external workspace dependencies:
  - E3MAIN.MOD          (E3M2 v3, kind=3, build 7300, host ABI v72)
  - E3BODY.MOD          (E3M2 v3, kind=4, build 7300)
  - DEVELOP/DVTRACE.MOD (matched SHA-256 embedded in E3BODY.MOD)
  - DEVELOP/DVFONT.DAT  (matched CRC32 embedded in E3BODY.MOD)
  - E3DV2.MOD           (E3M2 v3, kind=2, build 7275, mono-optimized)
  - rom_resident.bin    (4,388 B ROM cave resident loader)
  - Optional: DCOLYMP/E0129999.BIN when --stock-bin <stock_v1.5_E0129999.BIN> is provided

Usage:
  MN103_TC=/path/to/mn10300-elf/prefix python3 build_all.py out_dir [--stock-bin E0129999.BIN] [--stock-langs]
"""
import argparse, hashlib, importlib.util, os, re, shutil, struct, subprocess, sys, tempfile, zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
ABI = HERE / "abi"
HOST = HERE / "host_loader"
MAIN = HERE / "e3main"
BODY = HERE / "e3body"
DV2 = HERE / "e3dv2"
PATCHER = HERE / "patcher"

ORIGIN = 0x70086000
BUILD_NO = 7300
STOCK_SHA = "4ec107f7cc9bbeb04cb378e879627eb65efd7aadb3e0bb38d3d564ae6333dde4"

SIZE_FLAGS = {
    "app": ["-fno-move-loop-invariants", "-fno-tree-loop-im", "-fno-caller-saves", "-fno-tree-fre", "-fno-reorder-blocks", "-fno-guess-branch-probability", "-fno-tree-coalesce-vars"],
    "develop": ["-fno-move-loop-invariants", "-fno-tree-loop-im", "-fno-inline", "-fno-caller-saves", "-fno-guess-branch-probability"],
    "support": ["-fno-move-loop-invariants", "-fno-tree-dominator-opts", "-fno-tree-loop-im", "-fno-inline", "-fno-caller-saves", "-fno-tree-loop-optimize", "-fno-guess-branch-probability"],
    "directory": ["-fno-tree-dominator-opts", "-fno-tree-loop-im", "-fno-inline", "-fno-tree-coalesce-vars", "-fno-ivopts", "-fno-forward-propagate"],
    "legacy": ["-fno-tree-dominator-opts", "-fno-tree-loop-im", "-fno-caller-saves"],
    "pixels": ["-fno-move-loop-invariants", "-fno-tree-dominator-opts", "-fno-tree-loop-im", "-fno-caller-saves", "-fno-expensive-optimizations", "-fno-guess-branch-probability", "-fno-tree-forwprop", "-fno-reorder-blocks", "-fno-tree-ccp"],
}


def sha(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


def pack_e3m2(kind, build_no, features, code, ws, init_off, fix):
    hdr = struct.pack(
        "<4sHHHHHHIIIIIIIIII",
        b"E3M2", 3, 56, kind, 1, 1, 0,
        build_no, features, len(code), ws, init_off, ORIGIN, len(fix), 72, 72, 0,
    )
    mod = hdr + code + struct.pack(f"<{len(fix)}I", *fix)
    assert len(mod) <= 16384, f"kind={kind} mod {len(mod)} > 16384"
    return mod


def find_cc1(tc_prefix: Path) -> Path:
    cands = sorted((tc_prefix / "libexec/gcc/mn10300-elf").glob("*/cc1"))
    if not cands:
        raise FileNotFoundError(f"mn10300-elf cc1 not found under {tc_prefix}/libexec/gcc/mn10300-elf/")
    return cands[-1]


def build_all(out_dir: Path, tc_prefix: Path, stock_bin: Path | None = None, unlock_all_langs: bool = True):
    out = out_dir.resolve()
    out.mkdir(parents=True, exist_ok=True)
    (out / "DEVELOP").mkdir(exist_ok=True)
    cc1_exe = find_cc1(tc_prefix)

    with tempfile.TemporaryDirectory() as tmp_s:
        w = Path(tmp_s)

        def tool(name, *args):
            exe = cc1_exe if name == "cc1" else (tc_prefix / "bin" / ("mn10300-elf-" + name))
            p = subprocess.run([str(exe), *map(str, args)], cwd=w, capture_output=True)
            if p.returncode:
                raise RuntimeError((p.stderr or p.stdout).decode(errors="replace"))
            return p.stdout

        # 1. Font + DVTRACE.MOD (+ report_image.h digest for E3BODY)
        font = (BODY / "DVFONT.DAT").read_bytes()
        (w / "asset.h").write_text("#define FONT_CRC %du\n#define FONT_SIZE %du\n" % (zlib.crc32(font), len(font)))
        sp = importlib.util.spec_from_file_location("build_aux73", str(BODY / "build_aux73-A.py"))
        ba = importlib.util.module_from_spec(sp); sp.loader.exec_module(ba)
        dvtrace = ba.build_aux(BODY, w, tool, False)
        ba.build_aux(BODY, w, tool, True)  # generates report_image.h

        # 2. E3BODY.MOD (kind=4, build 7300)
        native_calls = []
        body_names = ["module", "develop", "color", "app", "support", "services", "pixels", "directory", "legacy"]
        for name in body_names:
            src = BODY / (name + ".c")
            if src.exists():
                tool("cc1", "-quiet", ("-O2" if name == "color" else "-Os"), "-Wall", "-Werror",
                     "-ffreestanding", "-ffunction-sections", "-fdata-sections", "-fno-builtin",
                     *SIZE_FLAGS.get(name, []), "-fno-jump-tables", "-fomit-frame-pointer",
                     "-I.", "-I" + BODY.as_posix(), "-I" + ABI.as_posix(), src.as_posix(), "-o", name + ".s")
                asm = w / (name + ".s")
            else:
                asm = BODY / (name + ".s")

            def preserve_call(m):
                symbol, regs, frame = m.groups()
                label = "native_call_" + str(len(native_calls))
                mask = sum({"d2": 128, "d3": 64, "a2": 32, "a3": 16}[r] for r in regs.split(",") if r)
                native_calls.append((label, symbol, mask, int(frame)))
                return label + ": .space 7,0xcb"

            prepared = re.sub(
                r"^\s*call\s+((?:stock_|kernel_)\w+|property_service),\[([^\]]*)\],(\d+)\s*$",
                preserve_call, asm.read_text(), flags=re.M,
            )
            asm_out = w / (name + "-prepared.s")
            asm_out.write_text(prepared)
            tool("as", asm_out, "-o", name + ".o")

        def link_ld(script, *objects):
            is_mod = str(script).endswith("module.ld")
            tool("ld", "--emit-relocs",
                 *(["--relax", "--gc-sections", "-u", "dev_module", "-u", "_trial_canary", "-u", "_trial_init"]
                   if is_mod else ["--no-relax"]),
                 "-T", script, *objects, "-o", "out.elf")
            tool("objcopy", "-O", "binary", "-j", ".text", "out.elf", "out.bin")
            syms = {s[2]: int(s[0], 16)
                    for line in tool("nm", "out.elf").decode().splitlines()
                    if len(s := line.split()) == 3}
            return (w / "out.bin").read_bytes(), syms

        variants = []
        for addr in (ORIGIN, ORIGIN + 0x12340, ORIGIN + 0x23780):
            script = w / "module.ld"
            script.write_text((BODY / "module.ld.in").read_text().replace("ORIGIN_ADDRESS", hex(addr)))
            data, ss = link_ld(script, *[n + ".o" for n in body_names])
            rel = tool("objdump", "-r", "out.elf").decode()
            data = bytearray(data)
            for label, target, mask, frame in native_calls:
                off = ss[label] - addr
                assert data[off:off + 7] == bytes([0xcb]) * 7
                data[off:off + 7] = struct.pack("<BiBB", 0xdd, ss[target] - ss[label], mask, frame)
            variants.append(bytes(data))
            if addr == ORIGIN:
                body_syms = ss
                rel_offs = [int(f[0], 16) for l in rel.splitlines()
                            if len(f := l.split()) == 3 and f[1] in ("R_MN10300_32", "R_MN10300_PCREL32")]
        rel_offs.extend(body_syms[label] + 1 - ORIGIN for label, *_ in native_calls)
        body_bin = variants[0]
        body_fix = []
        for off in sorted(rel_offs):
            old = struct.unpack_from("<I", body_bin, off)[0]
            new = struct.unpack_from("<I", variants[1], off)[0]
            if old != new:
                delta = (new - old) & 0xFFFFFFFF
                assert delta in (0x12340, (-0x12340) & 0xFFFFFFFF)
                body_fix.append(off | (0x80000000 if delta != 0x12340 else 0))
        e3body_mod = pack_e3m2(
            4, BUILD_NO, 0, body_bin,
            body_syms["_trial_canary"] - ORIGIN,
            body_syms["_trial_init"] - ORIGIN,
            body_fix,
        )

        # 3. E3MAIN.MOD (kind=3, build 7300)
        tool("gcc", "-Os", "-Wall", "-Wextra", "-Werror", "-ffreestanding",
             "-ffunction-sections", "-fdata-sections", "-fomit-frame-pointer",
             "-fno-builtin", "-fno-jump-tables",
             f"-I{ABI}", f"-I{BODY}", "-c", MAIN / "main_host72-A.c", "-o", "main_host.o")

        def link_main(at, tag):
            (w / "main.ld").write_text(
                f"SECTIONS {{ . = {at:#x}; .text : {{ *(.text*) *(.rodata*) . = ALIGN(4); }} "
                '.data : { *(.data*) *(.bss*) *(COMMON) } }\n'
                'ASSERT(SIZEOF(.data) == 0, "data in E3MAIN")\n'
            )
            tool("gcc", "-nostdlib", "-Wl,-T,main.ld,--gc-sections,--relax,-e,_host_start",
                 "-o", tag + ".elf", "main_host.o", "-lgcc")
            tool("objcopy", "-O", "binary", "-j", ".text", tag + ".elf", tag + ".bin")
            s = {p[2]: int(p[0], 16)
                 for l in tool("nm", tag + ".elf").decode().splitlines()
                 if len(p := l.split()) == 3}
            return (w / (tag + ".bin")).read_bytes(), s["_host_start"] - at

        step = 0x01010110
        m_probe, _ = link_main(ORIGIN + step, "mprobe")
        m_data, m_init = link_main(ORIGIN, "mmain")
        m_fix = []
        i = 0
        while i < len(m_data):
            if m_probe[i] == m_data[i]:
                i += 1; continue
            delta = (struct.unpack_from("<I", m_probe, i)[0] - struct.unpack_from("<I", m_data, i)[0]) & 0xFFFFFFFF
            assert delta in (step, (2**32 - step))
            m_fix.append(i | (0x80000000 if delta != step else 0))
            i += 4
        e3main_mod = pack_e3m2(3, BUILD_NO, 0, m_data, 0, m_init, m_fix)

        # 4. E3DV2.MOD (kind=2, build 7275) via e3dv2/build_e3dv2_7275.py
        dv_out = w / "dv2_out"
        env = dict(os.environ, MN103_TC=str(tc_prefix / "bin"))
        subprocess.run([sys.executable, str(DV2 / "build_e3dv2_7275.py"), str(dv_out)], check=True, env=env)
        e3dv2_mod = (dv_out / "E3DV2.MOD").read_bytes()

        # 5. ROM cave resident (4,388 B)
        for name in ("boot", "fetch", "sha", "gates"):
            src = HOST / (name + ".c")
            if src.exists():
                tool("cc1", "-quiet", "-Os", "-Wall", "-Werror", "-ffreestanding", "-fno-builtin",
                     "-fno-jump-tables", "-fomit-frame-pointer",
                     *(["-fno-inline"] if name == "sha" else []),
                     "-I.", "-I" + HOST.as_posix(), src.as_posix(), "-o", name + ".s")
                tool("as", w / (name + ".s"), "-o", name + ".o")
            else:
                tool("as", HOST / (name + ".s"), "-o", name + ".o")
        tool("cc1", "-quiet", "-Os", "-Wall", "-Werror", "-ffreestanding", "-fno-builtin",
             "-fno-jump-tables", "-fomit-frame-pointer", "-fno-inline",
             "-I.", "-I" + HOST.as_posix(), "-I" + BODY.as_posix(), (HOST / "loader72-A.c").as_posix(), "-o", "loader.s")
        tool("as", w / "loader.s", "-o", "loader.o")
        res_ld = w / "resident.ld"
        res_ld.write_text(
            (HOST / "resident.ld").read_text()
            + "stock_create = 0x400827a2;\nstock_menu_free = 0x40083055;\nstock_get_event = 0x4005258d;\n"
            + "stock_nested_draw = 0x4008fe07;\nlookup_resume = 0x40062afc;\nstock_dispatch = 0x400b3943;\n"
            + "poll_resume = 0x400977cf;\ndispatch_resume = 0x400977d9;\nstock_pair_submit = 0x40055e1c;\n"
            + "stock_pair_lookup = 0x400bb9a1;\nstock_pair_finish = 0x400aeefc;\nsave_handler_resume = 0x400efca4;\n"
        )
        rom, _ = link_ld(res_ld, "boot.o", "loader.o", "fetch.o", "sha.o", "gates.o")
        assert len(rom) <= 4576, f"ROM cave overflow: {len(rom)}"

    # Write outputs
    (out / "E3MAIN.MOD").write_bytes(e3main_mod)
    (out / "E3BODY.MOD").write_bytes(e3body_mod)
    (out / "E3DV2.MOD").write_bytes(e3dv2_mod)
    (out / "DEVELOP/DVTRACE.MOD").write_bytes(dvtrace)
    (out / "DEVELOP/DVFONT.DAT").write_bytes(font)
    (out / "rom_resident.bin").write_bytes(rom)

    if stock_bin:
        args = [sys.executable, str(PATCHER / "patch_e300_73.py"), str(stock_bin), "-o", str(out / "DCOLYMP/E0129999.BIN")]
        if not unlock_all_langs:
            args.append("--stock-langs")
        subprocess.run(args, check=True)

    for rel in ("E3MAIN.MOD", "E3BODY.MOD", "E3DV2.MOD", "DEVELOP/DVTRACE.MOD", "DEVELOP/DVFONT.DAT", "rom_resident.bin"):
        p = out / rel
        print(f"{rel:22s} {p.stat().st_size:6d} B  sha256={sha(p.read_bytes())}")


def main():
    ap = argparse.ArgumentParser(description="Standalone reproducible builder for DV2D73-A")
    ap.add_argument("out_dir", type=Path, help="Output directory")
    ap.add_argument("--tc", type=Path, default=Path(os.environ.get("MN103_TC", "/home/user/work/emu/tc/prefix")),
                    help="MN10300 toolchain prefix (default: $MN103_TC)")
    ap.add_argument("--stock-bin", type=Path, default=None, help="Optional official E-300 v1.5 E0129999.BIN to patch")
    ap.add_argument("--stock-langs", action="store_true", help="Keep stock region language limits when patching")
    args = ap.parse_args()
    build_all(args.out_dir, args.tc, args.stock_bin, unlock_all_langs=not args.stock_langs)


if __name__ == "__main__":
    main()
