"""Standalone reproducible builder for E3DV2.MOD (build 7275, mono-optimized)."""
import hashlib, os, struct, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ABI = HERE.parent / "abi"
TC = Path(os.environ.get("MN103_TC", "/home/user/work/emu/tc/prefix/bin"))
ORIGIN = 0x70086000


def build(out_dir, oc=1):
    out = Path(out_dir).resolve()
    out.mkdir(parents=True, exist_ok=True)

    def tool(cmd, *args):
        p = subprocess.run([str(TC / ("mn10300-elf-" + cmd)), *map(str, args)],
                           cwd=out, capture_output=True, text=True)
        if p.returncode:
            raise RuntimeError(p.stderr or p.stdout)
        return p.stdout

    def csrc(src, obj, *flags):
        tool("gcc", "-Os", "-ffreestanding", "-ffunction-sections", "-fdata-sections",
             "-fomit-frame-pointer", "-fno-builtin", "-fno-jump-tables",
             f"-I{ABI}", f"-I{HERE}", *flags, "-c", src, "-o", obj)

    csrc(HERE / "dv_kernel.c", "dv_kernel.o", "-O2")
    for n in ("krow", "krow_matrix"):
        tool("as", HERE / (n + ".s"), "-o", n + ".o")
    for name in ("develop", "color"):
        csrc(HERE / (name + ".c"), name + "59.o", "-O2" if name == "color" else "-Os")
    csrc(HERE / "module.c", "entry.o", f"-DOC={oc}")
    objs = ["entry.o", "dv_kernel.o", "krow.o", "krow_matrix.o", "develop59.o", "color59.o"]

    def link(at, label):
        (out / "link.ld").write_text(
            f"SECTIONS {{ . = {at:#x}; .text : {{ *(.text*) *(.rodata*) . = ALIGN(4); }} "
            ".data : { *(.data*) *(.bss*) *(COMMON) } }\n"
            'ASSERT(SIZEOF(.data) == 0, "non-zero data/bss in E3DV2")\n'
        )
        tool("gcc", "-nostdlib", "-Wl,-T,link.ld,--gc-sections,--relax,-e,_module_init",
             "-o", label + ".elf", *objs, "-lgcc")
        tool("objcopy", "-O", "binary", "-j", ".text", label + ".elf", label + ".bin")
        sym = {s[2]: int(s[0], 16)
               for l in tool("nm", label + ".elf").splitlines()
               if len(s := l.split()) == 3}
        return (out / (label + ".bin")).read_bytes(), sym["_module_init"] - at

    step = 0x01010110
    probe, _ = link(ORIGIN + step, "probe")
    data, init_off = link(ORIGIN, "e3dv2")
    assert len(probe) == len(data) and len(data) % 4 == 0 and len(data) <= 15872

    fix = []
    i = 0
    while i < len(data):
        if probe[i] == data[i]:
            i += 1
            continue
        delta = (struct.unpack_from("<I", probe, i)[0] - struct.unpack_from("<I", data, i)[0]) & 0xFFFFFFFF
        assert delta in (step, (2**32 - step))
        fix.append(i | (0x80000000 if delta != step else 0))
        i += 4

    header = struct.pack(
        "<4sHHHHHHIIIIIIIIII",
        b"E3M2", 3, 56, 2, 1, 1, 0,
        7275, 1, len(data), 64, init_off, ORIGIN, len(fix), 72, 72, 0,
    )
    mod = header + data + struct.pack(f"<{len(fix)}I", *fix)
    assert len(mod) <= 16384
    (out / "E3DV2.MOD").write_bytes(mod)
    print(f"E3DV2.MOD: {len(mod)} B sha256={hashlib.sha256(mod).hexdigest()}")


if __name__ == "__main__":
    build(sys.argv[1] if len(sys.argv) > 1 else "out_e3dv2")
