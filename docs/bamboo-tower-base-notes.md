# Bamboo Tower — base notes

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
| `cashfall` | (empty → Main1 fallback) | Cash-Fall buy/force path |

Main1/Main2 column weights are authored (wild-descent paste for H1–H3 / L1–L5 / WW; WD H4 omitted). Respin1/Bonus1 stay empty until asked.

## Feature flow (proto)

1. **Base spin** — fill open cells; evaluate 30 lines (wild sub; feature breaks run).
2. **Coins** lock only if a **Collector** lands with **≥1** and **&lt;6** held → **Coin Respin** (collector alone does not trigger).
3. Else if **6+** held at spin end → **Cash-Fall Bonus** (same-spin collector discarded).
4. Else coins / lone collector from that spin clear (do not carry).
5. **Coin Respin** (live) — on entry strip open-cell pays/wild to `BL` (board view: ≥1 `CL`, held `CL`/`CN` only, open `BL` or new `CN`); open cells get procedural new coins (count 0..3 via `respinCoinCountW`, cash `RESPIN_COIN_VALUE_W()`); 3 respins reset on new coin; armed collectors sweep held total at end; full locked board → double collect. Mid-respin MULT/extra CL not wired yet.
6. **Cash-Fall** — carry held into same-reel towers; per-reel 3 spins; COLL/REPL/HEART/MULT; leftover tower coins forfeited when all reels dead. (Natural 6+ discards collector; bonus loop still stubbed.)

## Base board-gen order

1. Empty board  
2. Roll collector via `Config::pCollectorLand` (not a reel weight table)  
3. Place one collector on a random empty cell  
4. Roll coin count 0–6 via `Config::coinCountW`  
5. Place coins on **empty cells only** (never replace occupied symbols); cash from `BOARD_COIN_VALUE_W()`  
6. Fill remaining EM with **pays + wild** from reelsets (`pickNormalFromReel`)

Defaults: `pCollectorLand=0.2`, `coinCountW={50,25,15,10,5,4,1}` (×100 of target probs), discrete coin cash table (0.2…100 with odds 1000/500/10s/1/1). Main fill uses authored Main1/Main2 weights; **`pickScaffoldNormal`** (proto BASE_POOL) only when the active column has no positive normal weights. Do not retune `REELSETS()` unless asked.

## Implemented vs stubbed

| Piece | Status |
|-------|--------|
| types / RNG / config shape / CLI / stats CSV | Ported (HF + Var: total / base / line / base-coin) |
| 30 paylines + line eval + proto paytable | Implemented |
| Reelset registration / odd-token hygiene | Implemented |
| Base board gen (collector → coins → normal fill) | **Implemented** (knobs + Main1/Main2 fill) |
| Main1/Main2 reel weights | **Authored** (WD paste; H4 omitted) |
| Scaffold normal fill (`pickScaffoldNormal`) | **Implemented** — empty-column fallback only |
| Respin1 / Bonus1 weights | Stub (zeros — do not edit unless asked) |
| Coin Respin loop | **Live** (`playCoinRespin`; procedural coin knobs) |
| Cash-Fall step loop | Stub (`playCashFall` → 0; natural 6+ discards collector) |

## Sanity

```bash
./scripts/run_sanity_checks.sh
```
