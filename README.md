# DS Y Checkpoint

[![Latest Release](https://img.shields.io/github/v/release/YujiSeto/ds-y-checkpoint?style=for-the-badge&color=4c566a)](https://github.com/YujiSeto/ds-y-checkpoint/releases/latest)
[![GitHub Sponsors](https://img.shields.io/badge/Sponsor-GitHub-ea4aaa?style=for-the-badge&logo=githubsponsors&logoColor=white)](https://github.com/sponsors/YujiSeto)
[![Buy Me a Coffee](https://img.shields.io/badge/Buy%20Me%20a%20Coffee-yujiseto-FFDD00?style=for-the-badge&logo=buymeacoffee&logoColor=black)](https://buymeacoffee.com/yujiseto)

**DS Y Checkpoint** is a minimalist Nintendo DS / DSi / 3DS **Save Manager & Integrated Save Editor** designed as the companion app for **[DS Y Launcher](https://yujiseto.github.io/ds-y-launcher/)** on **DSpico** flashcards (also compatible with TWiLight Menu++, R4, and any DLDI flashcart).

- **Instant Saves-Only Boot & 4×3 Icon Grid:** Scans only `.sav` files inside `/roms` (same folder where DSpico writes saves) for near-instant loading, displaying 12 real **32×32 Nintendo DS game icons** at once on the bottom touch screen with lazy backup counting.
- **Clean Menu Modal (`START` or top-right `Menu` button):** Switch **DS Dark / DS Light**, toggle **Saves Only / All ROMs**, rescan `/roms`, or exit cleanly back to **DS Y Launcher**.
- **Integrated Mario Kart DS Save Editor (`AMC*`):** Sprite-powered visual editor with your **actual in-game 32×32 MKDS Emblem** on the top screen, full encryption & CRC-16 verification, and 1-tap unlocks:
  - **Unlock 100% Everything**
  - **All Characters** (+ Dry Bones, Daisy, Waluigi, **R.O.B.**)
  - **All 36 Karts** (every kart for every driver)
  - **All Cups & 150cc Mirror Mode**
  - **Grand Prix: All 32 Gold Trophies (★★★)**
  - **Mission Mode: All 63 Stages Completed (★★★)**
- **Generic Value Search / Patcher:** Search and edit 16-bit or 32-bit values in any DS `.sav` file (with automatic safety backup before every write).
- **Clean Exit to Launcher:** Press **`START`** to return directly to **DS Y Launcher** (`_picoboot.nds`) via Pico Loader's bootstub.

---

## Installation (DSpico / DS Y Launcher)

1. Download **`DSYCheckpoint.nds`** from the [Latest Release](https://github.com/YujiSeto/ds-y-checkpoint/releases/latest).
2. Copy `DSYCheckpoint.nds` into **`/_pico/tools/`** on your microSD card.
3. Open **DS Y Launcher** → tap the **Tools (`🔧`)** icon → launch **DS Y Checkpoint**!

*(For Pokémon Gen 1–5 saves, we recommend placing **[PKTool.nds](https://github.com/pioacosta/PKTool/releases/latest)** alongside `DSYCheckpoint.nds` inside `/_pico/tools/`.)*

---

## Controls

| Input | Action |
|---|---|
| **D-Pad / Stylus** | Navigate games, menus, backup slots, and editor options |
| **L / R** | Page jump in game list · `±100` in Value Search |
| **A / Tap** | Open game · Toggle editor option · Confirm action |
| **B** | Go back / Cancel |
| **Y** | **Quick Backup** from the icon grid · Save changes in Mario Kart DS Editor or Value Search (auto-creates safety backup) |
| **X** | **Delete Save (`.sav`)** from the icon grid (with confirmation) · Delete selected backup slot · Toggle `16-bit` / `32-bit` in Value Search |
| **SELECT** | Toggle **DS Dark / DS Light** theme live |
| **START** | Open / close **Menu** (Appearance, Saves Only / All ROMs, Rescan, Exit to Launcher) |

---

## Building from Source

```bash
# Build DSYCheckpoint.nds using BlocksDS Docker
docker run --rm -v "$PWD":/work -w /work skylyrac/blocksds:slim-v1.16.0 make -j4

# Run Mario Kart DS crypto/CRC & ValueSearch host unit tests
g++ -std=c++17 -Wall -Wextra -O2 -Isource tests/test_mkds.cpp source/editors/MkdsSave.cpp -o tests/test_mkds && ./tests/test_mkds
```

---

## Support the Project

- 💖 **[GitHub Sponsors — @YujiSeto](https://github.com/sponsors/YujiSeto)**
- ☕ **[Buy Me a Coffee — buymeacoffee.com/yujiseto](https://buymeacoffee.com/yujiseto)**

---

## Credits & License

Licensed under the **MIT License** (see [LICENSE](LICENSE)).

- **DS Y Checkpoint:** [@YujiSeto](https://github.com/YujiSeto)
- **Mario Kart DS Save Format & Crypto Reference:** [XorTroll/mkds-re](https://github.com/XorTroll/mkds-re) *(MIT License)*
- **Toolchain:** [BlocksDS](https://blocksds.skylyrac.net/)
