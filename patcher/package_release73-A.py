'''Package DV2D73-A 1st Public Release Candidate (NO OEM BIN, NO diagnostic modules).

Structure of release-73-A/unpacked/ and DV2D73-A-release.zip:
  patch_e300_73.py      <- Standalone zero-dependency Python 3 firmware patcher (at root)
  PATCH-E300-73.cmd     <- Windows drag-and-drop / CLI helper for patch_e300_73.py (at root)
  README.txt            <- Install & usage guide (at root)
  E3MAIN.MOD            <- CF root
  E3BODY.MOD            <- CF root
  E3DV2.MOD             <- CF root (hardware-verified build 7275)
  DEVELOP/              <- Preserved CF directory structure (DVTRACE.MOD, DVFONT.DAT,
                           DVTILES.DAT, CATALOG.DAT, CATINDEX.DAT, DVICON.DAT,
                           QUEUEA.DAT, QUEUEB.DAT, *.DVP recipes)
Strictly excluded: E0129999.BIN, DVREPORT.MOD, DVTIME.TXT.
'''
import base64
import hashlib
import json
import shutil
import subprocess
import sys
import tempfile
import zipfile
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
FULL = HERE / 'results/full-runtime-73-A'
OUT = HERE / 'results/release-73-A'
STOCK_BIN = ROOT.parent / 'E300/E0129999.BIN'
sys.path.insert(0, str(ROOT / 'tools'))
from oe_firmware import parse_components

STOCK_SHA = '4ec107f7cc9bbeb04cb378e879627eb65efd7aadb3e0bb38d3d564ae6333dde4'
OUT_ALL_SHA = 'c0b9f38ca4f268bfb1bbb77ef910b5367572d4e6d30a819e3c39d07928004f3f'
OUT_STK_SHA = 'dcaa207953f5e41e0b92883758896230c55cc52e19cc6c93aefd30c958bfe2ea'
BASE_VA = 0x40020020


def sha(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


def extract_diff_runs(stock_payload: bytes, target_payload: bytes):
    assert len(stock_payload) == len(target_payload)
    runs = []
    i, n = 0, len(stock_payload)
    while i < n:
        if stock_payload[i] == target_payload[i]:
            i += 1
            continue
        start = i
        while i < n and stock_payload[i] != target_payload[i]:
            i += 1
        runs.append((start, target_payload[start:i]))
    return runs


def generate_patcher(stock_payload: bytes, target_payload: bytes) -> str:
    runs = extract_diff_runs(stock_payload, target_payload)
    lang_offs = {0x401E47F0 - BASE_VA, 0x401E47F5 - BASE_VA}
    core_runs = [(off, bs) for off, bs in runs if off not in lang_offs]
    lang_runs = [(off, bs) for off, bs in runs if off in lang_offs]
    assert len(lang_runs) == 2, lang_runs

    blob = json.dumps({
        'core': [[off, base64.b64encode(bs).decode('ascii')] for off, bs in core_runs],
        'lang': [[off, base64.b64encode(bs).decode('ascii')] for off, bs in lang_runs],
    }).encode('utf-8')
    blob_b64 = base64.b64encode(zlib.compress(blob, 9)).decode('ascii')

    oe_src = (ROOT / 'tools/oe_firmware.py').read_text(encoding='utf-8').replace('from __future__ import annotations\n', '')
    for marker in ("\nif __name__ == '__main__':", '\nif __name__ == "__main__":'):
        if marker in oe_src:
            oe_src = oe_src.split(marker)[0]

    lines = [
        '#!/usr/bin/env python3',
        '# Olympus E-300 1.5 Custom Firmware Patcher (DV2D73-A, 1st Release Package)',
        '# Zero external dependencies (Python 3 stdlib only). Contains NO OEM bytes.',
        'from __future__ import annotations',
        'import argparse',
        'import base64',
        'import hashlib',
        'import json',
        'import sys',
        'import zlib',
        'from pathlib import Path',
        '',
        f'STOCK_SHA256 = "{STOCK_SHA}"',
        f'EXPECT_ALL_LANGS_SHA256 = "{OUT_ALL_SHA}"',
        f'EXPECT_STOCK_LANGS_SHA256 = "{OUT_STK_SHA}"',
        f'PATCH_BLOB_ZLIB_B64 = "{blob_b64}"',
        '',
        '# --- Embedded Olympus OE Firmware Container Codec (stdlib only) ---',
        oe_src,
        '# --- End Embedded OE Codec ---',
        '',
        'def main() -> int:',
        '    ap = argparse.ArgumentParser(description="Patch stock Olympus E-300 v1.5 E0129999.BIN to DV2D73-A host.")',
        '    ap.add_argument("stock_bin", type=Path, help="Path to stock E-300 v1.5 E0129999.BIN")',
        '    ap.add_argument("out_dir", nargs="?", type=Path, default=Path("."), help="Output directory (creates DCOLYMP/E0129999.BIN)")',
        '    ap.add_argument("--stock-langs", action="store_true", help="Keep stock region language filter (disable 9-language unlock)")',
        '    args = ap.parse_args()',
        '',
        '    if not args.stock_bin.is_file():',
        '        print(f"[ERROR] File not found: {args.stock_bin}", file=sys.stderr)',
        '        return 1',
        '',
        '    raw = args.stock_bin.read_bytes()',
        '    got_sha = hashlib.sha256(raw).hexdigest()',
        '    if got_sha != STOCK_SHA256:',
        '        print("[ERROR] Input file is NOT stock Olympus E-300 v1.5 E0129999.BIN.", file=sys.stderr)',
        '        print(f"  Expected SHA-256: {STOCK_SHA256}", file=sys.stderr)',
        '        print(f"  Actual   SHA-256: {got_sha}", file=sys.stderr)',
        '        return 2',
        '',
        '    comps = parse_components(raw)',
        '    if len(comps) != 1:',
        '        print(f"[ERROR] Unexpected component count: {len(comps)}", file=sys.stderr)',
        '        return 3',
        '    comp = comps[0]',
        '    payload = bytearray(comp.decoded_payload)',
        '',
        '    patch_data = json.loads(zlib.decompress(base64.b64decode(PATCH_BLOB_ZLIB_B64)).decode("utf-8"))',
        '    for off, bs_b64 in patch_data["core"]:',
        '        bs = base64.b64decode(bs_b64)',
        '        payload[off:off + len(bs)] = bs',
        '    if not args.stock_langs:',
        '        for off, bs_b64 in patch_data["lang"]:',
        '            bs = base64.b64decode(bs_b64)',
        '            payload[off:off + len(bs)] = bs',
        '',
        '    patched = assemble([replace_payload(comp, bytes(payload))])',
        '    out_sha = hashlib.sha256(patched).hexdigest()',
        '    expect_sha = EXPECT_STOCK_LANGS_SHA256 if args.stock_langs else EXPECT_ALL_LANGS_SHA256',
        '    if out_sha != expect_sha:',
        '        print(f"[ERROR] Output SHA-256 mismatch: {out_sha} != {expect_sha}", file=sys.stderr)',
        '        return 4',
        '',
        '    out_bin = args.out_dir / "DCOLYMP" / "E0129999.BIN"',
        '    out_bin.parent.mkdir(parents=True, exist_ok=True)',
        '    out_bin.write_bytes(patched)',
        '    mode_str = "stock region languages" if args.stock_langs else "9 languages unlocked (incl. KOR)"',
        '    print(f"[OK] Patched E-300 v1.5 -> DV2D73-A ({mode_str})")',
        '    print(f"     Output : {out_bin.resolve()}")',
        '    print(f"     SHA-256: {out_sha}")',
        '    return 0',
        '',
        'if __name__ == "__main__":',
        '    raise SystemExit(main())',
        '',
    ]
    return '\n'.join(lines)


def generate_html_patcher(stock_payload: bytes, target_payload: bytes) -> str:
    runs = extract_diff_runs(stock_payload, target_payload)
    lang_offs = {0x401E47F0 - BASE_VA, 0x401E47F5 - BASE_VA}
    core_runs = [[off, base64.b64encode(bs).decode('ascii')] for off, bs in runs if off not in lang_offs]
    lang_runs = [[off, base64.b64encode(bs).decode('ascii')] for off, bs in runs if off in lang_offs]
    patch_json = json.dumps({'core': core_runs, 'lang': lang_runs}, separators=(',', ':'))

    return f"""<!DOCTYPE html>
<html lang="ko">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Olympus E-300 v1.5 Patcher — DV2D73-A</title>
<style>
  :root {{ --bg:#0f1115; --card:#171a21; --border:#2a2f3a; --fg:#e8ecf1; --muted:#9aa3b2; --acc:#4f8cff; --ok:#2ecc71; --err:#ff5c5c; }}
  * {{ box-sizing:border-box; }}
  body {{ margin:0; padding:24px; font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,"Noto Sans KR",sans-serif; background:var(--bg); color:var(--fg); line-height:1.5; }}
  .wrap {{ max-width:680px; margin:0 auto; background:var(--card); border:1px solid var(--border); border-radius:14px; padding:24px; }}
  h1 {{ margin:0 0 6px; font-size:20px; }}
  .sub {{ margin:0 0 18px; color:var(--muted); font-size:13px; }}
  .drop {{ border:2px dashed var(--border); border-radius:12px; padding:28px 18px; text-align:center; cursor:pointer; transition:.15s; background:#12151b; }}
  .drop.drag, .drop:hover {{ border-color:var(--acc); background:#141a26; }}
  .drop strong {{ display:block; font-size:15px; margin-bottom:6px; }}
  .drop span {{ color:var(--muted); font-size:12.5px; }}
  .opt {{ margin:16px 0; padding:12px 14px; background:#12151b; border:1px solid var(--border); border-radius:10px; font-size:13.5px; display:flex; align-items:center; gap:10px; }}
  .opt input {{ width:16px; height:16px; accent-color:var(--acc); }}
  .log {{ margin-top:16px; padding:14px; border-radius:10px; background:#0c0e13; border:1px solid var(--border); font-family:ui-monospace,SFMono-Regular,Consolas,monospace; font-size:12px; white-space:pre-wrap; word-break:break-all; min-height:76px; color:var(--muted); }}
  .log.ok {{ border-color:var(--ok); color:#d8fbe6; }}
  .log.err {{ border-color:var(--err); color:#ffd4d4; }}
  .btn {{ margin-top:14px; width:100%; padding:12px; border:0; border-radius:10px; font-size:14px; font-weight:600; cursor:pointer; background:var(--acc); color:#fff; display:none; }}
  .btn:hover {{ filter:brightness(1.08); }}
  .note {{ margin-top:18px; font-size:12.5px; color:var(--muted); border-top:1px solid var(--border); padding-top:14px; }}
  code {{ background:#222733; padding:1px 5px; border-radius:4px; color:#d8e3f8; }}
</style>
</head>
<body>
<div class="wrap">
  <h1>Olympus E-300 v1.5 Firmware Patcher (DV2D73-A)</h1>
  <p class="sub">100% 오프라인 로컬 패처 · Windows / macOS / Linux 공용 · OEM 펌웨어 미포함 (파일은 외부로 전송되지 않습니다)</p>

  <label class="drop" id="drop">
    <strong>순정 E-300 v1.5 <code>E0129999.BIN</code> 파일을 여기에 끌어다 놓거나 클릭하세요</strong>
    <span>Drop or select stock E-300 v1.5 E0129999.BIN (3,670,016 bytes)</span>
    <input type="file" id="file" accept=".bin,.BIN" hidden>
  </label>

  <label class="opt">
    <input type="checkbox" id="unlockLangs" checked>
    <span><b>9개 언어 전체 해금 (한국어 포함)</b> — Unlock all 9 built-in languages (incl. Korean)</span>
  </label>

  <div class="log" id="log">대기 중... 순정 E-300 v1.5 E0129999.BIN을 선택하면 즉시 SHA-256을 검증하고 패치합니다.</div>
  <button class="btn" id="dlBtn">패치된 E0129999.BIN 다운로드</button>

  <div class="note">
    <b>적용 방법 (최초 1회 플래싱)</b><br>
    1. 다운로드한 <code>E0129999.BIN</code>을 CF 카드의 <code>DCOLYMP/E0129999.BIN</code> 위치에 넣고 1회 펌웨어 업데이트를 진행합니다.<br>
    2. 플래싱 완료 후 <code>DCOLYMP/</code> 폴더를 삭제하고, 배포 패키지의 <code>E3MAIN.MOD</code>, <code>E3BODY.MOD</code>, <code>E3DV2.MOD</code>, <code>DEVELOP/</code>를 CF 루트에 복사합니다.<br>
    3. 이후 모듈 업데이트는 재플래싱 없이 CF 파일 교체만으로 가능합니다.
  </div>
</div>

<script>
const STOCK_SHA = "{STOCK_SHA}";
const EXPECT_ALL_SHA = "{OUT_ALL_SHA}";
const EXPECT_STK_SHA = "{OUT_STK_SHA}";
const PATCH_DATA = {patch_json};
const DECODE_ORDER = [1,3,0,2,6,4,7,5,11,10,9,8,13,14,12,15];

/* Pure-JS SHA-256 (works offline on file:// without crypto.subtle) */
function sha256Hex(bytes) {{
  const K = new Uint32Array([
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
  ]);
  const H = new Uint32Array([0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19]);
  const len = bytes.length;
  const total = ((len + 9 + 63) & ~63);
  const buf = new Uint8Array(total);
  buf.set(bytes);
  buf[len] = 0x80;
  const dv = new DataView(buf.buffer);
  dv.setUint32(total - 8, Math.floor(len / 0x20000000), false);
  dv.setUint32(total - 4, (len << 3) >>> 0, false);
  const W = new Uint32Array(64);
  for (let off = 0; off < total; off += 64) {{
    for (let i = 0; i < 16; i++) W[i] = dv.getUint32(off + i * 4, false);
    for (let i = 16; i < 64; i++) {{
      const s0 = ((W[i-15]>>>7)|(W[i-15]<<25)) ^ ((W[i-15]>>>18)|(W[i-15]<<14)) ^ (W[i-15]>>>3);
      const s1 = ((W[i-2]>>>17)|(W[i-2]<<15)) ^ ((W[i-2]>>>19)|(W[i-2]<<13)) ^ (W[i-2]>>>10);
      W[i] = (W[i-16] + s0 + W[i-7] + s1) >>> 0;
    }}
    let [a,b,c,d,e,f,g,h] = H;
    for (let i = 0; i < 64; i++) {{
      const S1 = ((e>>>6)|(e<<26)) ^ ((e>>>11)|(e<<21)) ^ ((e>>>25)|(e<<7));
      const ch = (e & f) ^ ((~e) & g);
      const t1 = (h + S1 + ch + K[i] + W[i]) >>> 0;
      const S0 = ((a>>>2)|(a<<30)) ^ ((a>>>13)|(a<<19)) ^ ((a>>>22)|(a<<10));
      const maj = (a & b) ^ (a & c) ^ (b & c);
      const t2 = (S0 + maj) >>> 0;
      h = g; g = f; f = e; e = (d + t1) >>> 0;
      d = c; c = b; b = a; a = (t1 + t2) >>> 0;
    }}
    H[0]=(H[0]+a)>>>0; H[1]=(H[1]+b)>>>0; H[2]=(H[2]+c)>>>0; H[3]=(H[3]+d)>>>0;
    H[4]=(H[4]+e)>>>0; H[5]=(H[5]+f)>>>0; H[6]=(H[6]+g)>>>0; H[7]=(H[7]+h)>>>0;
  }}
  return Array.from(H, x => x.toString(16).padStart(8, '0')).join('');
}}

function b64ToBytes(b64) {{
  const bin = atob(b64);
  const out = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; i++) out[i] = bin.charCodeAt(i);
  return out;
}}

function checksum32(u8) {{
  const dv = new DataView(u8.buffer, u8.byteOffset, u8.byteLength);
  let sum = 0;
  for (let i = 0; i < u8.length; i += 4) sum = (sum + dv.getUint32(i, true)) >>> 0;
  return sum >>> 0;
}}

function patchFirmware(rawBytes, unlockAllLangs) {{
  const inSha = sha256Hex(rawBytes);
  if (inSha !== STOCK_SHA) {{
    throw new Error("순정 Olympus E-300 v1.5 E0129999.BIN이 아닙니다.\\nExpected: " + STOCK_SHA + "\\nActual  : " + inSha);
  }}
  const dv = new DataView(rawBytes.buffer, rawBytes.byteOffset, rawBytes.byteLength);
  if (rawBytes[0] !== 0x4f || rawBytes[1] !== 0x45) throw new Error("Invalid OE signature");
  const payloadSize = dv.getUint32(12, true);
  if (32 + payloadSize + 32 !== rawBytes.length) throw new Error("Unexpected OE size");

  const header = rawBytes.slice(0, 32);
  const encoded = rawBytes.subarray(32, 32 + payloadSize);
  const trailer = rawBytes.slice(32 + payloadSize, 32 + payloadSize + 32);

  /* Decode scrambled payload */
  const decoded = new Uint8Array(payloadSize);
  for (let b = 0; b < payloadSize; b += 16) {{
    for (let oi = 0; oi < 16; oi++) decoded[b + oi] = encoded[b + DECODE_ORDER[oi]] ^ 0xff;
  }}
  if (((checksum32(header) + checksum32(decoded) + checksum32(trailer)) >>> 0) !== 0) {{
    throw new Error("Input container checksum mismatch");
  }}

  /* Apply DV2D73-A core + optional 9-language unlock patches */
  for (const [off, b64] of PATCH_DATA.core) decoded.set(b64ToBytes(b64), off);
  if (unlockAllLangs) {{
    for (const [off, b64] of PATCH_DATA.lang) decoded.set(b64ToBytes(b64), off);
  }}

  /* Recompute trailer additive checksum */
  trailer[28] = trailer[29] = trailer[30] = trailer[31] = 0;
  const csum = (-(checksum32(header) + checksum32(decoded) + checksum32(trailer))) >>> 0;
  new DataView(trailer.buffer).setUint32(28, csum, true);

  /* Re-encode scrambled payload */
  const out = new Uint8Array(rawBytes.length);
  out.set(header, 0);
  for (let b = 0; b < payloadSize; b += 16) {{
    for (let ii = 0; ii < 16; ii++) out[32 + b + DECODE_ORDER[ii]] = decoded[b + ii] ^ 0xff;
  }}
  out.set(trailer, 32 + payloadSize);

  const outSha = sha256Hex(out);
  const expect = unlockAllLangs ? EXPECT_ALL_SHA : EXPECT_STK_SHA;
  if (outSha !== expect) throw new Error("Output SHA-256 mismatch: " + outSha + " != " + expect);
  return {{ bytes: out, outSha }};
}}

/* UI Wiring (skipped when loaded in Node.js for automated testing) */
if (typeof document !== "undefined") {{
  const drop = document.getElementById("drop");
  const fileIn = document.getElementById("file");
  const chk = document.getElementById("unlockLangs");
  const log = document.getElementById("log");
  const dlBtn = document.getElementById("dlBtn");
  let lastRaw = null, lastOut = null;

  function run() {{
    if (!lastRaw) return;
    dlBtn.style.display = "none";
    log.className = "log";
    log.textContent = "SHA-256 검증 및 패치 중...";
    setTimeout(() => {{
      try {{
        const res = patchFirmware(lastRaw, chk.checked);
        lastOut = res.bytes;
        const mode = chk.checked ? "9개 언어 해금 (한국어 포함)" : "순정 지역 언어 유지";
        log.className = "log ok";
        log.textContent = "[OK] 패치 및 SHA-256 검증 완료 (" + mode + ")\\n"
          + "크기   : " + res.bytes.length.toLocaleString() + " bytes\\n"
          + "SHA-256: " + res.outSha;
        dlBtn.style.display = "block";
      }} catch (e) {{
        lastOut = null;
        log.className = "log err";
        log.textContent = "[ERROR] " + e.message;
      }}
    }}, 20);
  }}

  function handleFile(f) {{
    if (!f) return;
    const reader = new FileReader();
    reader.onload = () => {{ lastRaw = new Uint8Array(reader.result); run(); }};
    reader.readAsArrayBuffer(f);
  }}

  fileIn.addEventListener("change", () => handleFile(fileIn.files[0]));
  chk.addEventListener("change", run);
  drop.addEventListener("dragover", e => {{ e.preventDefault(); drop.classList.add("drag"); }});
  drop.addEventListener("dragleave", () => drop.classList.remove("drag"));
  drop.addEventListener("drop", e => {{ e.preventDefault(); drop.classList.remove("drag"); handleFile(e.dataTransfer.files[0]); }});
  dlBtn.addEventListener("click", () => {{
    if (!lastOut) return;
    const a = document.createElement("a");
    a.href = URL.createObjectURL(new Blob([lastOut], {{ type: "application/octet-stream" }}));
    a.download = "E0129999.BIN";
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 5000);
  }});
}}
</script>
</body>
</html>
"""

def main():
    raw_stock = STOCK_BIN.read_bytes()
    assert sha(raw_stock) == STOCK_SHA
    raw_73 = (FULL / 'E0129999.BIN').read_bytes()
    assert sha(raw_73) == OUT_ALL_SHA

    stock_payload = parse_components(raw_stock)[0].decoded_payload
    target_payload = parse_components(raw_73)[0].decoded_payload

    if OUT.exists():
        shutil.rmtree(OUT)
    unp = OUT / 'unpacked'
    unp.mkdir(parents=True)

    patcher_path = unp / 'patch_e300_73.py'
    patcher_path.write_text(generate_patcher(stock_payload, target_payload), encoding='utf-8')
    patcher_path.chmod(0o755)

    html_path = unp / 'patch_e300_73.html'
    html_path.write_text(generate_html_patcher(stock_payload, target_payload), encoding='utf-8')

    (unp / 'PATCH-E300-73.cmd').write_text(
        '@echo off\r\n'
        'setlocal\r\n'
        'if "%~1"=="" (\r\n'
        '  echo Drag and drop your stock E-300 v1.5 E0129999.BIN onto this file,\r\n'
        '  echo or run: python patch_e300_73.py ^<stock_E0129999.BIN^>\r\n'
        '  pause\r\n'
        '  exit /b 1\r\n'
        ')\r\n'
        'python "%~dp0patch_e300_73.py" "%~1" "%~dp0"\r\n'
        'pause\r\n',
        encoding='ascii',
    )

    (unp / 'README.txt').write_text(
        'Olympus E-300 v1.5 Custom Firmware - DV2D73-A (1st Release Package)\r\n'
        '===================================================================\r\n\r\n'
        '[1. First-Time Host Firmware Patch (One-Time Only)]\r\n'
        '  - This package does NOT include Olympus OEM firmware.\r\n'
        '  - Prepare your own stock E-300 v1.5 E0129999.BIN (SHA-256: 4ec107f7...).\r\n'
        '  - Browser (Windows/macOS/Linux): Open patch_e300_73.html and drop stock E0129999.BIN\r\n  - Windows CLI/Drag-Drop: Drop stock E0129999.BIN onto PATCH-E300-73.cmd\r\n'
        '  - CLI    : python patch_e300_73.py <stock_E0129999.BIN>\r\n'
        '             (add --stock-langs to keep stock region language limits)\r\n'
        '  - Copy the generated DCOLYMP/ folder to your CF card root and flash once.\r\n'
        '  - After flashing, remove DCOLYMP/ from the CF card.\r\n\r\n'
        '[2. CF Card Files (Keep Directory Structure)]\r\n'
        '  Copy the following files/folders directly to your CF card root:\r\n'
        '    - E3MAIN.MOD\r\n'
        '    - E3BODY.MOD\r\n'
        '    - E3DV2.MOD\r\n'
        '    - DEVELOP/  (DVTRACE.MOD, DVFONT.DAT, DVTILES.DAT, CATALOG.DAT,\r\n'
        '                 CATINDEX.DAT, DVICON.DAT, QUEUEA.DAT, QUEUEB.DAT, *.DVP)\r\n\r\n'
        '[3. Features in DV2D73-A]\r\n'
        '  - Modular CF runtime (future module updates require NO reflashing)\r\n'
        '  - All 9 built-in languages unlocked by default (incl. Korean)\r\n'
        '  - Develop screen Lock (LOCK) + Deferred Power-Off (LOCK>OFF) + Auto-Unlock on 0\r\n'
        '  - Auto-Sleep temporarily inhibited while developing (low-battery safe)\r\n'
        '  - Updated mono-optimized E3DV2.MOD (build 7275)\r\n',
        encoding='utf-8',
    )

    cf_src = FULL / 'unpacked/CF_ROOT'
    for item in sorted(cf_src.rglob('*')):
        rel = item.relative_to(cf_src)
        if item.name.upper() in ('DVREPORT.MOD', 'DVTIME.TXT', 'E0129999.BIN'):
            continue
        dst = unp / rel
        if item.is_dir():
            dst.mkdir(parents=True, exist_ok=True)
        else:
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(item, dst)

    all_files = sorted(p for p in unp.rglob('*') if p.is_file())
    for p in all_files:
        assert p.name.upper() not in ('E0129999.BIN', 'DVREPORT.MOD', 'DVTIME.TXT'), f'forbidden file: {p}'

    with tempfile.TemporaryDirectory() as td:
        td_p = Path(td)
        subprocess.run(['python3', str(patcher_path), str(STOCK_BIN), str(td_p / 'all')], check=True)
        assert sha((td_p / 'all/DCOLYMP/E0129999.BIN').read_bytes()) == OUT_ALL_SHA
        subprocess.run(['python3', str(patcher_path), '--stock-langs', str(STOCK_BIN), str(td_p / 'stk')], check=True)
        assert sha((td_p / 'stk/DCOLYMP/E0129999.BIN').read_bytes()) == OUT_STK_SHA

    zip_path = OUT / 'DV2D73-A-release.zip'
    with zipfile.ZipFile(zip_path, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for p in all_files:
            zf.write(p, p.relative_to(unp).as_posix())
    with zipfile.ZipFile(zip_path, 'r') as zf:
        assert zf.testzip() is None
        znames = zf.namelist()
        assert not any(n.upper().endswith(('E0129999.BIN', 'DVREPORT.MOD', 'DVTIME.TXT')) for n in znames)

    dvp_count = sum(1 for p in all_files if p.suffix.upper() == '.DVP')
    manifest = {
        'release': 'DV2D73-A-v1.0-rc1',
        'oem_bin_included': False,
        'diagnostic_modules_included': False,
        'patcher_bytes': patcher_path.stat().st_size,
        'patcher_sha256': sha(patcher_path.read_bytes()),
        'patcher_verified_all_langs_sha256': OUT_ALL_SHA,
        'patcher_verified_stock_langs_sha256': OUT_STK_SHA,
        'total_files': len(all_files),
        'dvp_recipe_count': dvp_count,
        'root_files': sorted(p.name for p in unp.iterdir() if p.is_file()),
        'zip_path': str(zip_path.relative_to(ROOT)),
        'zip_bytes': zip_path.stat().st_size,
        'zip_sha256': sha(zip_path.read_bytes()),
    }
    (OUT / 'manifest-release-73-A.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print(json.dumps(manifest, indent=2))


if __name__ == '__main__':
    main()
