# Olympus E-300 Custom Firmware (DV2D73-A) — User Manual

## 1. Overview
**DV2D73-A** is a modular custom firmware extension for the **Olympus E-300 (firmware v1.5)**.
It adds an in-camera RAW film/look development queue right on the camera body while keeping your original `.ORF` RAW files completely untouched.

### Key Features
- **In-Camera Film & Look Development Queue**: Shoot in RAW (or RAW+JPEG) and develop queued `.ORF` files into styled JPEGs directly on the E-300 using 57 built-in `.DVP` look recipes (color, monochrome, and optional film grain).
- **Non-Destructive Workflow**: Your original `.ORF` files are always saved by stock firmware without modification.
- **Continuous Burst Support**: Multiple shots taken in continuous drive are tracked concurrently and queued reliably.
- **Modular CF-Card Architecture**: After the one-time host firmware patch, all runtime modules (`E3MAIN.MOD`, `E3BODY.MOD`, `E3DV2.MOD`, `DEVELOP/DVTRACE.MOD`) live on the CF card. Future module updates require **no reflashing**.
- **9-Language Menu Unlock (Optional, Enabled by Default)**: Unlocks all 9 languages already present in the E-300 v1.5 ROM (Japanese, English, German, French, Spanish, Simplified Chinese, Traditional Chinese, Korean, Portuguese) regardless of body region.
- **Multilingual Develop Screen**: Automatically displays the Develop menu in **English**, **Korean**, or **Japanese** based on the camera's language setting (all other languages fall back to English).
- **Lock Mode (`LOCK`) & Deferred Power-Off (`LOCK>OFF`)**: Prevents accidental button presses from cancelling an active queue, and lets you switch the camera OFF to automatically power down once the queue finishes.
- **Auto-Sleep Protection**: Temporarily inhibits camera auto-sleep while developing so long batches are not interrupted (low-battery protection remains active).
- **Auto Date/Time Prompt on Clock Reset**: Automatically opens the stock date/time setup screen once on power-on when the internal clock has been reset (e.g., after battery removal).

---

## 2. Before You Start (Important Safety Notice)
- **Supported Camera**: Olympus E-300 running or updating to official firmware **v1.5**.
- **Official Firmware Required**: This package does **not** include Olympus OEM firmware. You must supply your own official E-300 v1.5 `E0129999.BIN` file (SHA-256: `4ec107f7cc9bbeb04cb378e879627eb65efd7aadb3e0bb38d3d564ae6333dde4`).
- **Battery**: Use a **fully charged battery** during firmware flashing. Never turn off the camera or open the CF card door while updating firmware.
- **Disclaimer**: Custom firmware is used at your own risk.

---

## 3. Installation Guide

### Step 1: Patch Your Official v1.5 Firmware (One-Time Only)
Choose any one of the following patchers included in the release package:

1. **Browser Patcher (Recommended — Windows / macOS / Linux, 100% Offline)**
   - Double-click `patch_e300_73.html` to open it in your web browser.
   - Choose language option:
     - **Unlock all 9 languages (default)** — enables all 9 built-in languages including Korean.
     - **Keep stock region languages** — leaves the camera's original language list unchanged.
   - Drag and drop your official v1.5 `E0129999.BIN` onto the page.
   - Download the patched `E0129999.BIN`.

2. **Windows Drag-and-Drop**
   - Drag your official `E0129999.BIN` onto `PATCH-E300-73.cmd` (requires Python 3).
   - A `DCOLYMP/E0129999.BIN` folder will be created automatically.

3. **Command Line (Windows / macOS / Linux)**
   ```bash
   python3 patch_e300_73.py E0129999.BIN
   # Add --stock-langs to keep stock region language limits
   ```

Expected patched `E0129999.BIN` SHA-256:
- 9-language unlock (default): `c0b9f38ca4f268bfb1bbb77ef910b5367572d4e6d30a819e3c39d07928004f3f`
- Stock region languages: `dcaa207953f5e41e0b92883758896230c55cc52e19cc6c93aefd30c958bfe2ea`

### Step 2: Flash the Patched Firmware (One-Time Only)
1. Format or prepare a reliable CF card and create a folder named `DCOLYMP` in the root directory.
2. Copy the patched `E0129999.BIN` into `DCOLYMP/E0129999.BIN`.
3. Insert the CF card into the E-300 and run the standard Olympus firmware update procedure (hold **OK** while powering ON, or follow the standard E-300 CF update screen).
4. Wait until the camera signals update completion, then turn the camera OFF.
5. **Delete the `DCOLYMP` folder** from the CF card after flashing.

### Step 3: Copy Runtime Modules and Recipes to the CF Card
Copy the following files and folder directly to the **root directory of your CF card**, preserving the folder structure:

```text
CF_CARD_ROOT/
├── E3MAIN.MOD
├── E3BODY.MOD
├── E3DV2.MOD
└── DEVELOP/
    ├── DVTRACE.MOD
    ├── DVFONT.DAT
    ├── DVTILES.DAT
    ├── CATALOG.DAT
    ├── CATINDEX.DAT
    ├── DVICON.DAT
    ├── QUEUEA.DAT
    ├── QUEUEB.DAT
    └── *.DVP  (57 look recipe files)
```

> **Note for Future Updates**: Whenever you update `E3BODY.MOD`, always copy `DEVELOP/DVTRACE.MOD` from the same release together — `E3BODY.MOD` verifies the exact SHA-256 hash of `DEVELOP/DVTRACE.MOD`.

---

## 4. Everyday Usage

### 4.1 Shooting & Automatic Queueing
1. Set your E-300 recording mode to **RAW** or **RAW+JPEG** (`SQ` / `HQ` / `SHQ`).
2. Shoot normally (single shot or continuous burst).
3. Each `.ORF` file is saved untouched by stock firmware and automatically added to the in-camera development queue (unless `QUEUE OFF` is selected).

### 4.2 Opening the Develop Menu
- From **shooting standby**, press the **Delete (Trash / 🗑)** button to open the **Develop** screen.
  *(In Playback mode, the Delete button continues to work normally for erasing photos.)*

#### Screen Examples
| 1. Before Queue (Color Film: `GOLD 200`) | 2. Developing + Lock (B&W Film: `ACROS`) | 3. Completed (Digital: `TEAL ORANGE`) |
| :---: | :---: | :---: |
| ![Before Queue](images/screen_idle_en.png) | ![Developing](images/screen_developing_en.png) | ![Completed](images/screen_done_en.png) |
| Choose Category, Preset, and Grain before shooting. | Shows active file, progress bar, batch counter (`2/4`), and `LOCK` badge. | Shows `DONE`, elapsed time (`00:18`), and total processed count (`4/4`). |
### 4.3 Menu Controls
- **Up / Down**: Move between rows:
  1. **Group**: Select preset category (`STOCK` or film/look groups)
  2. **Preset**: Select look recipe (or special modes: `ORIGINAL`, `QUEUE OFF`)
  3. **Grain**: Select film grain strength
  4. **`LOCK` (bottom-right padlock)**: Appears when photos are queued or developing
- **Left / Right**: Change the selected item on the current row.
- **OK**: Confirm selection / start developing queued photos / toggle `LOCK`.
- **MENU**: Exit the Develop screen (when unlocked).
- **DEL**: Remove a job whose `.ORF` file was deleted (`DEL: REMOVE`), or exit when idle.

### 4.4 Progress & Batch Counter
- **While developing**: The status line displays the current `.ORF` filename, progress bar, and batch counter on the right (e.g., `1/4` → `4/4`).
- **After completion**: Displays **Done**, elapsed time, and the final processed count (e.g., `4/4`) so you can verify how many photos were developed.

### 4.5 Lock Mode (`LOCK`) & Deferred Power-Off (`LOCK>OFF`)
When developing a batch and you want to put the camera down without accidentally cancelling:
1. Press **Down** to highlight the bottom-right **`LOCK`** padlock and press **OK**.
2. While locked:
   - All buttons (Shutter, MENU, DEL, Arrows, etc.) are safely ignored.
   - Press **OK once** at any time to unlock manually.
   - When the queue reaches `0`, **`LOCK` unlocks automatically**.
3. **Auto Power-Off After Queue (`LOCK>OFF`)**:
   - While **`LOCK`** is active, turn the camera's **Power switch OFF**.
   - The badge changes to **`LOCK>OFF`**. The camera finishes the remaining queue and then **powers off automatically**.
   - *(To force an immediate shutdown, switch power ON and OFF again, or unlock with OK.)*

---

## 5. Safe Boot & Reverting to Stock

- **Temporary Stock Boot (Safe Boot)**: Hold the **MENU** button while turning the camera ON. The loader skips all CF card modules and boots the camera as pure stock E-300 v1.5 for that power cycle.
- **Disable Without Reflashing**: Simply remove or rename `E3MAIN.MOD` on your CF card.
- **Revert Firmware Permanently**: Flash your unmodified official E-300 v1.5 `E0129999.BIN` via `DCOLYMP/E0129999.BIN`.

---

## 6. Troubleshooting
- **Develop screen does not open when pressing Delete**:
  - Confirm you are in shooting standby (not Playback mode).
  - Verify `E3MAIN.MOD`, `E3BODY.MOD`, `E3DV2.MOD`, and `DEVELOP/DVTRACE.MOD` are all from the **same** release package and placed in the exact paths above.
  - Make sure you did not hold `MENU` during power-on.
- **Camera boots normally without custom features after a module update**:
  - `E3BODY.MOD` and `DEVELOP/DVTRACE.MOD` must always be updated as a matched pair.
- **A queued photo shows `DEL: REMOVE`**:
  - The original `.ORF` file was removed from the CF card before development. Press **DEL** to clear that entry from the queue.
