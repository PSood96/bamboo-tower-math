# Bamboo Tower — prototypes

Open in a browser (local file):

```bash
open proto/bamboo-tower.html
```

| File | Role |
|------|------|
| `bamboo-tower.html` | **Main visual proto** v0.0.1 — WD-grade shell + Cash-Fall / Coin Respin play (5×3 · 30 lines · dropping reels · jackpot HUD scaffold). Base board gen, coin tables, Main/Bad reelsets, and Coin Respin trigger/knobs synced to `cpp/config.hpp`. Stats tab shows embedded cpp/results rows (refresh with `python3 scripts/sync_proto_stats.py`) plus the same metrics from the session. Manual spins, auto spins, BB1 buys, and the 1K / 5K / 10K / 100K and Run simulation buttons share one live session that Reset Session alone clears. Main and BB1 both add to that session, with BB1 buys counted separately. Certified C++ results stay separate. No audio. |
| `coin-collector-cashfall-proto7-visual.html` | Earlier interactive design reference (feature loops / symbol art source). Older placeholder pools. |
