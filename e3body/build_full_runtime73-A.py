"""Build DV2D73-A full runtime edition:
- Host ROM E0129999.BIN:
    * Unsigned E3M2 v3 loader (from DV2D72/loader72-A.c, 0 hardcoded hashes, host ABI v72)
    * 9-language (incl. KOR) unlock at 0x401E47F0 ENABLED BY DEFAULT (promoted from 72-A optional)
- E3MAIN.MOD (E3M2 v3, kind=3, build 7300, host ABI v72)
- E3BODY.MOD (E3M2 v3, kind=4, build 7300, with Develop Lock + Deferred Power-Off + Auto-Unlock + Auto-Sleep Inhibit)
- DVTRACE.MOD (with bottom-right padlock LOCK / LOCK>OFF badge, matched digest embedded in E3BODY.MOD)
- E3DV2.MOD  (byte-for-byte hardware-verified mono-updated build 7275, 9,172 B, SHA 37c0a0be...)
- Unpacked CF kit + private ZIP (including OPTIONAL_DIAG/DVREPORT.MOD + pre-allocated blank DVTIME.TXT).

Reads DV2D62/body and DV2D72 sources strictly read-only; writes only into NEW_OUTPUT_DIR.
"""
import argparse
import hashlib
import json
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
D62 = ROOT / 'build/DV2D62'
B62 = D62 / 'body'
D72 = ROOT / 'build/DV2D72'
SRC_A = HERE / 'src-A'
CAND_DV = HERE / 'candidates-A/dv-mono/E3DV2.MOD'
sys.path[:0] = [str(B62), str(ROOT / 'tools')]
from oe_firmware import parse_components, replace_payload, assemble

TC = Path('/home/user/work/emu/tc/prefix')
STOCK_SHA = '4ec107f7cc9bbeb04cb378e879627eb65efd7aadb3e0bb38d3d564ae6333dde4'
CAND_DV_SHA = '37c0a0be6c534ed37f7f30b5be7c1e5f2927f68fe36ad043641dfc05f75c1ccf'
ORIGIN = 0x70086000
BUILD_NO = 7300
SIZE_FLAGS = {
    'app': ['-fno-move-loop-invariants', '-fno-tree-loop-im', '-fno-caller-saves', '-fno-tree-fre', '-fno-reorder-blocks', '-fno-guess-branch-probability', '-fno-tree-coalesce-vars'],
    'develop': ['-fno-move-loop-invariants', '-fno-tree-loop-im', '-fno-inline', '-fno-caller-saves', '-fno-guess-branch-probability'],
    'support': ['-fno-move-loop-invariants', '-fno-tree-dominator-opts', '-fno-tree-loop-im', '-fno-inline', '-fno-caller-saves', '-fno-tree-loop-optimize', '-fno-guess-branch-probability'],
    'directory': ['-fno-tree-dominator-opts', '-fno-tree-loop-im', '-fno-inline', '-fno-tree-coalesce-vars', '-fno-ivopts', '-fno-forward-propagate'],
    'legacy': ['-fno-tree-dominator-opts', '-fno-tree-loop-im', '-fno-caller-saves'],
    'pixels': ['-fno-move-loop-invariants', '-fno-tree-dominator-opts', '-fno-tree-loop-im', '-fno-caller-saves', '-fno-expensive-optimizations', '-fno-guess-branch-probability', '-fno-tree-forwprop', '-fno-reorder-blocks', '-fno-tree-ccp'],
}


def sha(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


def pack_e3m2(kind, build_no, features, code, ws, init_off, fix):
    hdr = struct.pack(
        '<4sHHHHHHIIIIIIIIII',
        b'E3M2', 3, 56, kind, 1, 1, 0,
        build_no, features, len(code), ws, init_off, ORIGIN, len(fix), 72, 72, 0,
    )
    mod = hdr + code + struct.pack(f'<{len(fix)}I', *fix)
    assert len(mod) <= 16384, f'kind={kind} mod {len(mod)} > 16384'
    return mod


def build(out_dir, unlock_all_langs=True):
    out = Path(out_dir).resolve()
    out.mkdir(parents=True, exist_ok=False)

    with tempfile.TemporaryDirectory() as tmp_s:
        w = Path(tmp_s)

        # Overlay directory combining read-only DV2D62/body with DV2D73/src-A overrides
        ov = w / 'body_ov'
        ov.mkdir()
        for f in B62.iterdir():
            if f.is_file():
                (ov / f.name).symlink_to(f)
        for f in ('app.h', 'app.c', 'aux_display.c', 'jp_captions.h', 'drive_font.h'):
            dst = ov / f
            if dst.exists() or dst.is_symlink():
                dst.unlink()
            shutil.copy2(SRC_A / f, dst)

        def tool(name, *args):
            exe = (TC / 'libexec/gcc/mn10300-elf/16.2.0/cc1' if name == 'cc1'
                   else TC / 'bin' / ('mn10300-elf-' + name))
            p = subprocess.run([str(exe), *map(str, args)], cwd=w, capture_output=True)
            if p.returncode:
                raise RuntimeError((p.stderr or p.stdout).decode(errors='replace'))
            return p.stdout

        # 1. Read pre-built DVFONT.DAT + build aux modules (DVTRACE.MOD with padlock UI, DVREPORT.MOD)
        font = (SRC_A / 'DVFONT.DAT').read_bytes()
        (w / 'font.bin').write_bytes(font)
        (w / 'asset.h').write_text('#define FONT_CRC %du\n#define FONT_SIZE %du\n' % (zlib.crc32(font), len(font)))
        import importlib.util as _iu
        _sp = _iu.spec_from_file_location('build_aux73', str(HERE / 'build_aux73-A.py'))
        _ba = _iu.module_from_spec(_sp); _sp.loader.exec_module(_ba)
        build_aux = _ba.build_aux
        aux = build_aux(ov, w, tool)
        report_mod = build_aux(ov, w, tool, True)

        # 2. Build E3BODY.MOD (kind=4, E3M2 v3, build 7300)
        native_calls = []
        body_names = ['module', 'develop', 'color', 'app', 'support', 'services', 'pixels', 'directory', 'legacy']
        for name in body_names:
            src = ov / (name + '.c')
            if src.exists():
                tool('cc1', '-quiet', ('-O2' if name == 'color' else '-Os'), '-Wall', '-Werror',
                     '-ffreestanding', '-ffunction-sections', '-fdata-sections', '-fno-builtin',
                     *SIZE_FLAGS.get(name, []), '-fno-jump-tables', '-fomit-frame-pointer',
                     '-I.', '-I' + ov.as_posix(), src.as_posix(), '-o', name + '.s')
                asm = w / (name + '.s')
            else:
                asm = ov / (name + '.s')

            def preserve_call(m):
                symbol, regs, frame = m.groups()
                label = 'native_call_' + str(len(native_calls))
                mask = sum({'d2': 128, 'd3': 64, 'a2': 32, 'a3': 16}[r] for r in regs.split(',') if r)
                native_calls.append((label, symbol, mask, int(frame)))
                return label + ': .space 7,0xcb'

            source = re.sub(
                r'^\s*call\s+((?:stock_|kernel_)\w+|property_service),\[([^\]]*)\],(\d+)\s*$',
                preserve_call, asm.read_text(), flags=re.M,
            )
            asm = w / (name + '-prepared.s')
            asm.write_text(source)
            tool('as', asm, '-o', name + '.o')

        def link_ld(script, *objects):
            is_mod = str(script).endswith('module.ld')
            tool('ld', '--emit-relocs',
                 *(['--relax', '--gc-sections', '-u', 'dev_module', '-u', '_trial_canary', '-u', '_trial_init']
                   if is_mod else ['--no-relax']),
                 '-T', script, *objects, '-o', 'out.elf')
            tool('objcopy', '-O', 'binary', '-j', '.text', 'out.elf', 'out.bin')
            syms = {s[2]: int(s[0], 16)
                    for line in tool('nm', 'out.elf').decode().splitlines()
                    if len(s := line.split()) == 3}
            return (w / 'out.bin').read_bytes(), syms

        variants = []
        for addr in (ORIGIN, ORIGIN + 0x12340, ORIGIN + 0x23780):
            script = w / 'module.ld'
            script.write_text((B62 / 'module.ld.in').read_text().replace('ORIGIN_ADDRESS', hex(addr)))
            data, ss = link_ld(script, *[n + '.o' for n in body_names])
            rel = tool('objdump', '-r', 'out.elf').decode()
            data = bytearray(data)
            for label, target, mask, frame in native_calls:
                off = ss[label] - addr
                assert data[off:off + 7] == bytes([0xcb]) * 7
                data[off:off + 7] = struct.pack('<BiBB', 0xdd, ss[target] - ss[label], mask, frame)
            variants.append(bytes(data))
            if addr == ORIGIN:
                body_syms = ss
                rel_offs = [int(f[0], 16) for l in rel.splitlines()
                            if len(f := l.split()) == 3 and f[1] in ('R_MN10300_32', 'R_MN10300_PCREL32')]
        rel_offs.extend(body_syms[label] + 1 - ORIGIN for label, *_ in native_calls)
        body_bin = variants[0]
        body_fix = []
        for off in sorted(rel_offs):
            old = struct.unpack_from('<I', body_bin, off)[0]
            new = struct.unpack_from('<I', variants[1], off)[0]
            if old != new:
                delta = (new - old) & 0xFFFFFFFF
                assert delta in (0x12340, (-0x12340) & 0xFFFFFFFF), (off, delta)
                body_fix.append(off | (0x80000000 if delta != 0x12340 else 0))
        for delta, expected in zip((0x12340, 0x23780), variants[1:]):
            trial = bytearray(body_bin)
            for f in body_fix:
                off = f & 0x7FFFFFFF
                val = struct.unpack_from('<I', trial, off)[0]
                val = (val + (-delta if (f >> 31) else delta)) & 0xFFFFFFFF
                struct.pack_into('<I', trial, off, val)
            assert bytes(trial) == expected
        assert len(body_bin) <= 15872, f'E3BODY.MOD code {len(body_bin)} > 15872'
        e3body_mod = pack_e3m2(
            4, BUILD_NO, 0, body_bin,
            body_syms['_trial_canary'] - ORIGIN,
            body_syms['_trial_init'] - ORIGIN,
            body_fix,
        )

        # 3. Build E3MAIN.MOD (kind=3, E3M2 v3, build 7300, host ABI v72)
        tool('gcc', '-Os', '-Wall', '-Wextra', '-Werror', '-ffreestanding',
             '-ffunction-sections', '-fdata-sections', '-fomit-frame-pointer',
             '-fno-builtin', '-fno-jump-tables',
             f'-I{ROOT / "module-abi"}', f'-I{B62}',
             '-c', D72 / 'main_host72-A.c', '-o', 'main_host.o')

        def link_main(at, tag):
            (w / 'main.ld').write_text(
                f'SECTIONS {{ . = {at:#x}; .text : {{ *(.text*) *(.rodata*) . = ALIGN(4); }} '
                '.data : { *(.data*) *(.bss*) *(COMMON) } }\n'
                'ASSERT(SIZEOF(.data) == 0, "data in E3MAIN")\n'
            )
            tool('gcc', '-nostdlib', '-Wl,-T,main.ld,--gc-sections,--relax,-e,_host_start',
                 '-o', tag + '.elf', 'main_host.o', '-lgcc')
            tool('objcopy', '-O', 'binary', '-j', '.text', tag + '.elf', tag + '.bin')
            s = {p[2]: int(p[0], 16)
                 for l in tool('nm', tag + '.elf').decode().splitlines()
                 if len(p := l.split()) == 3}
            return (w / (tag + '.bin')).read_bytes(), s['_host_start'] - at

        step = 0x01010110
        m_probe, _ = link_main(ORIGIN + step, 'mprobe')
        m_data, m_init = link_main(ORIGIN, 'mmain')
        assert len(m_probe) == len(m_data) and len(m_data) <= 8192
        m_fix = []
        i = 0
        while i < len(m_data):
            if m_probe[i] == m_data[i]:
                i += 1
                continue
            delta = (struct.unpack_from('<I', m_probe, i)[0] - struct.unpack_from('<I', m_data, i)[0]) & 0xFFFFFFFF
            assert delta in (step, (2**32 - step))
            m_fix.append(i | (0x80000000 if delta != step else 0))
            i += 4
        e3main_mod = pack_e3m2(3, BUILD_NO, 0, m_data, 0, m_init, m_fix)
        assert len(e3main_mod) <= 8192

        # 4. Use byte-for-byte hardware-verified mono E3DV2.MOD (build 7275, 9,172 B)
        e3dv2_mod = CAND_DV.read_bytes()
        assert len(e3dv2_mod) == 9172 and sha(e3dv2_mod) == CAND_DV_SHA

        # 5. Build ROM cave resident (identical unsigned E3M2 v3 host ABI v72)
        for name in ('boot', 'fetch', 'sha', 'gates'):
            src = B62 / (name + '.c')
            if src.exists():
                tool('cc1', '-quiet', '-Os', '-Wall', '-Werror', '-ffreestanding', '-fno-builtin',
                     '-fno-jump-tables', '-fomit-frame-pointer',
                     *(['-fno-inline'] if name == 'sha' else []),
                     '-I.', '-I' + B62.as_posix(), src.as_posix(), '-o', name + '.s')
                tool('as', w / (name + '.s'), '-o', name + '.o')
            else:
                tool('as', B62 / (name + '.s'), '-o', name + '.o')
        tool('cc1', '-quiet', '-Os', '-Wall', '-Werror', '-ffreestanding', '-fno-builtin',
             '-fno-jump-tables', '-fomit-frame-pointer', '-fno-inline',
             '-I.', '-I' + B62.as_posix(), (D72 / 'loader72-A.c').as_posix(), '-o', 'loader.s')
        tool('as', w / 'loader.s', '-o', 'loader.o')

        res_ld = w / 'resident.ld'
        res_ld.write_text(
            (B62 / 'resident.ld').read_text()
            + 'stock_create = 0x400827a2;\nstock_menu_free = 0x40083055;\nstock_get_event = 0x4005258d;\n'
            + 'stock_nested_draw = 0x4008fe07;\nlookup_resume = 0x40062afc;\nstock_dispatch = 0x400b3943;\n'
            + 'poll_resume = 0x400977cf;\ndispatch_resume = 0x400977d9;\nstock_pair_submit = 0x40055e1c;\n'
            + 'stock_pair_lookup = 0x400bb9a1;\nstock_pair_finish = 0x400aeefc;\nsave_handler_resume = 0x400efca4;\n'
        )
        rom, rs = link_ld(res_ld, 'boot.o', 'loader.o', 'fetch.o', 'sha.o', 'gates.o')
        assert len(rom) <= 4576, f'ROM cave overflow: {len(rom)}'

        # 6. Patch stock E300/E0129999.BIN (with 9-language unlock ENABLED BY DEFAULT in 73!)
        raw_stock = (ROOT.parent / 'E300/E0129999.BIN').read_bytes()
        assert sha(raw_stock) == STOCK_SHA
        stock_comp, = parse_components(raw_stock)
        stock_payload = stock_comp.decoded_payload
        base = 0x40020020
        data = bytearray(stock_payload)

        def branch(site, name, call=False):
            return bytes([0xdd if call else 0xdc]) + struct.pack('<i', rs[name] - site)

        edits = [
            (0x400823a6, bytes.fromhex('cd5818c00c8cdff018'), branch(0x400823a6, '_bc_mount') + bytes([0xcb]) * 4),
            (0x400c6220, bytes.fromhex('92f8060800'), branch(0x400c6220, '_bc_file_gate')),
            (0x400c112c, bytes.fromhex('cd86792008f002'), branch(0x400c112c, '_ml_wait', True) + bytes([0x20, 8])),
            (0x4039ee00, b'\xff' * len(rom), rom),
        ]
        for site, name, old in [
            (0x4010a5e7, 'entry_release', 'dd5e12f4ff8008'),
            (0x4010a655, 'cleanup_reservation', 'dd0d0cf4ff2008'),
            (0x400a2f31, 'dv_clock', 'cd89518010'),
            (0x400b924e, 'dv_picture', '87829a00faca3704'),
            (0x400b463a, 'dv_menu_initial', 'aa01c905cceb01'),
            (0x400b464c, 'dv_menu_poll', 'dd41dff9fff054'),
            (0x400aaad6, 'dv_menu_run', 'ddb39a0000f018'),
            (0x400a2f36, 'dv_key', 'dd57f6fafff054'),
            (0x4005349e, 'dv_post', 'dd13600e008008'),
            (0x400efd07, 'dv_prepare', 'cd4f03300c'),
            (0x400efd26, 'dv_dir', 'cd7204f028'),
            (0x400efd35, 'dv_jpeg_pub', 'cd41053028'),
            (0x400f0fb7, 'dv_publish', 'cdbff23028'),
            (0x400ef3a8, 'dv_orf', 'cddd17301c'),
            (0x400ef400, 'dv_pair', 'cdca1bf010'),
            (0x400f117c, 'dv_pair_dir', 'cd1cf0f028'),
            (0x401097c1, 'dv_worker', '582ca000c814'),
            (0x4010d6c6, 'dv_bind', None),
            (0x400efe83, 'dv_primary', None),
        ]:
            before = (bytes.fromhex(old) if old else
                      b'\xdd' + struct.pack('<iBB', (0x4003b5e1 if name == 'dv_bind' else 0x4003daf4) - site,
                                            0xe0 if name == 'dv_bind' else 0xa0,
                                            68 if name == 'dv_bind' else 12))
            edits.append((site, before, branch(site, name).ljust(len(before), b'\xcb')))
        for site in (0x400b67be, 0x400d8f2d, 0x400b770d, 0x400d1393, 0x400d13ea, 0x400d8f7e, 0x400d9083):
            old = b'\xdd' + struct.pack('<iBB', 0x4005689c - site, 0xe0, 36)
            edits.append((site, old, branch(site, 'dv_shot', True) + bytes([0xe0, 36])))
        edits += [
            (0x40034502, bytes.fromhex('a57f'), bytes.fromhex('a57d')),
            (0x40034517, bytes.fromhex('19add0'), bytes.fromhex('a57ed0')),
            (0x400345bd, bytes.fromhex('2d0040'), bytes.fromhex('2d003f')),
        ]
        if unlock_all_langs:
            edits.append((0x401e47f0, bytes.fromhex('0100100070451e40'), bytes.fromhex('0000100070471e40')))
        for site, old, new in edits:
            off = site - base
            assert len(old) == len(new) and data[off:off + len(old)] == old, hex(site)
            data[off:off + len(old)] = new

        restored = bytearray(data)
        for site, old, _ in edits:
            off = site - base
            restored[off:off + len(old)] = old
        assert bytes(restored) == stock_payload

        firmware = assemble([replace_payload(stock_comp, bytes(data))])
        assert parse_components(firmware)[0].decoded_payload == bytes(data)

        # Save top-level outputs
        (out / 'E0129999.BIN').write_bytes(firmware)
        (out / 'resident.bin').write_bytes(rom)
        (out / 'E3MAIN.MOD').write_bytes(e3main_mod)
        (out / 'E3BODY.MOD').write_bytes(e3body_mod)
        (out / 'E3DV2.MOD').write_bytes(e3dv2_mod)
        (out / 'DVTRACE.MOD').write_bytes(aux)
        (out / 'DVREPORT.MOD').write_bytes(report_mod)

        blank_dvtime = (b' ' * 510 + b'\r\n') * 256
        files = {
            'FIRST-INSTALL-ONLY/DCOLYMP/E0129999.BIN': firmware,
            'CF_ROOT/E3MAIN.MOD': e3main_mod,
            'CF_ROOT/E3BODY.MOD': e3body_mod,
            'CF_ROOT/E3DV2.MOD': e3dv2_mod,
            'CF_ROOT/DEVELOP/DVTRACE.MOD': aux,
            'CF_ROOT/DEVELOP/DVTILES.DAT': (B62 / 'DVTILES.DAT').read_bytes(),
            'CF_ROOT/DEVELOP/DVFONT.DAT': font,
            'OPTIONAL_DIAG/DVREPORT.MOD': report_mod,
            'OPTIONAL_DIAG/DVTIME.TXT': blank_dvtime,
        }
        with zipfile.ZipFile(B62 / 'DV2D62-CF.zip') as z62:
            for n in z62.namelist():
                if n.startswith('DEVELOP/') and (n.endswith('.DVP') or n.endswith('.DAT') or n.endswith('.ICO')):
                    if f'CF_ROOT/{n}' not in files:
                        files[f'CF_ROOT/{n}'] = z62.read(n)
        page = bytearray(2048)
        page[:4] = b'DVQ2'
        struct.pack_into('<I', page, 2044, zlib.crc32(page[:2044]))
        for q in ('A', 'B'):
            files[f'CF_ROOT/DEVELOP/QUEUE{q}.DAT'] = bytes(page)

        zip_path = out / 'DV2D73-A-full-runtime-private.zip'
        with zipfile.ZipFile(zip_path, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
            for k, v in sorted(files.items()):
                zf.writestr(k, v)
        with zipfile.ZipFile(zip_path, 'r') as zf:
            assert zf.testzip() is None

        # Unpack into out/unpacked/ for direct Windows drag-and-drop
        unp = out / 'unpacked'
        with zipfile.ZipFile(zip_path, 'r') as zf:
            zf.extractall(unp)

        manifest = {
            'build': 'DV2D73-A',
            'status': 'offline-built-full-runtime-not-hardware-verified',
            'unlock_all_langs': bool(unlock_all_langs),
            'features': [
                '9-language unlock (0x401E47F0 2B patch) enabled by default',
                'Develop screen Lock (LOCK) + Deferred Power-Off (LOCK>OFF) + Auto-Unlock on Empty',
                'Temporary Auto-Sleep inhibit (0x01000105) while developing/queued + low-battery safe pass (0x01000101)',
                'Hardware-verified mono-updated E3DV2.MOD (build 7275, SHA 37c0a0be...)',
                'Multilingual develop menu UI: JP (0), KR (7), EN (1 & fallback for all other languages)',
            ],
            'stock_sha256': STOCK_SHA,
            'resident_bytes': len(rom),
            'cave_margin_bytes': 4576 - len(rom),
            'oe_bin_sha256': sha(firmware),
            'e3main_bytes': len(e3main_mod),
            'e3main_sha256': sha(e3main_mod),
            'e3body_bytes': len(e3body_mod),
            'e3body_image_bytes': len(body_bin),
            'e3body_relocs': len(body_fix),
            'e3body_sha256': sha(e3body_mod),
            'dvtrace_bytes': len(aux),
            'dvtrace_sha256': sha(aux),
            'e3dv2_bytes': len(e3dv2_mod),
            'e3dv2_sha256': sha(e3dv2_mod),
            'dvreport_bytes': len(report_mod),
            'dvreport_sha256': sha(report_mod),
            'zip_bytes': zip_path.stat().st_size,
            'zip_sha256': sha(zip_path.read_bytes()),
        }
        (out / 'manifest73-A.json').write_text(json.dumps(manifest, indent=2) + '\n')
        print(json.dumps(manifest, indent=2))


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('out_dir')
    ap.add_argument('--stock-langs', action='store_true', help='Disable 9-language unlock (revert to stock region filter)')
    ns = ap.parse_args()
    build(ns.out_dir, unlock_all_langs=not ns.stock_langs)
