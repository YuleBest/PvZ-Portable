# PvZ-Portable-Cheat

<div align="center">
  <img src="icon-readme.png" alt="PvZ-Portable-Cheat" width="450">
</div>

**English** | [简体中文](README.md)

**PvZ-Portable-Cheat** is a cheat-enhanced fork of [PvZ-Portable](https://github.com/wszqkzqk/PvZ-Portable), the community C++20 rewrite of *Plants vs. Zombies: Game of the Year Edition*. On top of the complete cross-platform game it adds a ready-to-use **cheat toolkit, overlays, AI lineup recommendation and save sync**.

None of these features require a `-cheat` flag or a `PVZ_DEBUG` build — they work in the normal release builds.

📦 **Prebuilt binaries:** Windows, Linux, macOS, Android and iOS packages are on the [Releases](https://github.com/YuleBest/PvZ-Portable-Cheat/releases) page.

> **Important**
> - **Game assets required:** This repository contains no assets owned by PopCap Games or Electronic Arts (graphics, audio, fonts). To run the game you must supply `main.pak` and the `properties/` folder from a legally purchased copy of *Plants vs. Zombies: Game of the Year Edition* ([Steam](https://store.steampowered.com/app/3590/Plants_vs_Zombies_GOTY_Edition/) / [EA](https://www.ea.com/games/plants-vs-zombies/plants-vs-zombies)).
> - **Provenance:** The engine is the upstream clean-room reimplementation, hand-written from publicly available community research ([PvZ Wiki](https://wiki.pvz1.com/doku.php?id=home), [PvZ Tools](https://pvz.tools/memory/)), with no code derived from the original binary. This fork only adds features and does not change that.
> - **Non-commercial, educational:** This project exists for education, focused on portability, engine modernization and multi-architecture compatibility. It is not affiliated with, endorsed by, or supported by PopCap Games or Electronic Arts.

---

## Cheat Features

Everything can be controlled two ways: the **web panel** (recommended, most complete) and **keyboard shortcuts** (F1–F12). Both work at the same time and stay in sync.

### Web Control Panel

**The panel is enabled by default.** Start the game and open `http://127.0.0.1:8730` in a browser. It is on by default so that platforms which cannot pass launch arguments — Android in particular — can still use it.

```bash
./pvz-portable                      # default: listen on 127.0.0.1:8730
./pvz-portable -listen 0.0.0.0      # allow LAN devices (e.g. another PC)
./pvz-portable -webport 9000        # custom port
./pvz-portable -noweb               # disable the panel (e.g. if the port is taken)
```

The panel has six groups, plus AI recommendation and save sync:

| Group | Contents |
| :--- | :--- |
| **This level** | Level info, available plants (sun cost / theoretical DPS), zombie lineup (count / HP / speed) |
| **Overlays** | Health bars with numbers, projectile damage, damage pop-ups, plant countdowns, wave prediction, unit names, zombie speed, DPS / total damage / sun efficiency |
| **Resources & planting** | Auto-collect sun, auto-collect coins, infinite sun, free planting, no planting cooldown, cooldown display |
| **Combat** | Plant god mode, pause spawning, game speed (1–32x) |
| **Immediate actions** | +1000 coins, clear zombies, clear graves, win level now |
| **AI lineup** | Fill in an OpenAI-compatible API and let the model recommend plants for this level |
| **Save sync** | Bidirectional WebDAV sync |

The panel also shows live state: sun, level, wave, zombie count, plant count, coins, current scene.

Settings (toggles, speed, AI and WebDAV credentials) are saved to `cheats.cfg` in the save directory and restored on the next launch. The file is not rewritten when nothing changed.

### Keyboard Shortcuts

| Key | Function | Notes |
| :--- | :--- | :--- |
| `F1` | Auto-collect sun | Collects sun the moment it spawns, without waiting for it to land |
| `F2` | Health bars with numbers | Draws a bar and `current/max` above zombies and plants |
| `F3` | Game speed | Cycles 1x → 2x → 4x → 8x → 16x → 32x |
| `F4` | Projectile damage | Shows damage above projectiles in flight |
| `F5` | Damage pop-ups | Floating `-20`-style numbers showing damage actually dealt |
| `F6` | Planting cooldown | Remaining cooldown on the seed packet, to 0.1 s |
| `F7` | Infinite sun | Refills to 9990 every frame; auto-disabled in Slot Machine and Zombiquarium |
| `F8` | No planting cooldown | Seed packets refresh instantly |
| `F9` | Free planting | Independent toggle, works in mini-games too |
| `F10` | Plant countdowns | Potato Mine arming, Chomper chewing, Cob Cannon reload, Magnet-shroom charge, instant-plant fuse, Sunflower production, shooter interval, Sun-shroom growth |
| `F11` | Wave prediction | Shows the zombie types and counts of the next wave |
| `F12` | Plant god mode | Refills plant HP every frame |

### Details and Limits

**Overlays**

- **Health bars:** zombie HP is summed as body + helmet + shield. The boss HP is already shown by the game's top progress bar, so it is not drawn twice.
- **Damage pop-ups:** these show damage **actually dealt** (total HP before minus after), not the nominal projectile damage, so shield and helmet absorption are included.
- **Plant countdowns:** `mStateCountdown` is shared between several plants, so the display branches on plant type and state rather than reading the field alone.
- **Wave prediction:** zombie **types** are fixed at level initialization and can be predicted exactly. The **row** is drawn from the global RNG at spawn time and cannot be known in advance, so only types and counts are shown.
- **Zombie speed:** unit is tiles/s, computed as `|mVelX| × 1.25` (1 tile = 80 px, 1 tick = 10 ms). Newspaper zombie sprinting and bobsled deceleration are reflected automatically; eating or immobilized shows 0, frozen multiplies by 0.4.
- **DPS and total damage:** DPS uses a 500-tick (5 game seconds) sliding window over game time rather than wall time, so values stay comparable at 32x. "Damage N" is the cumulative damage for the current level and is not saved. Sun efficiency is shown per minute.
  - Instant-kill paths (Cherry Bomb, Doom-shroom and Jalapeno on normal zombies, plus Chomper, Tangle Kelp and lawn mowers) go through `DieWithLoot()` instead of `TakeDamage`, so they are **not counted** in DPS or total damage.

**Cheats**

- **Infinite sun:** Slot Machine and Zombiquarium use sun as score, so refilling it would instantly trigger the reward — it is auto-disabled there and the panel says so. Side effect: it triggers the SunnyDays achievement and writes 9990 into the save.
- **Clear zombies:** uses `RemoveAllZombies()` and works on bosses, bungees and bobsleds. Clearing the final wave counts as a win.
- **Clear graves:** removes all gravestones and craters. Side effect: fewer zombies spawn from graves (easier); Whack-a-Zombie, Grave Danger and nighttime survival regenerate graves, so the clearing is not permanent.
- **Win level now:** rejected in Zen Garden, Tree of Wisdom and survival endless, which have no completion state.
- **Plant god mode:** refills HP in `Plant::Update()` every frame, covering chewing, projectiles, crushing and explosions.
- **Mushroom availability:** on daytime levels (including pool and roof) mushrooms fall asleep when planted, so they are **excluded from the available-plant list until Coffee Bean is unlocked**; with Coffee Bean unlocked they are listed normally. Night levels always include them.

**Font limitation**

None of the bundled fonts contain the characters for "second" or "minute" (秒 / 钟), so speed uses tiles/s and sun efficiency uses sun/min.

### AI Lineup Recommendation

Fill in an **OpenAI-compatible** endpoint, key and model in the web panel, then click "Generate". The game sends this level's data to the model and shows the recommended plants with reasons.

- Sent data: level info (number, day/night, pool/fog/roof, graves, rows, waves, seed slots), available plants (sun cost, cooldown, HP, damage, theoretical DPS, nocturnal/aquatic flags), zombie lineup (type, count, body/helmet/shield/flying HP, speed range, spawn weight).
- Returned: each recommended plant with a reason, plus an overall strategy summary; the model's reasoning can be expanded.
- The prompt states "recommend N plants", where N is the level's actual seed slot count.
- Results are matched by plant **id**, not by name, so mismatched translations cannot break the display.
- `https://` (OpenSSL statically linked, full chain and hostname verification) and `http://` are both supported.
- Optional reasoning effort (`low` / `medium` / `high`), if the endpoint supports it.
- Requests run on a separate thread and never block the game or the panel.

**Limits:** not available on Windows or WebAssembly (no POSIX sockets; the panel itself is unavailable there). On Android the system CA stores are loaded correctly, so `https://` endpoints work.

### Save Sync (WebDAV)

Fill in the WebDAV URL, user and password, then click "Sync".

Rules:

- **Local is newer** → upload
- **Remote is newer** → download
- **Exists on one side only** → transfer
- Timestamps within 2 seconds are treated as equal and skipped (HTTP time has second precision)

Synced content is `userdata/` under the save directory (`user1.dat`, `users.dat`, `game1_0.v4`, …); enabling "also sync cheat config" includes `cheats.cfg`. The remote directory is created if missing (default `PvZPortable`). The panel shows a local save summary (level, coins, completions) and a per-file result list after syncing.

**Notes:**

- Sync is refused **while a level is in progress**, to avoid clashing with the game's own save writes. Return to the main menu first.
- Sync overwrites whole files and does not merge. If both devices changed the same save, the newer timestamp wins.
- The first sync uploads all local files — make sure the remote directory is the right one.

---

## What This Fork Changes

Everything is additive on top of [wszqkzqk/PvZ-Portable](https://github.com/wszqkzqk/PvZ-Portable) — roughly 6,000 added lines, no engine rewrite.

### New modules (`src/PvzpLib/`)

| File | Purpose |
| :--- | :--- |
| `WebControl.h` / `WebControl.cpp` | Panel core: POSIX HTTP server, embedded HTML/CSS/JS, global state and command queue, `cheats.cfg` I/O |
| `AiClient.h` / `AiClient.cpp` | AI recommendation: recursive-descent JSON parser, prompt builder, worker thread |
| `HttpClient.h` / `HttpClient.cpp` | Generic HTTP/HTTPS client (any method, chunked decoding, certificate verification, per-platform CA loading) |
| `WebDav.h` / `WebDav.cpp` | WebDAV sync: PROPFIND / MKCOL / PUT / GET / DELETE, timestamp decisions, HTTP date parsing |
| `Lineup.h` / `Lineup.cpp` | Level lineup data: static plant/zombie tables, availability rules, JSON output |

### Modified engine files

| File | Change |
| :--- | :--- |
| `src/LawnApp.cpp` / `.h` | Cheat toggle fields, `-web` / `-noweb` / `-listen` / `-webport` args, panel lifecycle, seed-type queries |
| `src/Lawn/Board.cpp` / `.h` | Health bars, projectile damage, damage pop-ups, cooldowns, plant countdowns, wave prediction, unit names, zombie speed, stats panel, lineup endpoint; `WinLevelNow` / `ClearAllZombies` / `ClearGravesAndCraters` / `AddPlayerCoins`; damage and sun accounting |
| `src/Lawn/Zombie.cpp` | Records actual damage from the four-pool HP delta in `TakeDamage()` |
| `src/Lawn/Projectile.cpp` | Draws damage above projectiles in flight |
| `src/Lawn/SeedPacket.cpp` | Draws remaining cooldown on seed packets |
| `src/Lawn/Plant.cpp` | God mode: refills HP each frame |
| `src/Lawn/Coin.cpp` | Auto-collect sun (on spawn) and coins |
| `src/SexyAppFramework/SexyAppBase.cpp` | Registers `-listen` / `-webport` as value-taking args |

### Build, platform and docs

| File | Change |
| :--- | :--- |
| `CMakeLists.txt` | Finds and links OpenSSL (needed for TLS) |
| `vcpkg.json` | Adds `openssl` |
| `.github/workflows/ci.yml` | Builds static OpenSSL on all 9 targets, ccache; regular pushes and manual runs build Android + Linux only, the full matrix runs on release tags |
| `android/app/src/main/AndroidManifest.xml` | Adds `INTERNET` permission (without it `socket()` fails outright) |
| `README.md` / `README.en.md` | Chinese as the primary document, English as the parallel version |

### Compatibility

- **Save format unchanged.** `.v4` and `users.dat` / `user1.dat` read/write logic is untouched; all new toggles live in `LawnApp` and take no part in raw-byte sync, so old and new saves both load fine.
- **Gameplay unchanged.** Apart from the cheats and overlays above, rules, AI, level data and upstream build options (e.g. `DO_FIX_BUGS`) work exactly as upstream.
- **Easy to rebase.** Changes are concentrated in `PvzpLib/`, `Board`, `LawnApp` and the build config, and do not intrude on upstream gameplay code.

---

## Caveats

1. **Credentials are stored in plaintext.** The AI API key and WebDAV password are written to `cheats.cfg` (plain `key=value`) in the save directory, and are uploaded to WebDAV if "also sync cheat config" is enabled. On shared machines use `-noweb`, or leave the credentials empty.
2. **The panel binds to `127.0.0.1` by default.** With `-listen 0.0.0.0`, any device on the same network can reach the panel and operate your game.
3. **Threading.** The HTTP thread only reads and writes `std::atomic` values and never touches game objects; all state changes run on the main thread. AI and WebDAV each have their own worker thread.
4. **Android upgrades can lose data.** Saves live in `Android/data/io.github.wszqkzqk.pvzportable/files/`, which is deleted when the app is uninstalled. If the APK signature changes (e.g. a different keystore), the system refuses to update in place and you must uninstall first — back up with WebDAV before doing that.
5. **Board members and save compatibility (developers).** The legacy raw-byte sync span in `SaveGame` is `[&mPaused, end of Board]`. Adding members **after** `mPaused` changes that span and breaks old saves; adding **before** it is safe. New cheat toggles all live in `LawnApp`.
6. **Platform limits.** Windows and WebAssembly have no panel, AI or WebDAV (no POSIX sockets), but overlays and shortcuts work.

---

## Supported Platforms

| Platform | Assets and data location | Status |
| :--- | :--- | :--- |
| **Linux** | Executable directory (assets); user app-data dir (saves/cache) | Full support, panel and AI included |
| **Windows** | Executable directory (assets); user app-data dir (saves/cache) | Full support (no panel/AI/WebDAV) |
| **macOS** | Executable directory (assets); user app-data dir (saves/cache) | Full support, panel and AI included |
| **BSD family** | Executable directory (assets); user app-data dir (saves/cache) | Supported (verified on FreeBSD) |
| **Haiku** | Executable directory (assets); user app-data dir (saves/cache) | Partial (no music) |
| **Android** | `Android/data/io.github.wszqkzqk.pvzportable/files/` | Full support, panel on by default |
| **iOS / iPadOS** | App Documents directory (Files app / Finder) | Supported (sideload unsigned IPA) |
| **Web (WASM)** | Browser IndexedDB (saves); assets loaded at runtime | Supported (no panel/AI/WebDAV) |
| **Nintendo Switch** | `sdmc:/switch/PvZPortable` | Works on hardware (Kenji-NX crashes on launch) |

---

## Installation

### Game assets and version compatibility

You need `main.pak` and the `properties/` folder from a legally purchased *Plants vs. Zombies: Game of the Year Edition* (unpacked resources may replace `main.pak`).

> **Common pitfall: `properties/` may be packed inside `main.pak`**
>
> Some localized or repackaged builds ship **only `main.pak`** in the game directory — there is no `properties/` folder on disk because it is sealed inside the pak. The game checks that both `main.pak` and a `properties/` directory exist next to the executable, so it will report that the game resources are missing.
>
> In that case you must unpack `main.pak` and extract `properties/` next to it. We recommend [pvz-pak-tool](https://github.com/YuleBest/pvz-pak-tool) (written in Go; supports unpacking, packing, an interactive browser and file search):
>
> ```bash
> # Install (requires Go 1.24+)
> git clone https://github.com/YuleBest/pvz-pak-tool.git
> cd pvz-pak-tool && go build -o pkt ./cmd/pkt
>
> # Unpack main.pak into a directory
> ./pkt /path/to/main.pak -o extracted/
> ```
>
> Then copy `extracted/properties/` next to `main.pak`. You can also run `./pkt main.pak` for the interactive mode and `ls` first to confirm where `properties/` sits inside the archive.
>
> Note that `main.pak` uses PopCap's pak format (file contents are XOR `0xF7` obfuscated), so ordinary archive tools cannot open it.

This project targets **GOTY 1.2.0.1073 (English, PopCap standalone)** and is tested against it.

Other official versions — **Steam GOTY 1.2.0.1096** and non-English GOTY builds (`1.2.0.1093` DE/ES/FR/IT, or the `1.1.0.1056` Chinese build based on 1.2.0.1073) — are fully playable with identical mechanics. Because those versions renamed a few XML string keys, you may see minor UI text differences unless you generate a compatibility override:

```bash
python3 scripts/make-compat-overrides.py "/path/to/main.pak"
```

The script writes `pvz-portable.xml` into the `properties/` directory next to `main.pak` (use `-o` for a custom path or `--force` to overwrite).

<details>
<summary>Known text differences without an override file (non-1.2.0.1073 English assets)</summary>

| Issue (non-1.2.0.1073 English only) | Cause |
| :--- | :--- |
| **Almanac blue description text missing** | In 1.2.0.1096 the intro paragraph was split into `[XXX_DESCRIPTION_HEADER]`, which the 1.2.0.1073 engine does not read. |
| **"Restart Level" button text missing** | `[RESTART_LEVEL]` was renamed to `[RESTART_LEVEL_BUTTON]` in 1.2.0.1096. |
| **Unencountered zombies show `???`** instead of "(not yet encountered)" | `[NOT_ENCOUNTERED_YET]` became `???` in 1.2.0.1096; the old text moved to `[NOT_ENCOUNTERED_YET_DESCRIPTION]`. |
| **Crazy Dave plant prices show 1/10 of the real value** | In 1.2.0.1073, `[CRAZY_DAVE_1700]` appends a literal `0` after `{SELL_PRICE}` (`${SELL_PRICE}0`) because the engine passes `price / 10`. That trailing `0` was removed in 1.2.0.1096. |
</details>

### Desktop (Linux, Windows, macOS, BSD, …)

Place `main.pak` and the `properties/` folder next to the `pvz-portable` executable. Read-only assets are resolved relative to the executable directory, so you can launch from any working directory.

Per-user writable files live under the standard app-data directory `io.github.wszqkzqk/PvZPortable`:

- **Linux:** `~/.local/share/io.github.wszqkzqk/PvZPortable/`
- **Windows:** `%APPDATA%\io.github.wszqkzqk\PvZPortable\`
- **macOS:** `~/Library/Application Support/io.github.wszqkzqk/PvZPortable/`

That directory holds:

- `userdata/` — player saves and mid-level saves.
- `cache64/` (64-bit) or `cache32` (32-bit) — locally compiled animation and definition cache. Do not share it across machines; it is rebuilt automatically if the cache or mode check fails.
- `registry.regemu` — persisted game settings.
- `cheats.cfg` — cheat toggles and AI / WebDAV settings (added by this fork).

After launching, open `http://127.0.0.1:8730` for the web panel.

### Android

Download the prebuilt `arm64-v8a` APK from [Releases](https://github.com/YuleBest/PvZ-Portable-Cheat/releases) (or build for other ABIs). Requires Android 7.0+.

1. **First launch:** install and open the APK. If no assets are found, the resource import screen opens automatically.
2. **Import assets:** choose either
   - a ZIP containing `main.pak` and `properties/` at the archive root or inside a single top-level folder (e.g. `PvZ/main.pak`), or
   - a folder containing `main.pak` and `properties/`.
3. Tap **Start Game** once the import finishes.
4. **Manage later:** long-press the app icon and choose **Manage Data** to re-import assets or import/export saves.

*Notes:*

- All files live under `Android/data/io.github.wszqkzqk.pvzportable/files/`. Import/export uses the Storage Access Framework, so no broad storage permission is needed.
- **The web panel is on by default** — open `http://127.0.0.1:8730` in the phone browser (Android cannot pass launch arguments, hence the default).
- The Android build keeps the desktop 4:3 aspect ratio and mouse-driven interaction model via SDL3 touch-to-mouse mapping; the UI is not redesigned for mobile.
- The panel needs the `INTERNET` permission, which this fork adds to the manifest.

### iOS / iPadOS

Download the unsigned IPA from [Releases](https://github.com/YuleBest/PvZ-Portable-Cheat/releases) or build with `ios/build-ios.sh`. Requires iOS 16.4+ (`arm64`).

1. **Sideload the IPA:** use [AltStore](https://altstore.io/), [TrollStore](https://github.com/opa334/TrollStore) or Xcode with a free Apple ID (free IDs expire after 7 days; TrollStore installs are permanent).
2. **Copy assets:** in the iOS **Files** app (or Finder / iTunes file sharing on desktop), copy `main.pak` and the `properties/` folder into the **PvZ Portable** Documents directory.

### Web (Browser / WebAssembly)

Self-host the WASM build: download the WASM archive from [Releases](https://github.com/YuleBest/PvZ-Portable-Cheat/releases) and serve it over HTTP (e.g. `python3 -m http.server`). Opening the `.html` via `file://` does not work due to browser security rules.

1. Load assets from a ZIP or a folder containing `main.pak` and `properties/`, then click **Start Game**.
   - All assets are processed locally in the browser and never uploaded.
   - Saves live in browser IndexedDB and can be exported/imported as ZIP from the UI.
2. The web build has no panel, AI or WebDAV (no POSIX sockets in the browser), but overlays and shortcuts work.

---

## Save Data and Conversion Tools

The game uses two kinds of save files under `userdata/`:

1. **Global user data (`users.dat`, `user1.dat`, …)**
   - Stores profiles, adventure progress, coins, Zen Garden plants and store purchases.
   - Serialized with explicit fields and directly compatible with the original PC GOTY edition on every platform.

2. **Mid-level saves (`game1_0.v4`, …)**
   - Created when you choose "Save and Quit" during a level.
   - **`.v4` (default, portable):** serializes game objects field by field with type-length-value tags. Files can be copied freely between Windows, Linux, macOS, Android, iOS, Web and Switch, across 32/64-bit and different CPU architectures.
   - **`.dat` (legacy):** the original format dumps raw C++ structs and breaks across architectures. The game still loads legacy `.dat` as a fallback and migrates it to `.v4`.

### Inspecting and editing `.v4` saves

`scripts/pvzp-v4-converter.py` converts a mid-level save to and from readable YAML:

```bash
# Basic level stats (waves, sun, plant/zombie counts, …)
python3 scripts/pvzp-v4-converter.py info ~/.local/share/io.github.wszqkzqk/PvZPortable/userdata/game1_13.v4

# Export the binary .v4 to YAML for inspection or editing
python3 scripts/pvzp-v4-converter.py export ~/.local/share/io.github.wszqkzqk/PvZPortable/userdata/game1_13.v4 level.yaml

# Import the edited YAML back into a .v4 (back up the original first!)
cp ~/.local/share/io.github.wszqkzqk/PvZPortable/userdata/game1_13.v4 ~/.local/share/io.github.wszqkzqk/PvZPortable/userdata/game1_13.v4.bak
python3 scripts/pvzp-v4-converter.py import level.yaml ~/.local/share/io.github.wszqkzqk/PvZPortable/userdata/game1_13.v4
```

---

## Command-Line Arguments

Both `-flag <value>` and `-flag=<value>` forms are accepted.

### Path overrides

- `-resdir <path>`: directory containing read-only assets (`main.pak` and `properties/`).
- `-savedir <path>`: override the writable data directory (saves, cache, settings, screenshots).

### Web control panel

The panel is on by default; these override that:

- `-web`: explicitly enable (same as default, kept for old scripts).
- `-noweb`: disable the panel.
- `-listen <address>`: bind address, default `127.0.0.1`; use `0.0.0.0` for LAN access.
- `-webport <port>`: override the default port `8730`.

### Recording and replay

Demo files (`.dmo`) record deterministic input and RNG state for debugging and regression tests. Auto-named recordings are written to the current working directory:

- `-record [<path>]`: record this session as `pvzp-YYYYMMDD-HHMMSS[-N].dmo`, or to the given `<path>`.
- `-recnum <N>`: record a new session and keep only the newest `N` auto-named `pvzp-*.dmo` files (custom-named files are untouched).
- `-play [<path>]`: play the newest `pvzp-*.dmo`, or the given `<path>`.
- `-playnum <N>`: play the `N`-th newest auto-named recording (`1` = newest).

---

## Building from Source

### Dependencies

- **Build system:** `CMake` (>= 3.12), `Ninja`
- **Compiler:** a C++20-capable compiler and standard library (`GCC`, `Clang` or `MSVC`)
- **Libraries:** `SDL3` (>= 3.2.12), `SDL3_mixer`, `libopenmpt`, `libpng`, `libjpeg-turbo`, `zlib`
- **TLS:** `OpenSSL` (added by this fork; required for AI and WebDAV over HTTPS, found via `find_package(OpenSSL REQUIRED)`)
- **Graphics:** `OpenGL ES 2.0` or `OpenGL 2.1+` headers/driver

Per-platform installs:

- **Arch Linux:**
  ```bash
  sudo pacman -S --needed base-devel cmake libjpeg-turbo libopenmpt libpng ninja openssl sdl3 sdl3_mixer
  ```
- **Debian / Ubuntu:**
  ```bash
  sudo apt install cmake ninja-build libjpeg-dev libopenmpt-dev libpng-dev libssl-dev libsdl3-dev libsdl3-mixer-dev
  ```
- **Windows (MSYS2 UCRT64):**
  ```bash
  pacman -S --needed base-devel mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-libjpeg-turbo mingw-w64-ucrt-x86_64-libopenmpt mingw-w64-ucrt-x86_64-libpng mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-openssl mingw-w64-ucrt-x86_64-sdl3 mingw-w64-ucrt-x86_64-sdl3-mixer
  ```
- **macOS (Homebrew):**
  ```bash
  brew install cmake dylibbundler jpeg-turbo libopenmpt libpng ninja openssl@3 sdl3 sdl3_mixer
  ```

> **Static linking note:** to link OpenSSL statically (Android has no system OpenSSL), build it with `no-shared` and link `libssl.a` / `libcrypto.a`. A static OpenSSL hard-codes its `openssldir` to the build path, so the runtime must load system CAs explicitly — `HttpClient.cpp` in this fork does that by reading each platform's CA store file by file.

### Build

```bash
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

For native builds you can enable CPU-specific instructions:

```bash
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS="-march=native" -DCMAKE_CXX_FLAGS="-march=native"
```

### CMake options

Pass `-D<option>=ON/OFF` at configure time:

| Option | Default | Description |
| :--- | :--- | :--- |
| `PVZ_DEBUG` | `OFF` (`ON` in Debug) | Enables the original debug cheat keys, debug overlay and diagnostics. |
| `DO_FIX_BUGS` | `OFF` | Applies optional community fixes for gameplay quirks in 1.2.0.1073.[^1] |
| `LOW_MEMORY` | `OFF` | Reduces memory by disabling resource precaching (for memory-constrained targets). |
| `CONSOLE` | `OFF` (`ON` in Debug) | Attaches a stdout/stderr console on Windows. |
| `BUILD_STATIC` | `OFF` | Statically links dependencies on Windows (MinGW) and glibc Linux. For MSVC use vcpkg `-static` triplets instead. |

[^1]: `DO_FIX_BUGS` currently includes:
    - Fix bungee zombies dropping sun/items repeatedly in I, Zombie.
    - Make hypnotized Gargantuars smash enemy zombies instead of plants, smash vases in Scary Potter, and throw hypnotized imps (with scale, HP and direction fixes).
    - Make hypnotized Pea/Repeater head zombies shoot forward at enemy zombies instead of backward.
    - Make hypnotized Jalapeno and Squash zombies target and damage enemy zombies instead of plants (including Squash tracking coordinate fixes).
    - Let hypnotized Jalapeno zombies properly clear the boss's ice/fire balls and ladders.
    - Sync Backup Dancer and Dancer zombie animations (fixes the "maid" displacement glitch).
    - Fix the visual glitch when Ladder zombies restore their arm.

> **Note:** the cheat features in this fork do **not** require `PVZ_DEBUG`. That option only affects the original debug keys and diagnostics.

---

## Contributing

Issues and PRs are welcome. For cheat-related reports, please include the platform and version string (shown in the panel or in the `-web` log).

### Developer notes

- **`.v4` save compatibility:**
  - Assign a new TLV ID for every new serialized field; never reuse an existing one.
  - Provide sane defaults when loading old `.v4` saves missing new fields.
  - Never dump layout-dependent C++ structs; serialize fields explicitly with fixed-width types.

- **Board members and save compatibility:**
  - The legacy raw-byte sync span in `SaveGame` is `[&mPaused, end of Board]`. Adding members **after** `mPaused` changes the span and breaks old saves.
  - Adding members **before** `mPaused` is safe (v4 saves use an explicit field table).
  - New cheat toggles live in `LawnApp` and take no part in raw-byte sync.

- **Lineup JSON cache key:**
  - The lineup is cached in `WebControl::PublishState()` to avoid rebuilding every frame. The key must cover every input that changes the lineup: level, `mGameMode`, whether the level intro is showing, seed slot count, and the bitmap of store-bought plants. Missing any of them makes the panel serve stale data.

- **CA certificates:**
  - Android's `cacerts` directory uses BoringSSL subject hashes, which OpenSSL's `<hash>.<n>` lookup does not recognize — and the directory mode returns success without actually loading anything. Load the files one by one.

<details>
<summary>SexyAppFramework conventions</summary>

From the original SexyAppFramework documentation:

> This framework differs from many other APIs in that some class properties are not wrapped in accessor methods and can be read or written through public member data. Your app window title, for example, is set before window creation by assigning to `std::string mTitle` on the app object. We believe this reduces the amount of code needed to implement a class in many cases. Another notable point is the variable prefix notation: `m` for class members, `the` for method/function parameters and `a` for local variables.
</details>

---

## License and Credits

**Upstream copyright: Copyright (C) 2026 Zhou Qiankang `<wszqkzqk@qq.com>`**

The code is licensed under the [**GNU Lesser General Public License v3.0 or later**](https://www.gnu.org/licenses/lgpl-3.0.html) (`LGPL-3.0-or-later`). Full texts are in `LICENSE` (LGPL-3.0) and `COPYING` (GPL-3.0). The code is provided "as is", without warranty of any kind. This fork's modifications are released under the same license.

- **Intellectual property:** *Plants vs. Zombies* and all original game assets belong to PopCap Games and Electronic Arts. The LGPL-3.0-or-later license covers only the source code in this repository. Icons and platform logos were made by the upstream author and are not official PopCap/EA assets.
- **PopCap Games Framework:** parts of `src/SexyAppFramework` derive from the [PopCap Games Framework](src/SexyAppFramework/LICENSE), refactored and modernized by the community under LGPL-3.0-or-later:
  > *"This product includes portions of the PopCap Games Framework, © 2005-2009 PopCap Games, Inc. All rights reserved. (http://popcapframework.sourceforge.net/)."*

### Credits

- **PopCap Games** for creating *Plants vs. Zombies* and releasing SexyAppFramework under a permissive license.
- **[@wszqkzqk](https://github.com/wszqkzqk)** for [PvZ-Portable](https://github.com/wszqkzqk/PvZ-Portable); every cross-platform engine capability in this fork comes from upstream.
- **The SDL team** for SDL3 and SDL3_mixer, powering windowing, input, rendering and audio.
- **The OpenMPT team** for `libopenmpt` and accurate MO3 playback.
- **The OpenSSL project** for the TLS implementation used by AI and WebDAV.
- All community contributors and researchers, especially [@Headshotnoby](https://github.com/headshot2017) and [@Patoke](https://github.com/Patoke) for foundational work.

### About this fork

This repository forks [wszqkzqk/PvZ-Portable](https://github.com/wszqkzqk/PvZ-Portable) and only adds cheats, overlays, AI recommendation and save sync, without changing gameplay or save formats. All upstream license terms and notices apply. If you just want the original experience, use upstream.
