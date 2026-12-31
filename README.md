# Bamboo Tower — math

Proto version: v0.0.9. The visual proto keeps one live session for manual spins, auto spins, BB1 buys, BB3 buys, and browser sims. Reset Session clears it. Certified C++ results stay separate. BB3 certified stats come from `cpp/results/bamboo_tower_bb3_stats.txt` when that file is present.

Coin Collector · Cash-Fall Towers math pack: modular C++ simulator (wild-descent layout), HTML proto reference, and design notes.

Base `Main1`/`Main2` reelsets authored (wild-descent paste for H1–H3 / L1–L5 / WW; WD H4 omitted); Main pack picks Main1/Main2 @ 100 and Bad1/Bad2 at 22. Scaffold pay+wild pool remains only for empty columns. Base knobs are live: Main and Respin `pCollector=0.075`, `coinCountW={610,250,100,25,15,10,6}`, `BASE_COIN_VALUE_W` (cash only — no jackpots). fs1 knobs are **per tower reel**: coin-first `fs1CoinLandRateW[col]`, then sequential special land-rate brackets (Coll/Repl/Heart/Mult), `fs1CoinValueW[col]`, `fs1MultValues[col]`. Coin Respin is live (collector + ≥1 coin + &lt;6 held → `playCoinRespin`; `baseRespinStart=1`, `respinCoinCountW={50,10,4,1}`). Cash-Fall trigger: **exactly 6** held coins on **base only**, collector optional; base hard cap ≤6; **never** from Coin Respin.

## Layout

```
.cursor/rules/   Agent rules (symbol list, no weight edits, no auto-commits, sanity)
cpp/             Modular C++ sim — main.cpp + headers + sanity harness
scripts/         run_sanity_checks.sh, sync_proto_stats.py
docs/            Design notes
proto/           HTML prototype reference
```

## Quick start

```bash
# Sanity checks (required after config / strip edits)
./scripts/run_sanity_checks.sh

# or from cpp/
cd cpp && c++ -std=c++17 -O2 -pthread -o test_bamboo_tower test_bamboo_tower.cpp && ./test_bamboo_tower

# C++ sim (line + Coin Respin collect RTP; Cash-Fall stubbed)
cd cpp && c++ -std=c++17 -O2 -pthread -o bamboo-tower main.cpp
./bamboo-tower --mode main --spins 10000
./bamboo-tower --mode respin --spins 10000
./bamboo-tower --mode cashfall --spins 10000
# → stdout CSV + results/bamboo_tower_{mode}_stats.txt (--out - = stdout only)

# HTML proto
open proto/coin-collector-cashfall-proto7-visual.html
```

## Game summary (from proto)

| Topic | Rule |
|-------|------|
| Board | Base **5×3** · **30** fixed L→R paylines |
| Pays | H1–H3 / L1–L5 · wild substitutes · feature symbols break runs |
| Features | Coin, Collector, Replicator, Multiplier, Heart (bonus), Blank (respin) |
| Coin Respin | Collector + ≥1 coin with **&lt;6** held → counter 1 (new coin continues, blank ends; **no** Cash-Fall upgrade) |
| Cash-Fall | **Exactly 6** held coins on **base** (CL optional; >6 fatal) → per-reel towers heights **3–7** · 3 spins/reel |
| Modes | `main` · `respin` (coin-range pack) · `cashfall` (bonus path) |

## Hit frequencies (sim summary)

CSV `summary` rows + stderr progress report three paid-spin hit frequencies:

| CSV label | Meaning |
|-----------|---------|
| `overall_hit_freq` | Any win this paid spin: `lineWin > 0` and/or `collectWin > 0` |
| `line_hit_freq` | Line win: `lineWin > 0` |
| `base_coin_hit_freq` | Base Coin Respin collect: `collectWin > 0` |
| `base_to_bonus_hf` | Natural fs1 entries from the base game / base spins |

## Panda random triggers

After line wins, if a base spin has 1–5 coins and no natural Cash-Fall or Coin Respin, the panda can throw coins to complete six and start Cash-Fall. The configurable probabilities in `Config::pandaBonusP` are 0.1, 0.2, 0.3, 0.4, and 0.5 for 1 through 5 coins. If that roll fails, `Config::pandaRespinP` (0.2) determines whether the panda throws a Collector to start Coin Respin. With zero coins, nothing happens. If neither random trigger occurs, the prototype panda collects the coins. Thrown symbols replace normal symbols and use the current mode's base coin values. This applies to Main and Ante; bonus buys are unaffected.

The prototype has cheats for both triggers. C++ accepts `--force panda-bonus` or `--force panda-respin` in Main, Ante, and Respin modes. CSV summary rows `panda_random_bonus` and `panda_random_respin` report separate counts and wins; these triggers are also included in the overall feature totals.

## Variance (sim summary)

CSV `summary` rows + end-of-sim stderr report population Var(win/bet) per paid spin (value in `avg_x`, wild-descent shape):

| CSV label | Meaning |
|-----------|---------|
| `total_variance` | Var(total ×bet) |
| `base_variance` | Var(line + collect ×bet) — base game, excludes Cash-Fall |
| `line_variance` | Var(line ×bet) |
| `base_coin_variance` | Var(collect ×bet) — Coin Respin collect |

## Sanity checks

Same shape as wild-descent (`CHECK` asserts, no GoogleTest):

- Symbol-list / strip-token hygiene (odd landable tokens must be empty)
- Reelset registration + non-negative weights
- Blank mode weight-pack structure
- Proto paytable / 30 paylines / line-eval smoke
- RNG + coin/mult + board coin-value table smoke
- Base board-gen knobs (collector / coin count / empty-cell-only coins)
- Coin Respin trigger / collect / open-cell-only new coins
- Cash-Fall stub returns zero; trigger = 6 coins on base only (CL optional; never mid-respin)
- Hit-frequency counters (overall / line / base-coin / base_to_bonus_hf) + CSV labels
- Variance aggregators (total / base / line / base-coin) + CSV labels

## Agent rules (must follow)

| Rule | File |
|------|------|
| Reel / weight tokens ⊆ symbol list | `.cursor/rules/reelstrip-symbol-list.mdc` |
| Never change weight tables unless asked | `.cursor/rules/no-weight-table-edits.mdc` |
| Never commit / push unless asked | `.cursor/rules/no-automatic-commits.mdc` |
| Keep + run regular sanity checks | `.cursor/rules/sanity-checks.mdc` |

## Status

C++ foundation ported from wild-descent and rebranded for Cash-Fall / Bamboo Tower.
Board gen + Coin Respin collect are live; Cash-Fall step loop remains stubbed.
Do not retune `REELSETS()` unless asked (`Respin1`/`Bonus1` still empty).
