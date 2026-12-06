<div align="center">
  <img src="icon-readme.png?v=202612062137" alt="PvZ-Portable-Cheat" width="300">
</div>

<h1 align="center">PvZ-Portable-Cheat</h1>

<div align="center">
  <b>PvZ-Portable-Cheat</b> is a cheat-enhanced fork of <a href="https://github.com/wszqkzqk/PvZ-Portable" target="_blank">PvZ-Portable</a>. On top of the original project it adds a ready-to-use cheat toolkit, overlays, AI lineup recommendation and save sync.
</div>

<div align="center">
  English · <a href="README.md">简体中文</a> | <a href="PROJECT.md">About the project</a> · <a href="DEVELOPMENT.md">Contribute</a>
</div>

<div align="center">
  <a href="#important">Important</a> · <a href="#cheat-features">Cheat features</a> · <a href="#installation">Installation</a> · <a href="#license-and-credits">License and credits</a>
</div>

---

## Important

- **Game assets required:** This repository contains no assets owned by PopCap Games or Electronic Arts (graphics, audio, fonts). To run the game you must supply `main.pak` and the `properties/` folder from a legally purchased copy of *Plants vs. Zombies: Game of the Year Edition* ([Steam](https://store.steampowered.com/app/3590/Plants_vs_Zombies_GOTY_Edition/) / [EA](https://www.ea.com/games/plants-vs-zombies/plants-vs-zombies)).
- **Provenance:** The engine is the upstream clean-room reimplementation, hand-written from publicly available community research ([PvZ Wiki](https://wiki.pvz1.com/doku.php?id=home), [PvZ Tools](https://pvz.tools/memory/)), with no code derived from the original binary. This fork only adds features and does not change that.
- **Non-commercial, educational:** This project exists for education, focused on portability, engine modernization and multi-architecture compatibility. It is not affiliated with, endorsed by, or supported by PopCap Games or Electronic Arts.

---

## Cheat Features

There are two ways to control everything: the **web panel** (recommended) and **keyboard shortcuts** (F1–F12):

### Web Control Panel

**The panel is enabled by default.** Start the game and open `http://127.0.0.1:8730` in a browser.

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
| **Overlays** | Health bars with numbers, mark shield & helmet, headless = dead, projectile damage, damage pop-ups, plant countdowns, crater & fog countdowns, wave prediction, unit names, zombie speed, DPS / total damage / sun efficiency |
| **Resources & planting** | Auto-collect sun, auto-collect coins, infinite sun, free planting, no planting cooldown, cooldown display |
| **Combat** | Plant god mode, pause spawning, game speed (1–32x), snap zombies only, peas fire cob cannon shells |
| **Immediate actions** | +$1000 money, clear zombies, clear graves, clear fog, Thanos snap, win level now |
| **AI lineup** | Fill in an OpenAI-compatible API and let the model recommend plants for this level |
| **Save upload & download** | One-way WebDAV upload / download |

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
- **Mark shield & helmet** (toggle, off by default): zombie HP actually lives in four pools (body / helmet / shield / flying), and by default only the total is shown. With this on, the right part of the bar is split off in cyan for the shield, with a white divider line, and the numbers read side by side as `270/270 +370` so the remaining shield is obvious.
- **Headless = dead** (toggle, off by default): in the original game a zombie loses its head when body HP drops below 1/3, but it does **not necessarily die right away** — earlier in a level the headless zombie keeps walking with its remaining HP, and the bar drains from 1/3 down to 0 before it finally falls. With this on, losing the head immediately plays the death animation and the bar is no longer drawn.
- **Damage pop-ups:** these show damage **actually dealt** (total HP before minus after), not the nominal projectile damage, so shield and helmet absorption are included.
- **Snap zombies only** (toggle, off by default): the Thanos snap hits plants and zombies by default; with this on, only zombies are executed.
- **Peas fire cob cannon shells** (toggle, off by default): Peashooter, Repeater, Threepeater, Split Pea, Gatling Pea and Leftpeater fire the Cob Cannon's cob instead (lobbed arc, 300 damage area blast), aimed at the current target zombie.
- **Plant countdowns:** `mStateCountdown` is shared between several plants, so the display branches on plant type and state rather than reading the field alone.
- **Crater countdown:** craters left by Doom-shroom disappear after 180 seconds; the countdown is drawn on the crater's tile.
- **Fog countdown:** after Blover blows the fog away it returns in 40 seconds. The countdown sits just inside the fog area on the right, blue while the fog is still gone and orange while it is rolling back in.
- **Wave prediction:** zombie **types** are fixed at level initialization and can be predicted exactly. The **row** is drawn from the global RNG at spawn time and cannot be known in advance, so only types and counts are shown.
- **Zombie speed:** unit is tiles/s, computed as `|mVelX| × 1.25` (1 tile = 80 px, 1 tick = 10 ms). Newspaper zombie sprinting and bobsled deceleration are reflected automatically; eating or immobilized shows 0, frozen multiplies by 0.4.
- **DPS and total damage:** DPS uses a 500-tick (5 game seconds) sliding window over game time rather than wall time, so values stay comparable at 32x. "Damage N" is the cumulative damage for the current level and is not saved. Sun efficiency is shown per minute.
  - Instant-kill paths (Cherry Bomb, Doom-shroom and Jalapeno on normal zombies, plus Chomper, Tangle Kelp and lawn mowers) go through `DieWithLoot()` instead of `TakeDamage`, so they are **not counted** in DPS or total damage.

**Cheats**

- **Infinite sun:** Slot Machine and Zombiquarium use sun as score, so refilling it would instantly trigger the reward — it is auto-disabled there and the panel says so. Side effect: it triggers the SunnyDays achievement and writes 9990 into the save.
- **Clear zombies:** uses `RemoveAllZombies()` and works on bosses, bungees and bobsleds. Clearing the final wave counts as a win.
- **Clear graves:** removes all gravestones and craters. Side effect: fewer zombies spawn from graves (easier); Whack-a-Zombie, Grave Danger and nighttime survival regenerate graves, so the clearing is not permanent.
- **Clear fog:** on fog levels the fog is removed **permanently**. Unlike Blover — which blows it away for 40 seconds — the fog does not come back for the rest of the level. Fog levels only.
- **Thanos snap:** every plant and zombie on the board has an **independent** 50% chance of being executed outright. Zombies leave no corpse, same as Cherry Bomb and Jalapeno. The boss is never executed (it has its own phase flow), and plants carried off by Bungee Zombies are not affected.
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

### Save Upload & Download (WebDAV)

Fill in the WebDAV URL, user and password, then transfer saves one way with the two buttons:

| Button | Behaviour |
| :--- | :--- |
| **Upload to cloud** | Pushes all local saves to the remote, **overwriting** same-named remote files |
| **Download from cloud** | Pulls all remote saves to the local side, **overwriting** same-named local files |

Transferred content is `userdata/` under the save directory (`user1.dat`, `users.dat`, `game1_0.v4`, …); enabling "include cheat config" also carries `cheats.cfg`. The remote directory is created if missing (default `PvZPortable`). The panel shows a local save summary (level, money, completions) and a per-file result list afterwards.

**Notes:**

- Transfers **overwrite whole files** — no merging, and timestamps are not consulted. "Upload" means local wins, "Download" means remote wins, so decide which side has the progress you want first.
- Refused **while a level is in progress**, to avoid clashing with the game's own save writes. Return to the main menu first.
- Downloading replaces local progress; make sure the remote copy is the newer one before you click.

---

## What This Fork Changes

Everything is additive on top of [wszqkzqk/PvZ-Portable](https://github.com/wszqkzqk/PvZ-Portable) — **no engine rewrite** (roughly 6,000 added lines). The per-file change list is in [PROJECT.md](PROJECT.md).

What matters to you as a user:

- **Save format unchanged.** `.v4` mid-level saves and `users.dat` / `user1.dat` read/write logic is identical to upstream, so old and new saves both load fine and you can copy them between this fork and upstream builds.
- **Gameplay unchanged.** Apart from the cheats and overlays, rules, AI and level data are the same as upstream — leave the cheats off and it plays like the original.
- **Can be synced with upstream.** The changes live in separate modules and do not intrude on upstream gameplay code, so upstream updates can be merged in.

---

## Caveats

1. **Credentials are stored in plaintext.** The AI API key and WebDAV password are written to `cheats.cfg` (plain `key=value`) in the save directory, and are uploaded to WebDAV if "also sync cheat config" is enabled. On shared machines use `-noweb`, or leave the credentials empty.
2. **The panel binds to `127.0.0.1` by default.** With `-listen 0.0.0.0`, any device on the same network can reach the panel and operate your game.
3. **Android upgrades can lose data.** Saves live in `Android/data/io.github.wszqkzqk.pvzportable/files/`, which is deleted when the app is uninstalled. If the APK signature changes (e.g. a different keystore), the system refuses to update in place and you must uninstall first — back up with WebDAV before doing that.
4. **Platform limits.** Windows and WebAssembly have no panel, AI or WebDAV (no POSIX sockets), but overlays and shortcuts work.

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

### Guide

- [Let an Agent install it](#let-an-agent-install-it)
- [Game assets and version compatibility](#game-assets-and-version-compatibility)
- [Desktop (Linux, Windows, macOS, BSD, …)](#desktop)
- [Android](#Android)
- [iOS / iPadOS](#iOS / iPadOS)
- [Web (Browser / WebAssembly)](#web-browser--webassembly)

### Let an Agent install it

Copy this prompt to your Agent:

```
Install https://github.com/YuleBest/PvZ-Portable-Cheat for me, and tell me what to do once it's installed.
```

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

### Desktop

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

**Play online:** open <https://yulebest.github.io/PvZ-Portable-Cheat/>.

1. The page only shows an upload screen. Load assets from a ZIP or a folder containing `main.pak` and `properties/`, then click **Start Game**.
   - The web build **hosts no game assets** — everything is processed locally in your browser and never uploaded.
   - Saves live in browser IndexedDB and can be exported/imported as ZIP from the UI.
2. The web build has no panel, AI or WebDAV (no POSIX sockets in the browser), but overlays and shortcuts work.

To self-host instead: download the WASM archive from [Releases](https://github.com/YuleBest/PvZ-Portable-Cheat/releases) and serve it over HTTP (e.g. `python3 -m http.server`). Opening the `.html` via `file://` does not work due to browser security rules.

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
