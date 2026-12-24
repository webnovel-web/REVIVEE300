# Olympus E-300 Custom Firmware (`DV2D73-A`)

Modular custom firmware extension for the **Olympus E-300 (v1.5)** that brings **in-camera RAW film/look development**, **57 built-in recipes**, **continuous burst queueing**, **9-language unlock**, and **develop screen lock / auto power-off** directly to the camera body — while keeping original `.ORF` RAW files completely untouched.

| 1. Preset Selection (`GOLD 200`) | 2. Developing + Lock (`ACROS`, `2/4`) | 3. Completed (`TEAL ORANGE`, `4/4`) |
| :---: | :---: | :---: |
| ![Before Queue](docs/images/screen_idle_en.png) | ![Developing](docs/images/screen_developing_en.png) | ![Completed](docs/images/screen_done_en.png) |

---

## Key Features
- **In-Camera Film & Look Development Queue**: Shoot RAW or RAW+JPEG and develop queued `.ORF` photos into styled JPEGs directly on the E-300 with 57 `.DVP` look recipes (color film, monochrome, creative looks, and adjustable film grain).
- **Non-Destructive RAW Workflow**: Original `.ORF` files are always saved unmodified by stock firmware.
- **Concurrent Continuous Burst Queueing**: Multiple shots captured in continuous drive are tracked concurrently and queued without drops.
- **Modular CF-Card Runtime**: After a one-time host firmware patch, all runtime modules (`E3MAIN.MOD`, `E3BODY.MOD`, `E3DV2.MOD`, `DEVELOP/DVTRACE.MOD`) load from the CF card — future updates require **no reflashing**.
- **9-Language Unlock (Default ON, Optional)**: Unlocks all 9 languages already present in the E-300 v1.5 ROM (Japanese, English, German, French, Spanish, Simplified/Traditional Chinese, Korean, Portuguese) regardless of body region.
- **Multilingual Develop UI**: Automatically displays the Develop screen in **English**, **Korean**, or **Japanese** based on camera language (all other languages fall back to English).
- **Lock Mode (`LOCK`) & Deferred Power-Off (`LOCK>OFF`)**: Prevents accidental button presses from cancelling an active batch, auto-unlocks when finished, and lets you flip the Power switch OFF to automatically shut down once development completes.
- **Auto-Sleep Protection**: Temporarily inhibits camera auto-sleep while developing (low-battery protection remains active).
- **Auto Date/Time Prompt on Clock Reset**: Automatically opens the stock date/time setup screen once on power-on if the internal RTC clock was reset (e.g., after battery removal).
- **Safe Boot**: Hold **MENU** while powering ON to boot pure stock E-300 v1.5 for that power cycle.

---

## User Manuals / 사용자 설명서 / ユーザーマニュアル
- **English**: [docs/MANUAL_EN.md](docs/MANUAL_EN.md)
- **한국어**: [docs/MANUAL_KO.md](docs/MANUAL_KO.md)
- **日本語**: [docs/MANUAL_JA.md](docs/MANUAL_JA.md)
- **Offline Interactive HTML Manual** (included in release ZIP): `MANUAL.html`
- **Preset Guides (57 Recipes)**: [EN](docs/PRESETS_EN.md) · [한국어](docs/PRESETS_KO.md) · [日本語](docs/PRESETS_JA.md)

---

## Quick Start (End Users)
1. Download the latest **`DV2D73-A-release.zip`** from the **Releases** page.
2. **One-time firmware patch**: Open `patch_e300_73.html` in any browser (100% offline, Windows/macOS/Linux), drop your own official E-300 v1.5 `E0129999.BIN` (`SHA-256: 4ec107f7...`), and save the patched `E0129999.BIN`.
3. **Flash once**: Copy `DCOLYMP/E0129999.BIN` to your CF card root, run the standard E-300 firmware update, then delete `DCOLYMP/`.
4. **Copy runtime files**: Copy `E3MAIN.MOD`, `E3BODY.MOD`, `E3DV2.MOD`, and the `DEVELOP/` folder to your CF card root.
5. **Develop**: In shooting standby, press the **Delete (🗑)** button to open the Develop menu.

---

## Architecture & Repository Layout

```text
.
├── build_all.py            # Standalone reproducible builder for all modules + ROM resident
├── BUILD.md                # Developer build guide, toolchain setup & ABI/size constraints
├── abi/                    # Module ABI v1 specification & shared C header
├── host_loader/            # ROM-cave resident E3M2 v3 loader (4,388 B)
├── e3main/                 # E3MAIN.MOD (host runtime coordinator, build 7300)
├── e3body/                 # E3BODY.MOD (app/queue/hooks) + DEVELOP/DVTRACE.MOD (UI)
├── e3dv2/                  # E3DV2.MOD (mono-optimized pixel develop kernel, build 7275)
├── fonts/                  # Open-source FreeType2 bitmap font generator (gen_open_fonts.c)
├── patcher/                # Offline HTML/JS & Python firmware patchers + OE container codec
├── docs/                   # End-user manuals (EN/KO/JA + MANUAL.html + LCD screenshots)
└── THIRD-PARTY-NOTICES.txt # Open-source font license attributions (SIL OFL 1.1, Apache-2.0)
```

For full build instructions, `mn10300-elf` toolchain setup, and reproducible SHA-256 hashes, see **[BUILD.md](BUILD.md)**.

---

## Clean-Room Policy & Legal Notice
- **No Olympus OEM firmware (`E0129999.BIN`)** is distributed in this repository or its releases. Users must supply their own official v1.5 firmware and apply the patch locally.
- **No diagnostic modules** or **per-camera calibration files (`DVDEFECT.DAT`)** are included.
- All embedded bitmap fonts are generated exclusively from open-source fonts (**Noto Sans KR / Noto Sans Mono** under SIL OFL 1.1; **Droid Sans Fallback** under Apache-2.0). See [THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt).
- **Disclaimer**: This project is an independent community firmware extension not affiliated with Olympus Corporation / OM Digital Solutions. Flashing custom firmware is done at your own risk.
