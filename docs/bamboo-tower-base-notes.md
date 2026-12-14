# Bamboo Tower — base notes

Proto version: v0.0.2 (`proto/bamboo-tower.html`).

Design reference: `proto/coin-collector-cashfall-proto7-visual.html`
(Coin Collector · Cash-Fall Towers — placeholder prototype, not tuned).

## Layout

- Base board: **5 reels × 3 rows**
- **30** fixed paylines, left → right from reel 1
- Cash-Fall towers: per-reel heights `{3,4,5,6,7}` → bonus grid **7** rows tall

## Symbol map (math ↔ proto)

| Math | Proto | Role |
|------|-------|------|
| H1 | FIRE7 | Top high |
| H2 | BELL | High |
| H3 | CHR | High |
| L1–L5 | A K Q J 10 | Lows |
| WW / W | WILD | Substitute |
| CN | COIN | Held / tower coin |
| CL | COLL | Collector |
| RP | REPL | Replicator (bonus) |
| MU | MULT | Multiplier (respin/bonus) |
| HT | HEART | Revive (bonus) |
| BL | BLANK | Respin open cell |
| EM | — | Engine empty (not a strip token) |

## Modes (C++ `SimMode`)

| Mode | Pack | Role |
|------|------|------|
| `main` | Main1 + Main2 @ 100 each | Ordinary base spin |
| `respin` | (empty → Main1 fallback) | Coin-range pool (blank/coin/mult/collector) |
| `cashfall` / `fs1` | (empty → Main1 fallback) | Force/isolate fs1 (empty carry) |
| `bb1` | (empty → Main1 fallback) | Buy → fs1 (stake **75×** total bet) |

Main1/Main2 column weights are authored (wild-descent paste for H1–H3 / L1–L5 / WW; WD H4 omitted). Respin1/Bonus1 stay empty until asked.

## Feature flow (proto)

1. **Base spin** — fill open cells; evaluate 30 lines (wild sub; feature breaks run).
2. **Exactly 6 held coins** → **fs1 Cash-Fall** (collector optional; kept on entry). Those **same 6 coins** cascade **same-reel** into **lowest tower slots** (values unchanged). Never 6+. Base hard cap ≤6; **>6 is fatal**.
3. Else if **&lt;6** coins: no Collector symbol → end (clear); ≥1 Collector on the base board + **≥1** coin → **Coin Respin** (collector alone does not trigger). The respin board does not start another respin from its own result.
4. Else coins / lone collector clear (do not carry).
5. **Coin Respin** (live) — never upgrades to fs1. Mid-respin MULT/extra CL not wired yet.
6. **fs1** (live) — carry cascade → per-reel 3 spins; card roll table `fs1RollW`; COLL/REPL/HEART/MULT/Coin/Blank; full-tower pay; leftovers forfeited. **BB1** buys into fs1 at **75×** total bet.

## Base board-gen order

1. Empty board  
2. Roll collector via `cfg.pack.pCollector` (not a reel weight table)  
3. Place one collector on a random empty cell  
4. Roll coin count 0–6 via `Config::coinCountW` (clamp/cap at 6; never place more)  
5. Place coins on **empty cells only** (never replace occupied symbols); `pickBaseCoinToken` (`baseJackpotChance` then `jpTierW`, else `baseCoinValueW`); `requireBaseBoardCoinCap` after place. fs1 uses `fs1CoinLandW`, `pickFs1CoinValue` (`fs1JackpotChance` / `fs1JpTierW` / `FS1_COIN_VALUE_W`), and `fs1MultValues`. Respin uses `respinCoinCountW`, `pickRespinCoinToken` (`baseRespinJackpotChance` + `BASE_JP_TIER_W`, else `respinCoinValueW`), and `respinMultValues`; counter `baseRespinStart=1` (blank ends, new coin continues).  
6. Fill remaining EM with **pays + wild** from reelsets (`pickNormalFromReel`)

Jackpot cash (×bet): Mini 100, Minor 500, Major 1000, Grand 5000. Base: `baseJackpotChance=0.015` then `BASE_JP_TIER_W`. Respin: `baseRespinJackpotChance=0.015` then `BASE_JP_TIER_W`. fs1: `fs1JackpotChance=0.015` then `FS1_JP_TIER_W`.

Defaults: Main and Respin `pack.pCollector=0.075`, `baseJackpotChance=0.015`, `baseRespinJackpotChance=0.015`, `coinCountW={700,250,100,25,15,10,4}`, `respinCoinCountW={50,10,4,1}`. fs1 packs carry `fs1JackpotChance=0.015`, `fs1RollW={35,3,2,2,2,52.8}`, and `FS1_COIN_VALUE_W` (0.2…50). Main fill uses authored Main1/Main2/Bad1/Bad2 weights; **`pickScaffoldNormal`** only when the active column has no positive normal weights. Do not retune `REELSETS()` unless asked.

## Implemented vs stubbed

| Piece | Status |
|-------|--------|
| types / RNG / config shape / CLI / stats CSV | Ported (HF + Var: total / base / line / base-coin). Proto Stats tab shows every results-file section, embedded from cpp/results and recomputed for the session. Live session stats accumulate manual spins, auto spins, BB1 buys, and browser sims until Reset Session. Certified C++ results stay separate. |
| 30 paylines + line eval + proto paytable | Implemented |
| Reelset registration / odd-token hygiene | Implemented |
| Base board gen (collector → coins → normal fill) | **Implemented** (knobs + Main1/Main2 fill) |
| Main1/Main2 reel weights | **Authored** (WD paste; H4 omitted) |
| Scaffold normal fill (`pickScaffoldNormal`) | **Implemented** — empty-column fallback only |
| Respin1 / Bonus1 weights | Stub (zeros — do not edit unless asked) |
| Coin Respin loop | **Live** (`playCoinRespin`; procedural coin knobs) |
| fs1 / Cash-Fall loop | **Live** (`playFs1`; exact-6 carry cascade; card roll knobs) |
| BB1 buy | **Live** (`playBb1Buy`; `bb1CostX = 75`) |

## Sanity

```bash
./scripts/run_sanity_checks.sh
```
