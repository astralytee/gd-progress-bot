# Progress Bot (Geode Mod)

[![One-Click Download](https://img.shields.io/badge/One--Click%20Download-astralytee.progress--bot.geode-5865F2?style=for-the-badge&logo=discord&logoColor=white)](https://github.com/astralytee/gd-progress-bot/releases/latest/download/astralytee.progress-bot.geode)

**[Click here for One-Click Download (`astralytee.progress-bot.geode`)](https://github.com/astralytee/gd-progress-bot/releases/latest/download/astralytee.progress-bot.geode)** — drop the `.geode` file into your Geometry Dash `geode/mods/` folder (or install from file in Geode).

An ultra-lightweight [Geode](https://geode-sdk.org/) mod for Geometry Dash that uses your own Discord bot (or channel webhook) to automatically post progress updates to a Discord channel whenever you hit percentage milestones on specific levels or StartPos copies.

## Why It Won't Lag (Even on Weak Laptops)
- **Zero per-frame hooks:** `PlayLayer::update` is never hooked. The mod only runs tiny O(1) checks on `resetLevel`, `destroyPlayer`, and `levelComplete`.
- **No Discord Gateway WebSocket:** Instead of running a heavy persistent bot library (WebSockets, heartbeats, guild caches, extra threads), the mod calls Discord's stateless REST API (`POST /api/v10/channels/{channel_id}/messages`) or a channel Webhook on a detached background worker using Geode's built-in `web::WebRequest`.
- **Zero gameplay disk I/O or HUD overhead:** Profiles are cached in memory and only written to `profiles.json` when you edit them in menus or leave a level.

## Features
- **Level & StartPos Profiles:** Create a profile (e.g., `Bloodbath`) and bind it to your main level, local editor StartPos copy, or online StartPos copies.
- **Exact, Range & Run-Length Rules + 1-Click Presets:**
  - **Exact StartPos:** `Start: 15`, `Goal: 56` → notifies when a run from `15%` reaches `56%+`.
  - **Start Ranges:** `Start: <=50`, `Goal: 100` (or `0-50` → `100`, `15-45` → `80`, `any` → `100`) → notifies whenever a run starting anywhere in that range hits the goal!
  - **Run Length:** `Start: any` (or `<=50`), `Goal: +35` → notifies on any run gaining `35%+`!
  - **1-Click Presets popup** built right into the UI.
- **Smart Messages (`GG!` & `(New Best!)`):**
  - Default format: `{user} got {run} on {level}`
  - From 0%: `user got 78% on Bloodbath (New Best!)`
  - From StartPos: `user got 15%-93% on Bloodbath (New Best!)`
  - Level completion (`0% -> 100%`): **`GG! user got 100% on Bloodbath (New Best!)`** (beating any bound level always sends `GG!`).
- **Channel Password Protection:** Shared pre-configured builds can require a **Channel Password** in Mod Settings (stored only as a compile-time hash) so random downloads cannot post to your channel.
- **Pause-Menu Quick Setup & Live Preview:** Open Progress Bot from `PauseLayer` to auto-detect your current StartPos `%` and see a live preview of the Discord message as you configure rules.
- **Bot Token OR Webhook URL + Built-in Test Bot Button:** Works with either a full Discord Bot Token + Channel ID or a single-channel Webhook URL.

## Quick Setup (Discord Webhook — Easiest for Sharing in a Channel)
1. In Discord, open your channel's settings (e.g. `#fun-fun`) -> **Integrations** -> **Webhooks** -> **New Webhook** -> **Copy Webhook URL**.
2. In Geometry Dash, open **Geode -> Installed -> Progress Bot -> Settings** and paste the URL into **Discord Webhook URL**.
3. Open any level or StartPos copy, click the blue **Discord** button, and click **Test Bot**.

## Discord Bot Setup (Full Bot Token + Channel ID)
1. Go to the [Discord Developer Portal](https://discord.com/developers/applications) and click **New Application**.
2. Open the **Bot** tab, click **Reset Token**, and copy your **Bot Token**.
3. Open **OAuth2 -> URL Generator**:
   - Check the **`bot`** scope.
   - Under Bot Permissions, check **`Send Messages`** (and **`View Channels`**).
   - Open the generated invite URL to add the bot to your Discord server.
4. In Discord, enable **User Settings -> Advanced -> Developer Mode**, then right-click your target channel and click **Copy Channel ID**.
5. In Geometry Dash, open **Geode -> Installed -> Progress Bot -> Settings**, paste your **Discord Bot Token** and **Default Channel ID**, and click **Test Bot**.

## Pre-Configured Build for Friends (`setup-fun-fun.ps1`)
Run `.\setup-fun-fun.ps1` in PowerShell. It stores your channel webhook/bot token and optional password hash in a **gitignored** `src/LocalDefaults.hpp`, builds a pre-configured `astralytee.progress-bot-fun-fun.geode`, installs it to your GD, and lets you share it with friends privately.

> **Security:** Never commit tokens or webhook URLs to a public repository — `src/LocalDefaults.hpp` and `*.geode` are automatically ignored by `.gitignore`.

## Building from Source
Requires [Geode SDK 6.1.0](https://docs.geode-sdk.org/getting-started/cpp-stuff) (`GEODE_SDK` env var) and CMake 3.21+.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build --config RelWithDebInfo
```

The compiled `.geode` file will be generated in `build/`.
