#pragma once

/**
 * Bamboo Tower — Coin Respin + fs1 (Cash-Fall towers) + BB1 buy.
 *
 * Coin Respin (base feature, live): unchanged — never upgrades to fs1.
 *
 * fs1 / Cash-Fall Bonus (card Blueprint C/D + cashfall proto):
 *   - Natural trigger: exactly 6 held coins on a base spin only (CL optional).
 *     Never "6+" — base >6 is a fatal error; trigger equality is exact.
 *   - Never from Coin Respin.
 *   - BB1 buy: enters fs1 with the same 6-coin carry as a natural base trigger
 *     (base placement + BASE_COIN_VALUE_W; Config::bb1CostX default 75×).
 *   - BB3 buy: same 6-coin fs1 entry as BB1 for now (copied BB3 tables;
 *     Config::bb3CostX default 300×).
 *   - Towers: heights TOWER_H={3,4,5,6,7}; board grows to 7 rows.
 *   - Carry: the same 6 base coins, same reel, cascade/fall into the lowest
 *     empty tower slots (bottom-up stack). Values + mult hits unchanged.
 *   - Per-reel 3-spin counters (Config::bonusReelSpins).
 *   - Per-step: live reels roll L→R; armed collectors (live); full-tower pays
 *     only on an **active** reel. A full dead reel stays full and uncollected
 *     until a Heart revives that same reel; the same-step full-tower pass then
 *     collects it because the reel is live again.
 *   - Per live reel step (coin-first):
 *       1) Bernoulli coin-land via featureLandRate(col, coinsOnThatReel,
 *          normal=spinsLeft<=1, bankedWinX) — while banked pays (×bet) are
 *          below fs1LowWinThreshold use fs1LowWinCoinLandRate; else brackets
 *          from Config::fs1CoinLandRateW[col].
 *          Success + empty cell → Coin. No empty cell → nothing lands.
 *       2) Else sequential Bernoulli specials (Coll → Repl → Heart → Mult)
 *          from per-reel count brackets; first hit wins, else Blank. Gated
 *          symbols (empty→skip Repl/Heart; no dead→skip Heart; no eligible
 *          Mult→skip Mult) cost no draw.
 *   - Normal coins and feature coins (Collector, Replicator, Heart,
 *     Multiplier) land on an empty cell first. A feature then does its
 *     action and stays in that cell until this reel's next spin, then it
 *     disappears. A feature that lands resets this reel's spin count.
 *     No empty cell → the feature cannot land. There is no full-reel
 *     conversion of a coin into a Collector.
 *   - Coin cash: pickFs1CoinValue(col).
 *   - Mult: lands on an empty cell, then Config::fs1MultValues[col] —
 *     value + target draws only when the tower has at least one eligible
 *     coin (hits < maxMultHits). Mult is skipped when no coin can be boosted.
 *   - End: all reels dead → leftover tower coins forfeited (no closing collect).
 *   - BB1 entry carry: collector + exactly 6 coin positions/values only
 *     (no coinCount draw, no reelset/EM fills) — see
 *     makeFs1EntryCarryLikeBaseTrigger.
 *   - After carry seed, before first spin: any already-full **active** tower
 *     pays L→R (same full-tower payout as Step C); banked paidX includes it.
 *     Entry reels start live, so every full entry tower still pays.
 */

#include "config.hpp"
#include "rng.hpp"
#include "stats.hpp"
#include "types.hpp"

#include <array>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace bambootower {

struct FeatureResult {
  double boardX = 0.0;  // × total bet from fs1
  int steps = 0;
  int towersCashed = 0;
  bool winCapReached = false;
};

struct CoinRespinResult {
  double collectX = 0.0;
  int steps = 0;
  int heldAtEnd = 0;
  int armedCollectors = 0;
  bool fullBoard = false;
  bool cashFall = false; // unused: fs1 never triggers from Coin Respin
  Board board{};
};

/** Held coin carried into an fs1 tower (same-reel, bottom-up). */
struct CarryCoin {
  int col = 0;
  double value = 0.0;
  int hits = 0;
};

/** Round-long land counts per special on one reel (never decrease mid-bonus). */
struct Fs1SpecialCounts {
  int collector = 0;
  int replicator = 0;
  int heart = 0;
  int mult = 0;
};

/** Feature coin sitting in one tower cell until that reel's next spin. */
struct Fs1LandedFeature {
  Fs1Roll kind = Fs1Roll::Blank; // Blank = no feature coin in the tower
  int slot = -1;                 // cell index from the bottom
  int rolledMult = 0;            // Multiplier face value, else 0
};

struct TowerState {
  std::array<std::vector<Coin>, COLS> towers{};
  /** Slot of towers[c][i], from the bottom. Empty means dense 0..size-1. */
  std::array<std::vector<int>, COLS> coinSlots{};
  std::array<Fs1LandedFeature, COLS> landedFeature{};
  std::array<int, COLS> spinsLeft{};
  std::array<bool, COLS> dead{};
  std::array<bool, COLS> pendingCollector{};
  /**
   * Per-reel, per-special land history this bonus (0 at start).
   * Incremented when that special resolves on the reel; never reset on
   * collect / death / revive / empty. Entry full-tower pays do not land.
   */
  std::array<Fs1SpecialCounts, COLS> specialLandCounts{};
};

inline TowerState makeFreshTowers(const Config& cfg) {
  TowerState t;
  const int spins = cfg.bonusReelSpins > 0 ? cfg.bonusReelSpins : BONUS_REEL_SPINS;
  for (int c = 0; c < COLS; ++c) {
    t.spinsLeft[static_cast<size_t>(c)] = spins;
    t.dead[static_cast<size_t>(c)] = false;
    t.pendingCollector[static_cast<size_t>(c)] = false;
    t.landedFeature[static_cast<size_t>(c)] = Fs1LandedFeature{};
    t.coinSlots[static_cast<size_t>(c)].clear();
    t.specialLandCounts[static_cast<size_t>(c)] = Fs1SpecialCounts{};
  }
  return t;
}

inline int towerCapacity(int c) {
  if (c < 0 || c >= COLS) return 0;
  return TOWER_H[static_cast<size_t>(c)];
}

inline std::vector<std::pair<int, int>> openRespinCells(const Board& g) {
  std::vector<std::pair<int, int>> out;
  out.reserve(static_cast<size_t>(COLS * ROWS));
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r)
      if (!g[static_cast<size_t>(c)][static_cast<size_t>(r)].held)
        out.emplace_back(c, r);
  return out;
}

inline int countHeldCoins(const Board& g) {
  int n = 0;
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r) {
      const Cell& cell = g[static_cast<size_t>(c)][static_cast<size_t>(r)];
      if (cell.held && isCoin(cell.sym)) ++n;
    }
  return n;
}

inline int countArmedCollectors(const Board& g) {
  int n = 0;
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r) {
      const Cell& cell = g[static_cast<size_t>(c)][static_cast<size_t>(r)];
      if (cell.held && isCollector(cell.sym)) ++n;
    }
  return n;
}

inline double heldCoinSumX(const Board& g) {
  double sum = 0.0;
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r) {
      const Cell& cell = g[static_cast<size_t>(c)][static_cast<size_t>(r)];
      if (cell.held && isCoin(cell.sym)) sum = round2(sum + cell.coinValue);
    }
  return sum;
}

inline void clearHeldFeatureCells(Board& g) {
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r) {
      Cell& cell = g[static_cast<size_t>(c)][static_cast<size_t>(r)];
      if (!cell.held) continue;
      if (isCoin(cell.sym) || isCollector(cell.sym)) {
        cell.sym = SymId::BL;
        cell.coinValue = 0.0;
        cell.multHits = 0;
        cell.rolledMult = 0;
        cell.held = false;
      }
    }
}

inline void blankOpenRespinCells(Board& g) {
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r) {
      Cell& cell = g[static_cast<size_t>(c)][static_cast<size_t>(r)];
      if (cell.held) continue;
      cell.sym = SymId::BL;
      cell.coinValue = 0.0;
      cell.multHits = 0;
      cell.rolledMult = 0;
    }
}

inline bool isRespinViewSym(SymId id) {
  return isCoin(id) || isCollector(id) || isBlank(id);
}

inline bool boardIsRespinViewOnly(const Board& g) {
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r)
      if (!isRespinViewSym(g[static_cast<size_t>(c)][static_cast<size_t>(r)].sym))
        return false;
  return true;
}

inline double collectBaseMultiX(const Board& g, int armedCount) {
  if (armedCount <= 0) return 0.0;
  return round2(heldCoinSumX(g) * static_cast<double>(armedCount));
}

inline double collectBaseFullBoardX(const Board& g, int armedCount) {
  const int mult = 2 * (armedCount > 0 ? armedCount : 1);
  return round2(heldCoinSumX(g) * static_cast<double>(mult));
}

inline bool boardTriggersCashFall(const Board& g, int coinThreshold) {
  return countHeldCoins(g) == coinThreshold;
}

inline bool boardTriggersFs1(const Board& g, int coinThreshold) {
  return boardTriggersCashFall(g, coinThreshold);
}

/**
 * Extract the exact held base coins for fs1 carry.
 * Per reel, walk bottom → top (row ROWS-1 .. 0) so coins cascade/fall into
 * the lowest empty tower slots first; values and mult hits unchanged.
 */
inline std::vector<CarryCoin> extractCarryCoins(const Board& g) {
  std::vector<CarryCoin> out;
  for (int c = 0; c < COLS; ++c) {
    for (int r = ROWS - 1; r >= 0; --r) {
      const Cell& cell = g[static_cast<size_t>(c)][static_cast<size_t>(r)];
      if (!(cell.held && isCoin(cell.sym))) continue;
      CarryCoin cc;
      cc.col = c;
      cc.value = cell.coinValue;
      cc.hits = cell.multHits;
      out.push_back(cc);
    }
  }
  return out;
}

/** Direct test pushes leave coinSlots empty; treat those coins as dense from the bottom. */
inline void syncCoinSlots(TowerState& t, int c) {
  if (c < 0 || c >= COLS) return;
  auto& coins = t.towers[static_cast<size_t>(c)];
  auto& slots = t.coinSlots[static_cast<size_t>(c)];
  if (slots.size() == coins.size()) return;
  slots.resize(coins.size());
  for (size_t i = 0; i < coins.size(); ++i) slots[i] = static_cast<int>(i);
}

inline bool towerSlotOccupied(TowerState& t, int c, int slot) {
  syncCoinSlots(t, c);
  const auto& feat = t.landedFeature[static_cast<size_t>(c)];
  if (feat.kind != Fs1Roll::Blank && feat.slot == slot) return true;
  for (int s : t.coinSlots[static_cast<size_t>(c)])
    if (s == slot) return true;
  return false;
}

inline int towerOccupiedCount(TowerState& t, int c) {
  if (c < 0 || c >= COLS) return 0;
  syncCoinSlots(t, c);
  int n = static_cast<int>(t.towers[static_cast<size_t>(c)].size());
  if (t.landedFeature[static_cast<size_t>(c)].kind != Fs1Roll::Blank) ++n;
  return n;
}

inline bool towerHasEmptyCell(TowerState& t, int c) {
  return towerOccupiedCount(t, c) < towerCapacity(c);
}

inline int lowestEmptyTowerSlot(TowerState& t, int c) {
  if (c < 0 || c >= COLS) return -1;
  const int cap = towerCapacity(c);
  for (int slot = 0; slot < cap; ++slot)
    if (!towerSlotOccupied(t, c, slot)) return slot;
  return -1;
}

inline bool placeCoinOnReel(TowerState& t, int c, const Coin& coin) {
  const int slot = lowestEmptyTowerSlot(t, c);
  if (slot < 0) return false;
  auto& coins = t.towers[static_cast<size_t>(c)];
  auto& slots = t.coinSlots[static_cast<size_t>(c)];
  size_t at = slots.size();
  for (size_t i = 0; i < slots.size(); ++i) {
    if (slots[i] > slot) {
      at = i;
      break;
    }
  }
  coins.insert(coins.begin() + static_cast<std::ptrdiff_t>(at), coin);
  slots.insert(slots.begin() + static_cast<std::ptrdiff_t>(at), slot);
  return true;
}

inline bool placeFeatureOnReel(TowerState& t, int c, Fs1Roll kind, int rolledMult) {
  const int slot = lowestEmptyTowerSlot(t, c);
  if (slot < 0) return false;
  Fs1LandedFeature feat;
  feat.kind = kind;
  feat.slot = slot;
  feat.rolledMult = rolledMult;
  t.landedFeature[static_cast<size_t>(c)] = feat;
  return true;
}

/** Next spin of this reel: the previous feature coin disappears. */
inline void clearLandedFeature(TowerState& t, int c) {
  if (c < 0 || c >= COLS) return;
  const size_t ci = static_cast<size_t>(c);
  if (t.landedFeature[ci].kind == Fs1Roll::Collector)
    t.pendingCollector[ci] = false;
  t.landedFeature[ci] = Fs1LandedFeature{};
}

/** Coins from the bottom slot upward (replicator source order). */
inline std::vector<Coin> coinsBottomUp(TowerState& t, int c) {
  syncCoinSlots(t, c);
  return t.towers[static_cast<size_t>(c)];
}

/** Seed towers from carry — same reel, lowest empty slot, values unchanged. */
inline void seedTowersFromCarry(TowerState& t, const std::vector<CarryCoin>& carry) {
  for (const CarryCoin& cc : carry) {
    if (cc.col < 0 || cc.col >= COLS) continue;
    Coin coin;
    coin.value = cc.value; // unchanged from base
    coin.hits = cc.hits;
    placeCoinOnReel(t, cc.col, coin);
  }
}

inline bool anyFs1ReelLive(const TowerState& t) {
  for (int c = 0; c < COLS; ++c)
    if (!t.dead[static_cast<size_t>(c)]) return true;
  return false;
}

inline double towerSumX(const std::vector<Coin>& tower) {
  double sum = 0.0;
  for (const Coin& co : tower) sum = round2(sum + co.value);
  return sum;
}

inline void forfeitTowerCoins(TowerState& t) {
  for (int c = 0; c < COLS; ++c) {
    t.towers[static_cast<size_t>(c)].clear();
    t.coinSlots[static_cast<size_t>(c)].clear();
    t.landedFeature[static_cast<size_t>(c)] = Fs1LandedFeature{};
    t.pendingCollector[static_cast<size_t>(c)] = false;
  }
}

/**
 * Coin Respin loop — live. Never upgrades to fs1.
 */
/** Current rule: a Coin Respin starts only from the base board, with at least
 *  one Collector symbol and at least one coin, and fewer than 6 coins.
 *  The respin board does not start another respin from its own result. */
inline void requireCoinRespinStart(const Board& g) {
  int collectors = 0;
  int coins = 0;
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r) {
      const SymId sym = g[static_cast<size_t>(c)][static_cast<size_t>(r)].sym;
      if (isCollector(sym)) ++collectors;
      if (isCoin(sym)) ++coins;
    }
  if (collectors < 1 || coins < 1) {
    throw std::logic_error(
        "bamboo-tower: Coin Respin start requires >=1 Collector and >=1 coin");
  }
}

inline int countCollectorSymbols(const Board& g) {
  int n = 0;
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r)
      if (isCollector(g[static_cast<size_t>(c)][static_cast<size_t>(r)].sym)) ++n;
  return n;
}

/** Keep every Collector held so entry blanking cannot strip the symbol. */
inline void holdCollectorsForRespin(Board& g) {
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r) {
      Cell& cell = g[static_cast<size_t>(c)][static_cast<size_t>(r)];
      if (isCollector(cell.sym)) cell.held = true;
    }
}

inline CoinRespinResult playCoinRespin(Rng& rng, const Config& cfg, Board board,
                                       int armedCollectors) {
  requireCoinRespinStart(board);
  holdCollectorsForRespin(board);
  CoinRespinResult out;
  out.board = board;
  out.armedCollectors = armedCollectors > 0 ? armedCollectors : countArmedCollectors(out.board);
  if (out.armedCollectors <= 0) out.armedCollectors = countCollectorSymbols(out.board);

  blankOpenRespinCells(out.board);
  if (countCollectorSymbols(out.board) < 1) {
    throw std::logic_error(
        "bamboo-tower: Coin Respin board lost its Collector symbol");
  }

  int respinsLeft = cfg.baseRespinStart;
  if (respinsLeft < 1) respinsLeft = BASE_RESPIN_START;

  while (respinsLeft > 0) {
    ++out.steps;
    blankOpenRespinCells(out.board);

    auto open = openRespinCells(out.board);
    int toPlace = pickRespinCoinCount(rng, cfg.respinCoinCountW);
    if (toPlace < 0) toPlace = 0;
    if (toPlace > 3) toPlace = 3;
    if (toPlace > static_cast<int>(open.size())) toPlace = static_cast<int>(open.size());

    rng.shuffle(open);
    for (int i = 0; i < toPlace; ++i) {
      const int c = open[static_cast<size_t>(i)].first;
      const int r = open[static_cast<size_t>(i)].second;
      Cell& cell = out.board[static_cast<size_t>(c)][static_cast<size_t>(r)];
      cell.sym = SymId::CN;
      const BaseCoinToken tok = pickRespinCoinToken(rng, cfg);
      cell.coinValue = tok.value;
      cell.multHits = 0;
      cell.rolledMult = 0;
      cell.held = true;
    }

    if (openRespinCells(out.board).empty()) {
      out.fullBoard = true;
      out.collectX = collectBaseFullBoardX(out.board, out.armedCollectors);
      clearHeldFeatureCells(out.board);
      out.heldAtEnd = 0;
      return out;
    }

    // baseRespinStart=1: any new coin continues (reset to 1); blank step ends.
    if (toPlace > 0) {
      respinsLeft = cfg.baseRespinStart;
      if (respinsLeft < 1) respinsLeft = BASE_RESPIN_START;
    } else {
      --respinsLeft;
    }
  }

  out.collectX = collectBaseMultiX(out.board, out.armedCollectors);
  clearHeldFeatureCells(out.board);
  out.heldAtEnd = 0;
  return out;
}

/**
 * Land-rate bracket counts = how many times that special has already landed
 * on this reel this bonus (round-long history). Never decreases mid-bonus.
 */
inline Fs1SpecialCounts fs1SpecialCountsOnReel(const TowerState& t, int col) {
  if (col < 0 || col >= COLS) return Fs1SpecialCounts{};
  return t.specialLandCounts[static_cast<size_t>(col)];
}

/** Increment land history after a special resolves on `col` (Coin/Blank: no-op). */
inline void noteFs1SpecialLand(TowerState& t, int col, Fs1Roll roll) {
  if (col < 0 || col >= COLS) return;
  Fs1SpecialCounts& c = t.specialLandCounts[static_cast<size_t>(col)];
  switch (roll) {
    case Fs1Roll::Collector: ++c.collector; break;
    case Fs1Roll::Replicator: ++c.replicator; break;
    case Fs1Roll::Heart: ++c.heart; break;
    case Fs1Roll::Mult: ++c.mult; break;
    default: break;
  }
}

/**
 * Non-coin fs1 roll: sequential Bernoulli Coll → Repl → Heart → Mult.
 * First hit wins; none → Blank. Gated symbols are skipped with **no** draw:
 *   Repl/Heart skipped on empty tower; Heart skipped when no reel is dead;
 *   Mult skipped when no eligible coin (hits < maxMultHits).
 * Rates from per-reel count brackets on Config.
 */
inline Fs1Roll pickFs1NonCoinRoll(Rng& rng, const Config& cfg, int col,
                                  bool towerEmpty, bool anyDeadReel,
                                  const Fs1SpecialCounts& counts,
                                  bool multEligible) {
  col = clampFs1Col(col);
  const size_t ci = static_cast<size_t>(col);

  const double pColl =
      fs1SpecialLandRate(cfg.fs1CollectorLandRateW[ci], counts.collector);
  if (rng.chance(pColl)) return Fs1Roll::Collector;

  if (!towerEmpty) {
    const double pRepl =
        fs1SpecialLandRate(cfg.fs1ReplicatorLandRateW[ci], counts.replicator);
    if (rng.chance(pRepl)) return Fs1Roll::Replicator;
  }

  if (!towerEmpty && anyDeadReel) {
    const double pHeart =
        fs1SpecialLandRate(cfg.fs1HeartLandRateW[ci], counts.heart);
    if (rng.chance(pHeart)) return Fs1Roll::Heart;
  }

  if (multEligible) {
    const double pMult =
        fs1SpecialLandRate(cfg.fs1MultLandRateW[ci], counts.mult);
    if (rng.chance(pMult)) return Fs1Roll::Mult;
  }

  return Fs1Roll::Blank;
}

/** Test/helper overload — empty special counts; Mult eligible unless tower empty. */
inline Fs1Roll pickFs1NonCoinRoll(Rng& rng, const Config& cfg, int col,
                                  bool towerEmpty, bool anyDeadReel = true) {
  return pickFs1NonCoinRoll(rng, cfg, col, towerEmpty, anyDeadReel, Fs1SpecialCounts{},
                            /*multEligible=*/!towerEmpty);
}

/**
 * One live-reel fs1 outcome (coin-first):
 *   Bernoulli featureLandRate(…, bankedWinX) → Coin when an empty cell exists;
 *   else pickFs1NonCoinRoll (sequential specials).
 *   No empty cell → Blank. A coin or feature cannot land, and a full reel
 *   does not turn the coin check into a Collector.
 */
inline Fs1Roll pickFs1StepRoll(Rng& rng, const Config& cfg, int col,
                               int coinsOnReel, int spinsLeft, bool towerEmpty,
                               bool towerFull, double bankedWinX,
                               bool anyDeadReel, const Fs1SpecialCounts& counts,
                               bool multEligible) {
  col = clampFs1Col(col);
  const bool normal = spinsLeft <= 1;
  const double rate = featureLandRate(cfg, col, coinsOnReel, normal, bankedWinX);
  if (rng.chance(rate))
    return towerFull ? Fs1Roll::Blank : Fs1Roll::Coin;
  const Fs1Roll special = pickFs1NonCoinRoll(
      rng, cfg, col, towerEmpty, anyDeadReel, counts, multEligible);
  if (towerFull && special != Fs1Roll::Blank) return Fs1Roll::Blank;
  return special;
}

/** Convenience for tests: empty counts, mult eligible unless tower empty. */
inline Fs1Roll pickFs1StepRoll(Rng& rng, const Config& cfg, int col,
                               int coinsOnReel, int spinsLeft, bool towerEmpty,
                               bool towerFull, double bankedWinX = -1.0,
                               bool anyDeadReel = true) {
  Fs1SpecialCounts counts{};
  return pickFs1StepRoll(rng, cfg, col, coinsOnReel, spinsLeft, towerEmpty,
                         towerFull, bankedWinX, anyDeadReel, counts,
                         /*multEligible=*/!towerEmpty);
}

/** @deprecated Prefer pickFs1StepRoll — kept for call sites that lack spin state. */
inline Fs1Roll pickFs1Roll(Rng& rng, const Config& cfg, int col, bool towerEmpty,
                           bool towerFull) {
  // Assume reduced band (spinsLeft > 1) and coins from empty/full flags only.
  const int coins = towerFull ? towerCapacity(col) : (towerEmpty ? 0 : 1);
  return pickFs1StepRoll(rng, cfg, col, coins, /*spinsLeft=*/2, towerEmpty,
                         towerFull, /*bankedWinX=*/0.0, /*anyDeadReel=*/true);
}

/** True if any tower reel is currently dead (Heart gate). */
inline bool anyFs1ReelDead(const TowerState& t) {
  for (int c = 0; c < COLS; ++c)
    if (t.dead[static_cast<size_t>(c)]) return true;
  return false;
}

/** Boost one random eligible tower coin (hits < maxHits). Returns nullptr if none. */
inline Coin* boostFs1TowerCoin(Rng& rng, std::vector<Coin>& tower, int maxHits) {
  std::vector<Coin*> eligible;
  for (Coin& c : tower)
    if (c.hits < maxHits) eligible.push_back(&c);
  if (eligible.empty()) return nullptr;
  return rng.pick(eligible);
}

inline double payAndEmptyTower(TowerState& t, int c, int& towersCashed) {
  auto& tower = t.towers[static_cast<size_t>(c)];
  if (tower.empty()) return 0.0;
  const double x = towerSumX(tower);
  tower.clear();
  t.coinSlots[static_cast<size_t>(c)].clear();
  t.pendingCollector[static_cast<size_t>(c)] = false;
  ++towersCashed;
  return x;
}

inline bool towerIsFull(const TowerState& t, int c) {
  if (c < 0 || c >= COLS) return false;
  return static_cast<int>(t.towers[static_cast<size_t>(c)].size()) >=
         towerCapacity(c);
}

/** True if any live reel is at capacity. A full dead reel is allowed. */
inline bool anyFullLiveTower(const TowerState& t) {
  for (int c = 0; c < COLS; ++c) {
    if (t.dead[static_cast<size_t>(c)]) continue;
    if (towerIsFull(t, c)) return true;
  }
  return false;
}

/** True if any reel (live or dead) is at capacity. */
inline bool anyFullTower(const TowerState& t) {
  for (int c = 0; c < COLS; ++c)
    if (towerIsFull(t, c)) return true;
  return false;
}

/**
 * Full-tower collect for every active reel at capacity (L→R).
 * A full dead reel stays full and uncollected. Counts into paidX / low-win bank.
 */
inline void payAllFullTowers(TowerState& t, double& paidX, int& towersCashed,
                             Fs1BonusTrace* trace = nullptr) {
  for (int c = 0; c < COLS; ++c) {
    if (t.dead[static_cast<size_t>(c)]) continue;
    if (!towerIsFull(t, c)) continue;
    const double x = payAndEmptyTower(t, c, towersCashed);
    if (trace) trace->noteWin(c, x);
    paidX = round2(paidX + x);
  }
}

inline void requireNoFullTower(const TowerState& t, const char* where) {
  if (!anyFullLiveTower(t)) return;
  throw std::logic_error(
      std::string("bamboo-tower: full live tower left uncollected after ") + where);
}

/**
 * One fs1 bonus step (card Blueprint D + cashfall proto bonusStep).
 * Accumulates ×bet into `paidX`. Optional trace records resolved rolls,
 * spins, and collector / full-tower payouts on the reel that pays.
 */
inline void fs1Step(Rng& rng, const Config& cfg, TowerState& t, double& paidX,
                    int& towersCashed, Fs1BonusTrace* trace = nullptr) {
  const int startSpins = cfg.bonusReelSpins > 0 ? cfg.bonusReelSpins : BONUS_REEL_SPINS;
  const int maxHits = cfg.maxMultHits > 0 ? cfg.maxMultHits : MAX_MULT_HITS;

  // 1–2. Live reels roll + resolve L→R (Heart revive can unlock a rightward reel).
  for (int c = 0; c < COLS; ++c) {
    const size_t ci = static_cast<size_t>(c);
    if (t.dead[ci]) continue;

    // Previous feature coin disappears with this reel's next spin, then the reel rolls.
    clearLandedFeature(t, c);

    auto& tower = t.towers[ci];
    const int coinsOnReel = static_cast<int>(tower.size());
    const bool towerEmpty = coinsOnReel == 0;
    const bool towerFull = !towerHasEmptyCell(t, c);
    // Heart gate uses deaths as of this reel's roll (earlier same-step deaths count).
    const bool anyDead = anyFs1ReelDead(t);
    const Fs1SpecialCounts counts = fs1SpecialCountsOnReel(t, c);
    bool multEligible = false;
    for (const Coin& co : tower)
      if (co.hits < maxHits) {
        multEligible = true;
        break;
      }
    const Fs1Roll roll = pickFs1StepRoll(
        rng, cfg, c, coinsOnReel, t.spinsLeft[ci], towerEmpty, towerFull, paidX,
        anyDead, counts, multEligible);
    if (trace) trace->noteRoll(c, static_cast<int>(roll));
    // Land history uses pre-roll counts above; increment only what actually landed.
    noteFs1SpecialLand(t, c, roll);

    bool resetCounter = false;
    bool decrementOnBlank = false;

    switch (roll) {
      case Fs1Roll::Coin: {
        Coin co;
        co.value = pickFs1CoinValue(rng, cfg, c);
        co.hits = 0;
        if (placeCoinOnReel(t, c, co)) resetCounter = true;
        else decrementOnBlank = true;
        break;
      }
      case Fs1Roll::Collector: {
        if (!placeFeatureOnReel(t, c, Fs1Roll::Collector, 0)) {
          decrementOnBlank = true;
          break;
        }
        if (tower.empty()) {
          t.pendingCollector[ci] = true;
        } else {
          const double x = payAndEmptyTower(t, c, towersCashed);
          if (trace) trace->noteWin(c, x);
          paidX = round2(paidX + x);
        }
        resetCounter = true;
        break;
      }
      case Fs1Roll::Replicator: {
        if (!placeFeatureOnReel(t, c, Fs1Roll::Replicator, 0)) {
          decrementOnBlank = true;
          break;
        }
        // Needs a coin; empty already gated. Copies land on empty cells only.
        if (!tower.empty()) {
          const std::vector<Coin> src = coinsBottomUp(t, c);
          const int n = 1 + rng.nextInt(static_cast<int>(src.size())); // 1..all
          for (int o = 0; o < COLS; ++o) {
            if (o == c) continue;
            for (int i = 0; i < n; ++i) {
              if (!placeCoinOnReel(t, o, src[static_cast<size_t>(i)])) break;
            }
          }
        }
        resetCounter = true;
        break;
      }
      case Fs1Roll::Heart: {
        if (!placeFeatureOnReel(t, c, Fs1Roll::Heart, 0)) {
          decrementOnBlank = true;
          break;
        }
        std::vector<int> candidates;
        for (int o = 0; o < COLS; ++o) {
          if (o == c) continue;
          if (t.dead[static_cast<size_t>(o)] &&
              !t.towers[static_cast<size_t>(o)].empty())
            candidates.push_back(o);
        }
        if (!candidates.empty()) {
          const int revive = rng.pick(candidates);
          t.dead[static_cast<size_t>(revive)] = false;
          t.spinsLeft[static_cast<size_t>(revive)] = startSpins;
          // Same-step: if revive is to the right, the for-loop will roll it.
        }
        resetCounter = true;
        break;
      }
      case Fs1Roll::Mult: {
        // Land on an empty cell first, then boost one eligible coin.
        // Value + target draws only when a coin can still be boosted.
        if (!placeFeatureOnReel(t, c, Fs1Roll::Mult, 0)) {
          decrementOnBlank = true;
          break;
        }
        std::vector<Coin*> eligible;
        for (Coin& co : tower)
          if (co.hits < maxHits) eligible.push_back(&co);
        if (!eligible.empty()) {
          const int rolled = pickFs1MultValue(rng, cfg, c);
          Coin* coin = rng.pick(eligible);
          coin->value = round2(coin->value * static_cast<double>(rolled));
          coin->hits++;
          t.landedFeature[ci].rolledMult = rolled;
        }
        resetCounter = true;
        break;
      }
      case Fs1Roll::Blank:
      default:
        decrementOnBlank = true;
        break;
    }

    if (resetCounter) {
      t.spinsLeft[ci] = startSpins;
    } else if (decrementOnBlank) {
      --t.spinsLeft[ci];
    }

    if (t.spinsLeft[ci] <= 0) t.dead[ci] = true;
  }

  // 3. Armed collectors on live reels that now hold coins.
  for (int c = 0; c < COLS; ++c) {
    const size_t ci = static_cast<size_t>(c);
    if (t.dead[ci]) continue;
    if (!t.pendingCollector[ci]) continue;
    if (t.towers[ci].empty()) continue;
    const double x = payAndEmptyTower(t, c, towersCashed);
    if (trace) trace->noteWin(c, x);
    paidX = round2(paidX + x);
    t.spinsLeft[ci] = startSpins;
  }

  // 4. Full towers pay only on active reels. A Replicator may fill a dead
  // reel; that reel stays full until a Heart revives it. If Heart revived a
  // full reel earlier in this step, the reel is live now and this pass pays it.
  payAllFullTowers(t, paidX, towersCashed, trace);
  requireNoFullTower(t, "fs1Step");
}

/**
 * After carry seed, before the first spin step: any already-full active tower
 * pays and empties (same as the mid-bonus full-tower pass), L→R.
 * Counts into paidX / low-win banked total. Spin counters stay at start.
 */
inline void payFullTowersAtFs1Entry(TowerState& t, double& paidX,
                                    int& towersCashed,
                                    Fs1BonusTrace* trace = nullptr) {
  payAllFullTowers(t, paidX, towersCashed, trace);
  requireNoFullTower(t, "fs1 entry");
}

/**
 * Play fs1 (Cash-Fall) under remaining ×bet budget.
 */
inline FeatureResult playFs1(Rng& rng, const Config& cfg, Stats& st,
                             double capX,
                             const std::vector<CarryCoin>& carryHeld = {},
                             Fs1Entry entry = Fs1Entry::Natural) {
  FeatureResult out;
  TowerState t = makeFreshTowers(cfg);
  seedTowersFromCarry(t, carryHeld);
  Fs1BonusTrace trace;

  double paidX = 0.0;
  payFullTowersAtFs1Entry(t, paidX, out.towersCashed, &trace);
  if (capX > 0.0 && paidX >= capX) {
    paidX = capX;
    out.winCapReached = true;
  }

  while (!out.winCapReached && anyFs1ReelLive(t)) {
    ++out.steps;
    fs1Step(rng, cfg, t, paidX, out.towersCashed, &trace);
    if (out.steps > 100000) break; // safety
    if (capX > 0.0 && paidX >= capX) {
      paidX = capX;
      out.winCapReached = true;
      break;
    }
  }
  trace.steps = out.steps;
  st.fs1Bonus.absorb(trace, entry);

  forfeitTowerCoins(t);
  out.boardX = round2(paidX);
  if (capX > 0.0 && out.boardX > capX) {
    out.boardX = capX;
    out.winCapReached = true;
  }
  return out;
}

inline FeatureResult playCashFall(Rng& rng, const Config& cfg, Stats& st,
                                  double capX,
                                  const std::vector<CarryCoin>& carryHeld = {}) {
  return playFs1(rng, cfg, st, capX, carryHeld, Fs1Entry::Force);
}

inline FeatureResult playCashFallBuy(Rng& rng, const Config& cfg, Stats& st,
                                     double capX) {
  return playFs1(rng, cfg, st, capX, {}, Fs1Entry::Force);
}

/**
 * BB1 buy → fs1 with an explicit carry (normally the same 6-coin base entry
 * as a natural trigger — see makeFs1EntryCarryLikeBaseTrigger in base_game.hpp).
 * Cost = Config::bb1CostX (caller / stake layer).
 */
inline FeatureResult playBb1Buy(Rng& rng, const Config& cfg, Stats& st,
                                double capX,
                                const std::vector<CarryCoin>& carryHeld) {
  return playFs1(rng, cfg, st, capX, carryHeld, Fs1Entry::Bb1);
}

/** BB3 buy with explicit carry — same fs1 flow as BB1. */
inline FeatureResult playBb3Buy(Rng& rng, const Config& cfg, Stats& st,
                                double capX,
                                const std::vector<CarryCoin>& carryHeld) {
  return playFs1(rng, cfg, st, capX, carryHeld, Fs1Entry::Bb3);
}

} // namespace bambootower
