# Progress Bot (Geode Mod)

An ultra-lightweight [Geode](https://geode-sdk.org/) mod for Geometry Dash that uses your own Discord bot to automatically post progress updates to a Discord channel whenever you hit percentage milestones on specific levels or StartPos copies.

## Why It Won't Lag (Even on Weak Laptops)
- **Zero per-frame hooks:** `PlayLayer::update` is never hooked. The mod only runs tiny O(1) checks on `resetLevel`, `destroyPlayer`, and `levelComplete`.
- **No Discord Gateway WebSocket:** Instead of running a heavy persistent bot library (WebSockets, heartbeats, guild caches, extra threads), the mod calls Discord's stateless REST API (`POST /api/v10/channels/{channel_id}/messages`) using Geode's built-in asynchronous `curl_multi` worker (`geode::utils::web::WebRequest`).
- **Zero gameplay disk I/O or HUD overhead:** Profiles are cached in memory and only written to `profiles.json` when you edit them in menus or leave a level.

## Features
- **Level & StartPos Profiles:** Create a profile (e.g., `Bloodbath`) and bind it to your main level, local editor StartPos copy, or online StartPos copies.
- **Per-StartPos Percentage Rules:** Set a minimum target percentage for each StartPos (e.g. `Start 15% -> Notify >= 56%`). When an attempt from `15%` ends at `93%`, the bot sends a single message after the attempt ends:
  > `user got 15-93% (Bloodbath)`
- **Pause-Menu Quick Setup:** Open the Progress Bot popup from `PauseLayer` while playing a StartPos copy — your current StartPos `%` is detected and pre-filled automatically.
- **Per-Profile Channel Override:** Use a global Discord channel by default, or override the channel ID on individual profiles.
- **Customizable Format & Options:** Customize message templates (`{user}`, `{start}`, `{end}`, `{run}`, `{level}`, `{target}`), ignore Practice Mode, optional "Only Notify on New Best", and optional StartPos `%` tolerance.
- **Built-in Test Bot Button:** Verify your bot token and channel permissions right from inside Geometry Dash.

## Discord Bot Setup (2 Minutes)
1. Go to the [Discord Developer Portal](https://discord.com/developers/applications) and click **New Application**.
2. Open the **Bot** tab, click **Reset Token**, and copy your **Bot Token**.
3. Open **OAuth2 -> URL Generator**:
   - Check the **`bot`** scope.
   - Under Bot Permissions, check **`Send Messages`** (and **`View Channels`**).
   - Open the generated invite URL to add the bot to your Discord server.
4. In Discord, enable **User Settings -> Advanced -> Developer Mode**, then right-click your target channel and click **Copy Channel ID**.
5. In Geometry Dash, open **Geode -> Installed -> Progress Bot -> Settings**, paste your **Discord Bot Token** and **Default Channel ID**, and click **Test Bot** inside any level's Progress Bot popup!

> **Note:** Keep your Bot Token private. It is stored locally in Geode's mod settings and is only ever sent directly to `https://discord.com/api/v10/...`.

## Building from Source
Requires [Geode SDK 6.1.0](https://docs.geode-sdk.org/getting-started/cpp-stuff) (`GEODE_SDK` env var) and CMake 3.21+.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build --config RelWithDebInfo
```

The compiled `.geode` file will be generated in `build/`.
