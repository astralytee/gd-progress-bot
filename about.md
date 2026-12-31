# Progress Bot

An ultra-lightweight Geode mod that uses your Discord bot to notify a specific Discord channel whenever you hit progress milestones on levels and StartPos copies.

## Why It's Zero-Lag
- **No per-frame hooks** (`PlayLayer::update` is never hooked).
- **No Discord Gateway WebSocket** — sends stateless async HTTP POST requests via Geode's built-in background `curl_multi` worker (`geode::utils::web::WebRequest`) only after an attempt ends.
- **Zero gameplay UI / disk I/O** — profiles are cached in memory and only saved when you edit them in menus.

## How to Use
1. Open **Mod Settings** and enter your **Discord Bot Token** and **Default Channel ID**.
2. Open any level or local StartPos copy and click the **Progress Bot** button (or pause inside a level to bind/add a rule for your current StartPos %).
3. Create or bind a **Profile**, then add StartPos rules (for example, `Start: 15%` -> `Min Target: 56%`).
4. Play! Whenever an attempt starting from `15%` reaches at least `56%`, a message like `user got 15-93% (Level)` is sent to your Discord channel as soon as the attempt ends.
