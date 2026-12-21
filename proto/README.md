# Bamboo Tower — prototypes

Open in a browser (local file):

```bash
open proto/bamboo-tower.html
```

| File | Role |
|------|------|
| `bamboo-tower.html` | **Main visual proto** v0.0.3 — WD-grade shell + Cash-Fall / Coin Respin play (5×3 · 30 lines · dropping reels). Base board gen, cash coin tables, Main/Bad reelsets, and Coin Respin trigger/knobs synced to `cpp/config.hpp` (no jackpots). Stats tab shows embedded cpp/results rows (refresh with `python3 scripts/sync_proto_stats.py`) plus the same metrics from the session. Manual spins, auto spins, BB1 buys, BB3 buys, and the 1K / 5K / 10K / 100K and Run simulation buttons share one live session that Reset Session alone clears. Main, BB1, and BB3 add to that session, with BB1 and BB3 buys counted separately. BB3 certified stats stay unavailable until `cpp/results/bamboo_tower_bb3_stats.txt` exists. Certified C++ results stay separate. No audio. |
| `coin-collector-cashfall-proto7-visual.html` | Earlier interactive design reference (feature loops / symbol art source). Older placeholder pools. |
