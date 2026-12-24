# Developer Build Guide — Olympus E-300 Custom Firmware (DV2D73-A)

This guide explains how to build all **DV2D73-A** runtime modules, the ROM-cave host loader, open-source bitmap fonts, and firmware patchers strictly from this repository.

---

## 1. Prerequisites

1. **MN10300 Bare-Metal Cross-Toolchain (`mn10300-elf`)**
   - Required tools: `mn10300-elf-gcc`, `mn10300-elf-as`, `mn10300-elf-ld`, `mn10300-elf-objcopy`, `mn10300-elf-objdump`, `mn10300-elf-nm`, and `cc1`.
   - Built with standard GNU `binutils` + `gcc` configured for `--target=mn10300-elf --enable-languages=c --without-headers` (reference build uses GCC 16.2.0 / binutils).
   - Point `MN103_TC` to your toolchain prefix directory (the directory containing `bin/` and `libexec/`):
     ```bash
     export MN103_TC=/path/to/mn10300-elf/prefix
     ```
2. **Python 3.10+** (standard library only — zero external Python dependencies).
3. *(Optional — only if regenerating bitmap fonts)* **Host C compiler (`gcc`)** + **FreeType2 development headers** (`libfreetype-dev` / `pkg-config freetype2`).

---

## 2. One-Command Reproducible Build (`build_all.py`)

Build all runtime modules and the ROM-cave resident loader from the repository root:

```bash
python3 build_all.py out_build --tc "$MN103_TC"
```

To also patch a user-supplied official Olympus E-300 v1.5 `E0129999.BIN` in the same step:

```bash
python3 build_all.py out_build --tc "$MN103_TC" --stock-bin /path/to/stock/E0129999.BIN
# Add --stock-langs to keep stock region language restrictions
```

### Expected Reproducible Outputs (DV2D73-A)

| Output File | Size | Expected SHA-256 |
| :--- | ---: | :--- |
| `E3MAIN.MOD` | 4,060 B | `7405e523e0da2a052c4da4b71456be4ea240838049528d7a90f5529532357445` |
| `E3BODY.MOD` | 14,300 B | `df57f261cd7e11e59c5248955224d95ae344e244667a6c05943ad06aa26688ba` |
| `E3DV2.MOD` | 9,172 B | `37c0a0be6c534ed37f7f30b5be7c1e5f2927f68fe36ad043641dfc05f75c1ccf` |
| `DEVELOP/DVTRACE.MOD` | 8,652 B | `f5e49630ad97e65ecf47c69d5aec7be52b04e5435940e81ae6b408b050447899` |
| `DEVELOP/DVFONT.DAT` | 1,920 B | `3af744f945a261f6700c0ec8e1f6640c22f36d6f5010157ffefd7cccdc72dab5` |
| `rom_resident.bin` | 4,388 B | `b51400f1ebb555e6d6235d4f82effa1b82ce103cbeaa1888109fadf0494af858` |

You can also build `E3DV2.MOD` independently:

```bash
MN103_TC="$MN103_TC/bin" python3 e3dv2/build_e3dv2_7275.py out_e3dv2
```

---

## 3. Architecture & Hard Constraints

Before modifying C or assembly code, keep these hardware/runtime invariants in mind:

### 3.1 Binary Size Limits
- **ROM cave (`host_loader/`)**: `<= 4,576 B` (currently `4,388 B`, `188 B` margin) at `0x4039EE00` in E-300 v1.5 ROM.
- **`E3MAIN.MOD` (`e3main/`, E3M2 v3 `kind=3`)**: `<= 8,192 B` (currently `4,060 B`).
- **`E3BODY.MOD` (`e3body/`, E3M2 v3 `kind=4`)**: `<= 16,384 B` total (`<= 15,872 B` code; currently `14,300 B`).
- **`E3DV2.MOD` (`e3dv2/`, E3M2 v3 `kind=2`)**: `<= 16,384 B` total (`<= 15,872 B` code; currently `9,172 B`).
- **`DEVELOP/DVTRACE.MOD` (`e3body/aux_display.c` + aux objects)**: code `<= 13,824 B`, total `<= 15,360 B` (`ICON_AT = 13824` reserves the preset icon cache inside the 16,416 B block).
- **Zero `.data` / `.bss`**: All modules must have `SIZEOF(.data) == 0` (enforced by linker scripts) so they relocate cleanly to any heap address.

### 3.2 `sizeof(App)` & Memory Layout
- `e3body/app.h` enforces `_Static_assert(sizeof(App) == 8080)` (`RAW_JOB_OFFSET = 8080`). Do **not** grow `struct App` beyond `8,080 B`; reuse unused padding or reserved fields if adding small state variables.
- **Stack budget**: The boot path must stay well within the camera's `1,536 B` worker stack (currently `500 B` peak on MN103).

### 3.3 Hash & CRC Pinning (Important!)
- `E3BODY.MOD` embeds the exact **SHA-256** of `DEVELOP/DVTRACE.MOD` (`aux_image.h`) and the exact **CRC32** of `DEVELOP/DVFONT.DAT` (`asset.h`).
- Whenever you modify `aux_display.c`, `jp_captions.h`, `drive_font.h`, or `DVFONT.DAT`, you **must** rebuild via `build_all.py` and deploy `E3BODY.MOD`, `DEVELOP/DVTRACE.MOD`, and `DEVELOP/DVFONT.DAT` together.

### 3.4 Shared Module ABI
- All runtime modules conform to **Module ABI v1** (`abi/ABI-v1.md` and `abi/module_abi_v1.h`, host ABI `72`).

---

## 4. Regenerating Open-Source Bitmap Fonts

All font bitmaps are generated from open-source fonts (`Noto Sans KR`, `Noto Sans Mono`, `Noto Sans Mono Bold` under SIL OFL 1.1; `Droid Sans Fallback` under Apache-2.0):

```bash
gcc -O2 -Wall fonts/gen_open_fonts.c $(pkg-config --cflags --libs freetype2) -o gen_open_fonts
./gen_open_fonts   /path/to/NotoSansKR.ttf   /path/to/DroidSansFallbackFull.ttf   /path/to/NotoSansMono-Regular.ttf   /path/to/NotoSansMono-Bold.ttf   e3body/
```

Then re-run `python3 build_all.py out_build` so `E3BODY.MOD` picks up the updated `DVFONT.DAT` CRC and `DVTRACE.MOD` digest.

---

## 5. Patching Firmware Without a Cross-Compiler

The standalone patchers in `patcher/` apply the pre-built host loader delta (and optional 9-language unlock at `0x401E47F0`) directly to a user-supplied official E-300 v1.5 `E0129999.BIN`:

```bash
python3 patcher/patch_e300_73.py /path/to/stock/E0129999.BIN
```

---

## 6. 한국어 요약 (개발자 참고)
- `MN103_TC` 환경변수에 `mn10300-elf` 크로스 툴체인 경로를 지정한 뒤 `python3 build_all.py out_build` 한 줄로 `E3MAIN.MOD`, `E3BODY.MOD`, `E3DV2.MOD`, `DEVELOP/DVTRACE.MOD`, `rom_resident.bin`을 외부 의존 없이 100% 재현 빌드할 수 있습니다.
- `E3BODY.MOD`는 `DEVELOP/DVTRACE.MOD`의 SHA-256과 `DEVELOP/DVFONT.DAT`의 CRC32를 내부에 고정하므로, UI나 폰트를 수정하면 반드시 세 파일을 함께 교체해야 합니다.
- `struct App` 크기는 `8,080 B`로 고정되어 있으며, 모든 모듈은 `.data`/`.bss`가 0바이트여야 합니다.
