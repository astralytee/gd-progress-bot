# Progress Bot

**[One-Click Download (`astralytee.progress-bot.geode`)](https://github.com/astralytee/gd-progress-bot/releases/latest/download/astralytee.progress-bot.geode)**

An ultra-lightweight Geode mod that uses your Discord bot (or channel webhook) to notify a specific Discord channel whenever you hit progress milestones on levels and StartPos copies.

## Highlights
- **Zero-Lag Design:** No per-frame hooks (`PlayLayer::update` is never hooked), no Discord Gateway WebSocket, and zero disk I/O during gameplay.
- **Exact, Range & Run-Length Rules:** Set rules like `15% -> 56%+`, `<= 50% -> 100%`, `Any: +35% run`, or pick from 1-click **Presets**.
- **`GG!` & `(New Best!)`:** Automatically celebrates `0% -> 100%` completions with `GG!` and tags personal bests with `(New Best!)`.
- **Channel Password:** Optional password protection for shared pre-configured builds.
