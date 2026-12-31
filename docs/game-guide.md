# Bamboo Tower — Game Guide

**Product names:** Bamboo Tower · Coin Collector · Cash-Fall Towers  
**Math pack:** `/Users/prakhyatsood/Documents/GitHub/bamboo-tower-math`  
**Design reference:** `proto/coin-collector-cashfall-proto7-visual.html`  
**Engine:** modular C++ under `cpp/` (wild-descent layout, rebranded)

This guide describes **how the game is supposed to play** (proto) and **what the C++ math pack currently implements**. Stubbed sections are called out explicitly. Base reelsets `Main1`, `Main2`, `MainG1`, `MainG2`, `Bad1`, and `Bad2` are authored; Respin/Bonus packs stay empty until asked.

---

## 1. At a glance

| Item | Value |
|------|--------|
| Base grid | **5 reels × 3 rows** (`COLS=5`, `ROWS=3`) |
| Paylines | **30** fixed, left → right (`LINE_COUNT`, `PAYLINES()`) |
| Bet accounting | Line pays are **× total bet** (`paytableTotalBet`) |
| Default stake | `Config::bet = 1.0` (`BET`) |
| Max win | `Config::maxWinX = 10000.0` (`MAX_WIN_X` in `cpp/config.hpp`) |
| Collector chance | `0.036` on Main, Ante, and Respin (`MAIN_P_COLLECTOR`, `ANTE_P_COLLECTOR`, `RESPIN_P_COLLECTOR`) |
| Ante cost ×bet | **1.5×** total bet (`ANTE_COST_X`) |
| Cash-Fall towers | Heights `{3,4,5,6,7}` per reel (`TOWER_H`) → bonus grid **7** rows (`BONUS_ROWS`) |
| Bonus trigger threshold | **Exactly 6** held coins on **base** (`HELD_BONUS_TRIGGER`; CL optional; never 6+; >6 fatal) |
| Coin Respin start | **1** (`BASE_RESPIN_START`; blank step ends, new coin continues) |
| Per-reel fs1 spins | **3** (`BONUS_REEL_SPINS`) |
| Mult boost cap | **3** hits per coin (`MAX_MULT_HITS`) |
| BB1 cost ×bet | **75×** total bet (`Config::bb1CostX = 75`; 1 unit = 1×) |
| BB3 cost ×bet | **300×** total bet (`Config::bb3CostX = 300`; BB3 uses its own fs3 tables) |

**Sim modes** (`SimMode` in `cpp/types.hpp`):

| Mode | CLI | Role today |
|------|-----|------------|
| `Main` | `--mode main` | Paid base round via `playBaseRound` |
| `Ante` | `--mode ante` | Paid Ante round; plays like Main with Ante tables; stake 1.5× |
| `Respin` | `--mode respin` | Same base path; pack slot for future coin-respin isolation |
| `CashFall` | `--mode cashfall` / `fs1` | Force/isolate fs1 (empty carry) via `playCashFallBuy` |
| `BB1` | `--mode bb1` | Buy → fs1 with same 6-coin carry as natural (`playBb1Buy`; stake 75×) |
| `BB3` | `--mode bb3` | Same 6-coin fs1 buy as BB1 for now (`playBb3Buy`; stake 300×; separate copied tables) |

Entry: `cpp/main.cpp` → `runSim` (`cpp/sim.hpp`) → `playSpin` → `playBaseRound` / `playCashFallBuy` / `playBb1Buy` / `playBb3Buy`.

---

## 2. Symbols

Defined in `cpp/types.hpp` (`SymId`). Proto labels in parentheses.

| Math id | Proto | Pays lines? | Notes |
|---------|-------|-------------|--------|
| `H1` | FIRE7 | Yes | Top high |
| `H2` | BELL | Yes | High |
| `H3` | CHR | Yes | High |
| `L1`–`L5` | A K Q J 10 | Yes | Lows |
| `W` / strip `WW` | WILD | No (substitutes) | Substitutes for pay symbols only |
| `CN` | COIN | No | Feature; cash value on cell |
| `CL` | COLL | No | Collector |
| `RP` | REPL | No | Replicator (bonus design) |
| `MU` | MULT | No | Multiplier (respin/bonus design) |
| `HT` | HEART | No | Revive (bonus design) |
| `BL` | BLANK | No | Respin open-cell fill (design) |
| `EM` | — | No | Engine empty; **not** a strip token |

Feature symbols (`isFeatureSym`) **break** a payline run the same as a mismatch (`evaluateLines` in `cpp/base_game.hpp`).

---

## 3. Paytable & lines (implemented)

### 3.1 Line evaluation

`evaluateLines(board, cfg)` — `cpp/base_game.hpp`:

1. For each of 30 lines in `PAYLINES()` (row index per reel, 0 = top).
2. Read the five symbols on that path.
3. Choose **anchor**: first non-wild symbol left → right. If all wild → anchor **`H1`** (FIRE7).
4. If anchor is not a pay symbol → skip (feature-only run).
5. Count left-to-right oak while symbol matches anchor **or** is wild; stop on mismatch/feature.
6. If oak ≥ 3, add `paytableTotalBet(anchor, oak)` to the spin’s ×bet total.

Pays are credited as `lineWin = round2(totalX * cfg.bet)` in `playBaseRound`.

### 3.2 Paytable (current C++ values)

`paytableTotalBet` in `cpp/config.hpp` — × **total bet** for oak 5 / 4 / 3 (oak ≥ 5 uses the 5-oak row). Placeholder / retunable; **not** a reel weight table.

| Symbol | 5 oak | 4 oak | 3 oak |
|--------|------:|------:|------:|
| H1 (FIRE7) | 10.0 | 5.0 | 3.0 |
| H2 (BELL) | 6.0 | 4.0 | 2.0 |
| H3 (CHR) | 4.0 | 2.0 | 1.2 |
| L1 (A) | 1.2 | 0.6 | 0.3 |
| L2 (K) | 1.2 | 0.6 | 0.3 |
| L3 (Q) | 1.2 | 0.6 | 0.3 |
| L4 (J) | 0.8 | 0.4 | 0.2 |
| L5 (10) | 0.8 | 0.4 | 0.2 |

Wild / features have no line pay.

### 3.3 Paylines

`PAYLINES()` copies the proto `LINES[]` array (30 paths). See `cpp/config.hpp` and the Lines pane in the HTML proto.

---

## 4. Base spin — implemented C++ flow

### 4.1 Round pipeline

```text
playSpin(Main|Ante|Respin)
  └─ playBaseRound(rng, cfg, st)          // cpp/base_game.hpp
       ├─ genBaseBoard(rng, cfg)          // board construction
       ├─ evaluateLines(board, cfg)       // 30-line pays (award first)
       ├─ lock coins + collectors (held)
       ├─ requireBaseBoardCoinCap (fatal if >6 coins)
       ├─ branch:
       │    ├─ exactly 6 coins → playFs1 (CL optional; same 6 coins cascade
       │    │     same-reel → tower bottoms; values unchanged)
       │    ├─ <6 + collector + ≥1 coin → playCoinRespin
       │    │     └─ never upgrades to fs1 (any coin count)
       │    └─ else roll panda random Cash-Fall, then panda random Coin Respin
       │          (1–5 coins only); if neither triggers, clear transient coins /
       │          lone collector
       └─ clamp to maxWinX

playSpin(CashFall|fs1) → playCashFallBuy → playFs1 (empty carry)
playSpin(BB1)          → playBb1Buy     → makeFs1EntryCarryLikeBaseTrigger (6 coins) → playFs1 (stake 75×)
playSpin(BB3)          → playBb3Buy     → same 6-coin carry as BB1 → playFs1 (stake 300×)
```

`playBaseRound` credits **line wins + Coin Respin collect + fs1**. After fs1, held feature cells are cleared (`heldAtEnd = 0`).

### 4.2 Board generation — `genBaseBoard`

**File:** `cpp/base_game.hpp`  
**Order is fixed** (do not reorder without updating this guide and sanity tests):

| Step | Action | Code |
|------|--------|------|
| 1 | Create empty board (all `EM`) | `blankBoard(SymId::EM)` |
| 2 | Decide collector land | `rng.chance(cfg.pCollector)` |
| 3 | If yes, place one `CL` on a random empty cell | `emptyCells` + `rng.nextInt` |
| 4 | Decide coin count **0–6** | `pickCoinCount(rng, cfg.coinCountW)` |
| 5 | Place that many `CN` on **empty** cells only; assign cash | shuffle empties + `pickBaseCoinCashValue` → `baseCoinValueW` |
| 6 | Fill remaining `EM` with pays + wild | `fillRemainingNormals` → `pickNormalFromReel` |

**Invariants:**

- Coins **never** replace an already-present symbol — placement targets **empty (`EM`) cells only** after collector placement (collector cell is never overwritten).
- Coin count is clamped to remaining empty cells after collector placement.
- Held cells (if any later) are skipped by the fill step; base gen currently sets `held = false` on new CL/CN.

### 4.3 Config knobs (not reel weight tables)

On `Config` (`cpp/config.hpp`):

| Knob | Default | Meaning |
|------|---------|---------|
| `pCollector` | `0.036` on Main, Ante, and Respin | P(place one collector this spin). CashFall, BB1, and BB3 leave this at `0`. |
| `baseRespinStart` | `1` | Respin counter: new coin continues; blank step ends. |
| `coinCountW[7]` | Main/Respin `{61000,25000,10000,2500,1500,1000,300}`; Ante `{45500,25000,10000,2500,1500,1000,750}` | Weights for counts **0..6** (index = count) |
| `baseCoinValueW` | `BASE_COIN_VALUE_W()` / `ANTE_COIN_VALUE_W()` | Discrete weighted ×bet cash per **base-gen** coin. Ante currently matches Main. |
| `baseMultValues` | `MULT_VALUES()` | Base multiplier values. Own copy; live base does not roll multipliers. |
| `respinCoinCountW[4]` | Main `{829,1000,500,1}`; Ante `{8265,10000,5000,10}`; isolated Respin `{829,1000,500,400}` | Integer weights for **new coins per respin step** counts **0..3** |
| `respinCoinValueW` | Main `BASE_RESPIN_COIN_VALUE_W()`; Ante `ANTE_RESPIN_COIN_VALUE_W()`; isolated Respin `RESPIN_COIN_VALUE_W()` | Discrete weighted ×bet cash per **respin** new coin. Isolated Respin aliases the base cash table. |
| `respinMultValues` | `MULT_VALUES()` | Respin multiplier values. Own copy; mid-respin MULT is not in live C++. |
| `fs1CoinLandRateW[5]` | brackets × 5 | Per-reel coin-first Bernoulli rates by coins-on-reel (`coinsLessThan` 1..H then H+1) and normal (`spinsLeft≤1`) / reduced (`>1`). |
| `fs1LowWinThreshold` | `7.5` | While banked fs1 pays (×bet) are &lt; this, coin-land uses `fs1LowWinCoinLandRate` instead of brackets. `≤0` disables. |
| `fs1LowWinCoinLandRate` | `0.56` | Coin-land Bernoulli rate while under `fs1LowWinThreshold`. |
| `fs1CoinLandW[5]` | `35` × 5 | Legacy Coin-slot weight (unused by coin-first). |
| `fs1*LandRateW` (Coll/Repl/Heart/Mult) | sequential placeholders ≈ 0.0485 / 0.0340 / 0.0352 / 0.0365 | Per-reel brackets by **lands this bonus** (`countLessThan`); first hit wins. |
| `fs1CoinValueW[5]` | `FS1_COIN_VALUE_W()` × 5 | Per-reel fs1 landed-coin cash table. |
| `fs1MultValues[5]` | `MULT_VALUES()` × 5 | Per-reel fs1 multiplier values. |

**Live Main / Ante / isolated-Respin base coin cash table** (`BASE_COIN_VALUE_W`, and the matching `ANTE_COIN_VALUE_W`):

| Value (×bet) | Weight |
|-------------:|-------:|
| 0.2 | 55 |
| 0.5 | 210 |
| 1 | 800 |
| 2 | 800 |
| 3 | 800 |
| 5 | 200 |
| 8 | 67 |
| 15 | 67 |
| 25 | 40 |
| 50 | 10 |
| 75 | 5 |
| 100 | 1 |
| 200 | 1 |
| 300 | 1 |
| 400 | 1 |
| 500 | 1 |

**Main Coin Respin new-coin cash** (`BASE_RESPIN_COIN_VALUE_W`): 0.2 and 0.5 weight 800; 1 / 2 / 3 weight 800; 5 weight 200; 8 and 15 weight 67; 25 weight 40; 50 weight 10; 75 weight 5; 100 / 200 / 300 / 400 / 500 weight 1.

**Ante Coin Respin new-coin cash** (`ANTE_RESPIN_COIN_VALUE_W`): same as Main except 0.2 and 0.5 weight 730.

**Live fs1 coin cash table** (`FS1_COIN_VALUE_W`, used by natural Cash-Fall, BB1, and Ante):

| Value (×bet) | Weight |
|-------------:|-------:|
| 0.2 | 55 |
| 0.5 | 210 |
| 1 | 800 |
| 2 | 800 |
| 3 | 800 |
| 5 | 200 |
| 8 | 67 |
| 15 | 67 |
| 25 | 40 |
| 50 | 10 |
| 75 | 1 |
| 100 | 1 |
| 200 | 1 |
| 300 | 1 |
| 400 | 1 |
| 500 | 1 |

**BB3 coin cash table** (`FS3_COIN_VALUE_W`): 0.2/44, 0.5/50, 1/200, 2/200, 3/200, 5/200, 8/200, 15/162, 25/40, 50/20, 75/15, 100/5, 200/3, 300/2, 400/1, 500/1.

Coins are cash-table only; jackpots are not part of the game.

`Config.pCollector` is the live base collector-land chance. Main, Ante, and Respin set it to `0.036`. `genBaseBoard` reads `cfg.pCollector`. CashFall, BB1, and BB3 leave it at `0` and do not generate a base board.

Weight tables are sectioned by bet option in `cpp/config.hpp` (Main, Ante, Respin, CashFall, BB1, BB3). `weightPackForMode` is a switch over those sections. `Config::forMode` copies the pack onto the live Config fields (`pCollector`, `reelsetW`, coin / fs1 tables). Play reads those Config fields, so a test override after `forMode` still applies.

| Mode | Pack contents |
|------|----------------|
| Main | `reelsetW` Main1/Main2 at 10000, Bad1/Bad2 at 3000, and MainG1/MainG2 at 638, `pCollector` 0.036, plus base, coin-respin, and fs1 tables |
| Ante | same `reelsetW` as Main (`ANTE_REELSET_W`), `pCollector` 0.036, Ante coin-count and respin tables, stake 1.5× |
| Respin | empty `reelsetW`, `pCollector` 0.036, base coin counts matching Main, respin coin counts `{829,1000,500,400}`, and respin cash from `BASE_COIN_VALUE_W` (this mode still plays a base round) |
| CashFall / BB1 | empty `reelsetW`, `pCollector` left at 0, plus fs1 tables (`fs1CoinLandRateW`, `fs1CoinValueW`, …) |
| BB3 | same shape as BB1; live fs3 tables from the BB3 section (`FS3_COIN_VALUE_W`, 0.395/0.35 coin-land, specials 0.05) |

Base tables on the pack: Main/Respin `coinCountW` `{61000,25000,10000,2500,1500,1000,300}`, Ante `{45500,25000,10000,2500,1500,1000,750}`, `baseCoinValueW`, `baseMultValues`. Coin-respin tables: Main `respinCoinCountW` `{829,1000,500,1}`, Ante `{8265,10000,5000,10}`, isolated Respin `{829,1000,500,400}`, plus the mode's `respinCoinValueW` and `respinMultValues`. fs1 tables are **per tower reel**: `fs1CoinLandRateW[col]`, sequential special land-rate brackets (`fs1CollectorLandRateW` / `Replicator` / `Heart` / `Mult`), `fs1CoinLandW[col]` (legacy), `fs1CoinValueW[col]`, `fs1MultValues[col]`. Live values come from the mode pack.

### 4.4 Base reelsets

`REELSETS()` registers `Main1`, `Main2`, `MainG1`, `MainG2`, `Bad1`, `Bad2`, `Respin1`, and `Bonus1`. Main (`MAIN_REELSET_W`) and Ante (`ANTE_REELSET_W`) use the same pick weights:

| Reelset | `reelsetW` |
|---------|-----------:|
| Main1 | 10000 |
| Main2 | 10000 |
| Bad1 | 3000 |
| Bad2 | 3000 |
| MainG1 | 638 |
| MainG2 | 638 |

Column weights are per symbol and reel (**H1–H3**, **L1–L5**, **WW**). Bamboo has no H4 (`SymId` / `ReelDraw` / paytable).

**Main1** (per-col weights):

| Draw | Cols 0…4 |
|------|----------|
| WW | `{0,5,5,10,10}` |
| H1 | `{10,10,1,10,100}` |
| H2 | `{20,20,10,1,100}` |
| H3 | `{25,25,1,10,100}` |
| L1 | `{50,50,25,1,100}` |
| L2 | `{50,50,1,25,100}` |
| L3 | `{100,100,100,1,100}` |
| L4 | `{100,100,1,100,100}` |
| L5 | `{100,100,100,1,100}` |

**Main2:**

| Draw | Cols 0…4 |
|------|----------|
| WW | `{0,5,5,10,10}` |
| H1 | `{15,15,10,1,100}` |
| H2 | `{25,25,1,10,100}` |
| H3 | `{25,25,10,1,100}` |
| L1 | `{50,50,1,25,100}` |
| L2 | `{50,50,25,1,100}` |
| L3 | `{100,100,1,100,100}` |
| L4 | `{100,100,100,1,100}` |
| L5 | `{100,100,1,100,100}` |

**MainG1:**

| Draw | Cols 0…4 |
|------|----------|
| WW | `{0,1,1,1,1}` |
| H1 | `{100,100,100,1,100}` |
| H2 | `{100,100,1,100,100}` |
| H3 | `{100,100,100,1,100}` |
| L1 | `{50,50,1,25,100}` |
| L2 | `{50,50,25,1,100}` |
| L3 | `{25,25,1,10,100}` |
| L4 | `{20,20,10,1,100}` |
| L5 | `{10,10,1,10,100}` |

**MainG2:**

| Draw | Cols 0…4 |
|------|----------|
| WW | `{0,1,1,1,1}` |
| H1 | `{100,100,1,100,100}` |
| H2 | `{100,100,100,1,100}` |
| H3 | `{100,100,1,100,100}` |
| L1 | `{50,50,25,1,100}` |
| L2 | `{50,50,1,25,100}` |
| L3 | `{25,25,10,1,100}` |
| L4 | `{20,20,1,10,100}` |
| L5 | `{20,20,10,1,100}` |

**Bad1:**

| Draw | Cols 0…4 |
|------|----------|
| WW | `{0,0,0,0,0}` |
| H1 | `{100,1,100,1,100}` |
| H2 | `{1,100,1,100,1}` |
| H3 | `{100,1,100,1,100}` |
| L1 | `{1,100,1,100,1}` |
| L2 | `{100,1,100,1,100}` |
| L3 | `{1,100,1,100,1}` |
| L4 | `{100,1,100,1,100}` |
| L5 | `{1,100,1,100,1}` |

**Bad2:**

| Draw | Cols 0…4 |
|------|----------|
| WW | `{0,0,0,0,0}` |
| H1 | `{1,100,1,100,1}` |
| H2 | `{100,1,100,1,100}` |
| H3 | `{1,100,1,100,1}` |
| L1 | `{100,1,100,1,100}` |
| L2 | `{1,100,1,100,1}` |
| L3 | `{100,1,100,1,100}` |
| L4 | `{1,100,1,100,1}` |
| L5 | `{100,1,100,1,100}` |

`Respin1` / `Bonus1` column weights remain **all-zero** until authored.

### 4.5 Normal fill & scaffold

`fillRemainingNormals` → `pickReelset` → for each remaining `EM` cell, `pickNormalFromReel(rng, rs, col)`:

1. If the reelset column has any positive **pay/wild** weight → weighted draw from those (skips CN/CL/etc. in normals-only mode). **Main1, Main2, MainG1, MainG2, Bad1, and Bad2 always hit this path.**
2. Else → **`pickScaffoldNormal(rng)`** — proto `BASE_POOL` pay+wild ratios **outside** `REELSETS()` (fallback for empty Respin/Bonus columns only).

Scaffold weights (pays + wild only; used when column weights are empty):

| Draw | Weight |
|------|-------:|
| H1 FIRE7 | 32 |
| H2 BELL | 63 |
| H3 CHR | 63 |
| L1 A | 95 |
| L2 K | 127 |
| L3 Q | 127 |
| L4 J | 158 |
| L5 10 | 158 |
| WW | 63 |

---

## 5. RNG sequence (implemented base board)

RNG class: `bambootower::Rng` (`cpp/rng.hpp`) — `mt19937_64`; primitive is `nextDouble()` in `[0,1)`.  
Wrappers that need no draw: `chance(0)`, `chance(1)`, `nextInt(n≤1)`, empty/all-zero weighted picks.

Below is the **draw order** for one `genBaseBoard` call. “Consume” means one `nextDouble()` (possibly via `nextInt` / `weightedIndex` / `pickWeighted`).

### 5.1 Collector

1. **`rng.chance(cfg.pCollector)`**  
   - `p ≤ 0` → false, **no draw**  
   - `p ≥ 1` → true, **no draw**  
   - else → one `nextDouble()`, true if `< p`
2. If landing: build `emptyCells` (col-major: c=0..4, r=0..2).  
   **`rng.nextInt(free.size())`** → pick collector cell (no draw if size ≤ 1).

### 5.2 Coin count

3. **`pickCoinCount` → `rng.weightedIndex(coinCountW)`**  
   - Sum of weights ≤ 0 → return 0, **no draw**  
   - else → one `nextDouble()`, index `0..6` = count  
4. Clamp count to `[0, 6]` then to `emptyCells().size()`.

### 5.3 Coin placement

5. Rebuild empty cells; **`rng.shuffle(free)`** — Fisher–Yates: for `i = n-1 .. 1`, `nextInt(i+1)` (each may consume a draw when `i+1 > 1`).
6. For each of `toPlace` coins (first `toPlace` shuffled empties):  
   **`pickBaseCoinCashValue(rng, cfg)`** → `rng.pickWeighted(cfg.baseCoinValueW)` (one draw; discrete ×bet table).

### 5.4 Remaining fill

7. **`pickReelset(rng, cfg)`**  
   - If `cfg.reelsetW` empty → `Main1`, **no draw**  
   - else → `pickWeighted(reelsetW)` (one draw) — Main and Ante defaults: Main1/Main2 @ 10000, Bad1/Bad2 @ 3000, MainG1/MainG2 @ 638
8. For each cell still `EM`, left-to-right columns then top-to-bottom rows:  
   **`pickNormalFromReel`**  
   - Reel column has normal weights → `pickWeighted` (one draw) — authored base reelsets always  
   - else → **`pickScaffoldNormal` → `pickWeighted(scaffold)`** (one draw; empty packs only)

### 5.5 After board gen

9. `evaluateLines` — deterministic.  
10. Feature branch (see §6) — may consume further RNG inside `playCoinRespin`.  
11. Max-win clamp — deterministic.

### 5.6 Default-config note

With stock Main defaults (`pCollector=0.036`, `coinCountW={61000,25000,10000,2500,1500,1000,300}`, Main and Ante `reelsetW` Main1/Main2 @ 10000, Bad1/Bad2 @ 3000, MainG1/MainG2 @ 638):

- Step 1 always draws for the collector chance.  
- Steps 3–6 draw for count, shuffle, and each coin’s cash value when coins land.  
- Step 7 draws once for the reelset pick.  
- Step 8 draws once per remaining `EM` from the chosen reelset column.  
- When Coin Respin triggers, each step draws respin coin count + placement shuffle + each new coin’s mode respin cash table (`BASE_RESPIN_COIN_VALUE_W` on Main, `ANTE_RESPIN_COIN_VALUE_W` on Ante, `RESPIN_COIN_VALUE_W` on isolated Respin).

---

## 6. Feature design (proto + C++ status)

The HTML proto is the design source for hold / respin / bonus. **Coin Respin** and **fs1 (Cash-Fall)** are live in C++ (`cpp/bonus_game.hpp`).

### 6.1 After a base board exists

1. Evaluate **line wins** (implemented) — award first.
2. Newly landed **coins** are candidates to hold; **collector** arms Coin Respin when under threshold.
3. Branch (implemented in `playBaseRound`):
   - Base hard cap: **>6 coins is fatal** (`requireBaseBoardCoinCap`). Gen clamps count to **0..6**.
   - **Exactly 6 held coins** → **fs1** (collector **optional**; kept on entry). Those **same 6 coins** cascade on their **own reel** into the **lowest empty tower slots** (values + mult hits unchanged). Never “6+”.
   - Else if **&lt;6** held: the base board has **≥1 Collector symbol** and **≥1** coin → **Coin Respin** (collector arms; **never** upgrades to fs1; pays when respins end). The land flag alone is not enough. The respin board does **not** start another respin from its own result; one session continues until respins expire or the board fills.
   - Else with 1–5 coins → roll for a panda random Cash-Fall (`pandaBonusP` by coin count 0..6: 0 / 0.005 / 0.005 / 0.0105 / 0.02 / 0.02 / 0). If that fails, roll for a panda random Coin Respin (`pandaRespinP`: 0.015).
   - Else → ordinary end; transient coins / lone collector clear (collector alone does **not** trigger). In the prototype, the panda collects these transient coins.

### 6.2 Coin Respin (live)

**Trigger (C++):** base board has a Collector symbol **and** held/placed coins **≥ 1** and **&lt; 6**. Every respin start board must still show that Collector. A respin result does not open a new respin session.
- Start with **1** (`BASE_RESPIN_START` / `cfg.baseRespinStart`); any new **coin** continues (counter stays/resets at 1); a blank step ends immediately (mid-respin MULT not wired).
- **Never** triggers Cash-Fall during or after Coin Respin, regardless of coin count.
- Armed collectors each sweep the **full** held sum when the feature ends (independent sweeps if multiple).
- Full locked board (no open cells) → **double** collect × `max(1, armedCollectors)`, ends immediately.

**Board view (math + proto):**
- **≥1** armed collector (`CL`) on the respin board.
- **Held / feature cells:** `CL` + `CN` only.
- **Open cells:** `BL` (empty) or newly placed `CN` — **no** pays, wild, or other symbols.
- On feature entry, `blankOpenRespinCells` strips leftover trigger-spin normals from open cells before the first respin step (proto mirrors this visually).

**C++ open-cell landings (procedural knobs — not `Respin1` reel weights):**

| Knob | Default | Notes |
|------|---------|--------|
| `respinCoinCountW[0..3]` | Main `{829,1000,500,1}`; Ante `{8265,10000,5000,10}`; isolated Respin `{829,1000,500,400}` | New coins per step, counts 0..3. |
| Main respin cash | `BASE_RESPIN_COIN_VALUE_W()` | ×bet cash for each new Main respin coin |
| Ante respin cash | `ANTE_RESPIN_COIN_VALUE_W()` | ×bet cash for each new Ante respin coin |
| Isolated Respin cash | `RESPIN_COIN_VALUE_W()` | aliases `BASE_COIN_VALUE_W()` |

Respin cash values are the same 0.2×–500× set as the base cash table. Weights are in section 4.3.

**On entry + per respin step (C++ `playCoinRespin`):**

1. **Entry:** blank all **open** (non-held) cells to `BL` (strip pays/wild from view).
2. Each step: blank open cells again, then roll new-coin count 0..3 via `pickRespinCoinCount` → clamp to open-cell count.
3. Shuffle open cells; place that many `CN` with `pickRespinCoinToken` (cash table); mark `held=true`.
4. **Never** replace held coins or armed collectors.
5. If no open cells remain → full-board collect and end (**no** Cash-Fall divert).
6. Else if any new coin landed → continue (`respinsLeft = baseRespinStart`); else blank step ends.

**Not wired yet (vs full HTML proto pool):** mid-respin `MULT` / extra `CL` landings (no respin MULT knobs in this pass). `Respin1` reelset stays empty.

**Entry:** `playCoinRespin` ← `playBaseRound` after `evaluateLines`.

### 6.3 fs1 / Cash-Fall Bonus (live)

- Trigger: **exactly 6 held coins on a base spin only** (collector optional), or `--mode cashfall|fs1` / **BB1** buy. **Never** from Coin Respin. **Never 6+** — base >6 is fatal.
- Coins counted **apart from** the collector; CL kept on entry if present.
- **Carry-over:** the **same 6 base coins**, **same reel**, **cascade/fall** into the **lowest empty** tower slots (bottom→top seed order). **Values + mult hits unchanged**.
- Per-reel tower capacities `TOWER_H = {3,4,5,6,7}`; board grows to 7 rows.
- Each live reel starts with **3** spins (`bonusReelSpins`).
- **Entry full towers:** after seed, any already-full tower pays and empties **before** the first spin (L→R, same as mid-bonus full-tower). Counts into banked `paidX` (low-win layer). Natural + BB1 share `playFs1`.
- Per-step (L→R): coin-first roll → resolve; then armed collectors on live reels; then **full-tower pays only on active reels**. A full dead reel stays full and uncollected until a Heart revives that same reel; the same-step full-tower pass then collects it because the reel is live again.
- **Coin-first:** Bernoulli `featureLandRate(col, coinsOnThatReel, normal=spinsLeft≤1, bankedWinX)`. While banked collector/full-tower pays this bonus (`bankedWinX`, ×bet) are **&lt; `fs1LowWinThreshold` (7.5)**, rate = **`fs1LowWinCoinLandRate` (0.56)** for every reel. Once banked ≥ 7.5, use `fs1CoinLandRateW[col]` brackets (`coinsLessThan` 1..H then H+1; authored **0.286** normal / **0.275** reduced). A coin or feature coin lands only on an empty cell. If the reel has no empty cell, nothing lands — a full reel does not turn the coin check into a Collector. Else sequential Bernoulli Coll → Repl → Heart → Mult from per-reel **round-long land-count** brackets (times that special has already landed on that reel this bonus; never decrease; entry full-tower pays do not land). First hit wins; else Blank. Gated symbols skip with no draw: empty tower skips Repl/Heart; no dead reel skips Heart; no eligible Mult skips Mult. A landed feature stays until that reel’s next spin, then disappears.
- Coin cash: `pickFs1CoinValue(col)` (that reel’s cash table). Mult: `fs1MultValues[col]` value + target draws **only when** the reel has ≥1 eligible coin (`hits < maxMultHits`); otherwise Mult still resets the counter with no RNG. Max **3** hits/coin.
- End: all reels dead → **leftover tower coins forfeited** (no closing collect).
- **BB1:** buys into fs1 with the **same 6-coin carry** as a natural base trigger (`makeFs1EntryCarryLikeBaseTrigger`: optional Main collector chance + exactly 6 coin cells/`BASE_COIN_VALUE_W` only — **no** coinCount draw, **no** reelset/EM fills); `bb1CostX = **75**` (stake = 75 × total bet). BB1 RTP/HF/variance use that stake as the denominator.
- **BB3:** same 6-coin entry carry as BB1 (`BASE_COIN_VALUE_W` and Main collector chance), then Cash-Fall with the BB3 tables and `bb3CostX = **300**`. BB3 coin-land brackets are **0.395** normal / **0.35** reduced, and BB3 specials are **0.05**.

**Card vs proto disagreements / open items** (reported, not invented):

| Topic | Card | Proto / engine |
|-------|------|----------------|
| Trigger | “6+” | **Exactly 6** (base hard cap; user clarification) |
| Bonus RTP aim | ~66% of total | Proto comment historically ~46% bucket |
| Coin on full tower | older card: → Collector | **Current engine and proto:** no empty cell, nothing lands |
| Empty-tower Heart/Repl | both 0% | Engine and proto skip Heart and Replicator on an empty tower |
| Heart with all reels live | (unspecified) | Heart is skipped until ≥1 reel is dead |
| Coin / Mult value sets | older card: “0.2x–50x” / “2x–8x” | Current coins **0.2×–500×**; `MULT_VALUES` is 2–10 |
| BB1 cost | — | **75×** total bet (user-set) |
| BB3 cost | — | **300×** total bet; own fs3 tables |

---

## 7. What is live vs stubbed

| Area | Status | Entry points |
|------|--------|----------------|
| Types, RNG, config, CLI, stats CSV | Live | `types.hpp`, `rng.hpp`, `config.hpp`, `main.cpp`, `sim.hpp`, `stats.hpp` |
| Board gen order (CL → CN → fill) | Live | `genBaseBoard` |
| Main1/Main2/MainG1/MainG2/Bad1/Bad2 reelset fill | Live | `makeReelsetMain1/2`, `makeReelsetMainG1/2`, `makeReelsetBad1/2`, `pickNormalFromReel` |
| Scaffold normal fill | Live (empty columns only) | `pickScaffoldNormal` |
| 30-line eval + paytable | Live | `evaluateLines`, `paytableTotalBet`, `PAYLINES()` |
| `REELSETS()` base weights | Authored | `REELSETS()` — do not retune unless asked |
| Respin1 / Bonus1 weights | Empty zeros | until authored |
| Coin Respin loop | **Live** (no fs1 upgrade) | `playCoinRespin` ← `playBaseRound` |
| fs1 / Cash-Fall loop | **Live** (card roll knobs + proto values) | `playFs1` ← base exactly-6 / BB1 / BB3 / cashfall |
| BB1 buy | **Live** (75× stake) | `playBb1Buy` / `--mode bb1` |
| BB3 buy | **Live** (300× stake; BB1-like flow) | `playBb3Buy` / `--mode bb3` |
| Mid-respin MULT / extra CL | Stub | no knobs this pass |

---

## 8. Sim hit-frequency reporting

Paid-spin hit frequencies (denominator = `spins`) are aggregated in `Stats` / `SimReport` and printed in the CSV summary + stderr progress:

| Label | Counter | Definition |
|-------|---------|------------|
| `overall_hit_freq` | `hits` / `hitRate` | `lineWin > 0` **and/or** `collectWin > 0` |
| `line_hit_freq` | `baseHits` / `lineHitRate` | `lineWin > 0` |
| `base_coin_hit_freq` | `collectHits` / `baseCoinHitRate` | `collectWin > 0` (Coin Respin collect on base path) |
| `fs1_hit_freq` | `fs1Hits` / `fs1HitRate` | natural/force fs1 with `bonusWin > 0` |
| `bb1_hit_freq` | `bb1Hits` / `bb1HitRate` | BB1 buy with `bonusWin > 0` |
| `bb3_hit_freq` | `bb3Hits` / `bb3HitRate` | BB3 buy with `bonusWin > 0` |
| `base_to_bonus_hf` | `fs1Bonus.entriesNatural` / `baseToBonusHf` | Natural fs1 entries from the base game, divided by base spins. `odds_pct` is that share × 100, same style as the other hit-frequency rows. |

RTP rows include `fs1` / `cashfall` (natural/force) and separate `bb1` and `bb3`. Coin Respin trigger rate remains `collect` / `coin_respin`. Main and Ante result files also include `line_sym` and `max_win_base` rows.

## 8b. Sim variance reporting

Population Var(win/bet) per paid spin (`E[X²] − E[X]²`), aggregated in `Stats` and printed in the CSV summary (`avg_x` column) + stderr variance summary:

| Label | Method | Definition |
|-------|--------|------------|
| `total_variance` | `varianceTotal()` | Var(total ×bet) |
| `base_variance` | `varianceBase()` | Var(line + collect ×bet); excludes fs1 |
| `line_variance` | `varianceLine()` | Var(line ×bet) |
| `base_coin_variance` | `varianceCollect()` | Var(collect ×bet) — Coin Respin collect |
| `fs1_variance` | `varianceFs1()` | Var(fs1 ×bet) |
| `bb1_variance` | `varianceBb1()` | Var(BB1-buy fs1 ×bet) |
| `bb3_variance` | `varianceBb3()` | Var(BB3-buy fs1 ×bet) |

Moments accumulate in `Stats::recordSpin` (`sumX` / `sumBaseX` / `sumLineX` / `sumCollectX` / `sumFeatX` / `sumBb1X` / `sumBb3X` + squares, `paidCount`).

## 8c. fs1 bonus-game detail

BB1 and BB3 are entries into the same fs1 bonus, so bonus detail is pooled in one place for every entry. `fs1` lists the pooled entry count, then `entries_natural`, `entries_bb1`, and `entries_bb3`. Forced `--mode cashfall|fs1` entries are also counted as `entries_force` when that mode is used. `fs1_win` is average ×bet by reel 1–5, then overall. `fs1_odds` is reel 1–5 then overall: `odds_pct` is the share of rolls, `avg_x` is occurrences per bonus, and `rtp_pct` is the share of bonuses where the symbol appeared. `fs1_spins` is reel 1–5 then overall: `avg_x` is average spins and `hits` is the max; overall `hits` is max steps and `avg_x` is average rolls per bonus. The `steps` row stores max steps in `hits` and average steps in `avg_x`. Wins are collector and full-tower payouts attributed to the reel that pays. Symbol counts use the resolved roll. A full reel with no empty cell lands nothing; it does not count as a Collector. Summary keeps BB1 RTP, hit frequency, and variance against the 75× stake, BB3 against the 300× stake, and natural fs1 RTP on the main path. The same pooled block prints on stderr after the variance summary. The proto version is v0.0.9 (header, title, file meta, game card, and Stats tab). The proto Stats tab follows the wild-descent / coin-smack layout: mode buttons, KPI cards, an RTP split, win_range and base_win_range charts (odds_pct bars, rtp_pct curve), and section tables whose labels and columns match the CSV (`section`, `label`, `hits`, `odds_pct`, `avg_x`, `rtp_pct`). Sim results from `cpp/results/bamboo_tower_main_stats.txt`, `bamboo_tower_ante_stats.txt`, `bamboo_tower_bb1_stats.txt`, and `bamboo_tower_bb3_stats.txt` are embedded by `python3 scripts/sync_proto_stats.py`, and a results CSV can also be loaded from the tab. Below that, the same rows are computed from the proto session spins. Manual spins, auto spins, Ante spins, BB1 buys, BB3 buys, and the 1K / 5K / 10K / 100K and Run simulation buttons all add to one live session. Main, Ante, BB1, and BB3 rounds share that session. The Live Session Stats panel and the Stats tab session sampler update from that session after each spin and each sim. Running a sim, switching mode, and re-rendering Stats leave the session in place. Reset Session is the only clear. A finished bulk run writes a log line with the run count and the current session RTP. Certified C++ results stay in their own block. `entries_force` stays 0 in the session because the proto has no cashfall/fs1 force mode; it appears when a loaded results file contains it. Session `meta,seconds` is elapsed session time, and session `meta,mode` lists the modes played. Main and Ante result files include `line_sym` and `max_win_base` rows. Base symbol frequency rows are not written by the current results files.

## 9. How to run

```bash
cd /Users/prakhyatsood/Documents/GitHub/bamboo-tower-math

# Sanity (required after config / board-gen edits)
./scripts/run_sanity_checks.sh

# Main-mode sim (authored reelset fill → base-line RTP)
cd cpp
c++ -std=c++17 -O2 -pthread -o bamboo-tower main.cpp
./bamboo-tower --mode main --spins 50000 --threads 1
```

Interactive proto:

```bash
open proto/bamboo-tower.html
```

---

## 10. Key file map

| Path | Role |
|------|------|
| `cpp/types.hpp` | Geometry, symbols, modes, `RoundResult` |
| `cpp/rng.hpp` | RNG API / draw primitives |
| `cpp/config.hpp` | Knobs, paytable, paylines, reelsets, scaffold |
| `cpp/base_game.hpp` | `genBaseBoard`, `evaluateLines`, `playBaseRound` (feature branch) |
| `cpp/bonus_game.hpp` | `playCoinRespin` and Cash-Fall / fs1 (live) |
| `cpp/stats.hpp` | Accumulators incl. HF counters + ×bet variance moments |
| `cpp/sim.hpp` | `playSpin`, `runSim`, CSV report + HF / variance summary |
| `cpp/main.cpp` | CLI |
| `cpp/test_bamboo_tower.cpp` | Sanity harness |
| `proto/bamboo-tower.html` | Live visual proto (v0.0.9) — cheats rejection-sample real `genBaseBoard` / `pickFs1StepRoll` |
| `proto/coin-collector-cashfall-proto7-visual.html` | Design reference |
| `docs/bamboo-tower-base-notes.md` | Short status notes |

### Proto cheats (rejection sampling)

Arm a cheat, then spin (or advance fs1). Every listed cheat rejection-samples real `genBaseBoard` / `pickFs1StepRoll` (same pack weights) until the condition hits — cap **200k**, log attempt count, fallback if missed. No scripted boards. Mid-respin MULT / expanding-symbol / payout-catalog demos were **removed** (no live mechanic). Use fs1 **Bonus Multiplier** for real MULT sampling.

---

## 11. Alignment checklist for math / proto work

1. Keep **`genBaseBoard` RNG order** stable (section 5) or update this guide + tests together.  
2. Do **not** retune `REELSETS()` weights unless explicitly asked; authored base sets are Main1, Main2, MainG1, MainG2, Bad1, and Bad2 (bamboo symbols only).  
3. Coin Respin / Cash-Fall hook after `evaluateLines` in `playBaseRound` and mirror proto branch rules (section 6).  
4. Base-gen coins use **`pickBaseCoinToken`** (`baseCoinValueW` cash); respin new coins use **`pickRespinCoinToken`** (`respinCoinValueW` cash); fs1 landed coins use **`pickFs1CoinValue(col)`** (that reel’s cash table). No jackpots. Multiplier lists are `baseMultValues`, `respinMultValues`, and per-reel `fs1MultValues[col]` (each reel starts as `MULT_VALUES()`).  
5. Prefer absolute entry-point names above when discussing parity with the HTML proto.
