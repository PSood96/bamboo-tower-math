#pragma once

/**
 * Bamboo Tower Cash-Fall Bonus (+ Coin Respin).
 *
 * Coin Respin (base feature, live):
 *   - Trigger: Collector + ≥1 coin with <6 held coins (wired from playBaseRound)
 *   - Board view: ≥1 held CL; held cells are CL/CN only; open cells BL or CN
 *     (trigger-spin pays/wild stripped on entry — no normals visible)
 *   - Open cells: procedural new-coin landings (not Respin1 reel weights)
 *   - New coins / step: count 0..3 via Config::respinCoinCountW; cash from
 *     RESPIN_COIN_VALUE_W(); only on open (non-held) cells
 *   - 3 respins, reset when a new coin lands (MULT mid-respin not wired yet)
 *   - Never upgrades to Cash-Fall (any coin count mid/after respin)
 *   - Armed collectors sweep held total when respins end
 *   - Full locked board (no open cells) → double collect × max(1, collectors)
 *
 * Cash-Fall Bonus:
 *   - Trigger: exactly 6 held coins on a base spin only (collector optional)
 *   - Base board hard cap: >6 coins is a fatal error (gen clamps to 0..6)
 *   - Never triggers during or after Coin Respin
 *   - Coins counted apart from collector; collector kept if present
 *   - Per-reel towers height TOWER_H = {3,4,5,6,7}; board grows to 7 rows
 *   - Held coins carry into same-reel tower slots (bottom-up)
 *   - Each live reel starts with 3 spins; reset on new coin / specials
 *   - Specials: COLL (collect tower or arm), REPL (copy), HEART (revive),
 *     MULT (boost a tower coin)
 *   - End: all reels dead → leftover tower coins forfeited (no closing collect)
 *
 * Cash-Fall step loop remains stubbed (playCashFall → 0).
 */

#include "config.hpp"
#include "rng.hpp"
#include "stats.hpp"
#include "types.hpp"

#include <array>
#include <utility>
#include <vector>

namespace bambootower {

struct FeatureResult {
  double boardX = 0.0;  // × total bet from Cash-Fall
  int steps = 0;        // bonus steps / reel spins resolved
  int towersCashed = 0;
  bool winCapReached = false;
};

struct CoinRespinResult {
  double collectX = 0.0; // × total bet paid by collect / full-board
  int steps = 0;         // respin steps resolved
  int heldAtEnd = 0;     // held coins after feature (0 when collected)
  int armedCollectors = 0;
  bool fullBoard = false;
  bool cashFall = false; // unused: Cash-Fall never triggers from Coin Respin
  Board board{};
};

struct TowerState {
  std::array<std::vector<Coin>, COLS> towers{};
  std::array<int, COLS> spinsLeft{};
  std::array<bool, COLS> dead{};
  std::array<bool, COLS> pendingCollector{};
};

inline TowerState makeFreshTowers(const Config& cfg) {
  TowerState t;
  for (int c = 0; c < COLS; ++c) {
    t.spinsLeft[static_cast<size_t>(c)] = cfg.bonusReelSpins;
    t.dead[static_cast<size_t>(c)] = false;
    t.pendingCollector[static_cast<size_t>(c)] = false;
  }
  return t;
}

/** Capacity of reel `c` tower (proto TOWER_H). */
inline int towerCapacity(int c) {
  if (c < 0 || c >= COLS) return 0;
  return TOWER_H[static_cast<size_t>(c)];
}

/** Open (non-held) cell coordinates — Coin Respin landing targets. */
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

/** Clear held coins + armed collectors from the board (after collect). */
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

/**
 * Paint open cells as BLANK so non-held cells are not leftover pays/wild
 * from the trigger spin (or prior step). Held CL/CN stay locked.
 */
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

/** Respin visual alphabet: collector, coin, or blank open cell. */
inline bool isRespinViewSym(SymId id) {
  return isCoin(id) || isCollector(id) || isBlank(id);
}

/**
 * True when every cell is CL / CN / BL (no pays, wild, EM, or other specials).
 * Held feature cells should be CL+CN; open cells BL (or CN once placed+held).
 */
inline bool boardIsRespinViewOnly(const Board& g) {
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r)
      if (!isRespinViewSym(g[static_cast<size_t>(c)][static_cast<size_t>(r)].sym))
        return false;
  return true;
}

/**
 * Proto collectBaseMulti: each armed collector sweeps the full held sum.
 * Returns ×bet.
 */
inline double collectBaseMultiX(const Board& g, int armedCount) {
  if (armedCount <= 0) return 0.0;
  return round2(heldCoinSumX(g) * static_cast<double>(armedCount));
}

/**
 * Proto collectBaseFullBoard: mult = 2 * max(1, collectorCount).
 * Returns ×bet.
 */
inline double collectBaseFullBoardX(const Board& g, int armedCount) {
  const int mult = 2 * (armedCount > 0 ? armedCount : 1);
  return round2(heldCoinSumX(g) * static_cast<double>(mult));
}

/**
 * True when held coin count (apart from collector) equals the Cash-Fall
 * threshold on a base spin (exactly 6 by default). Collector presence is
 * irrelevant. Does not enforce the >6 base hard cap (caller / playBaseRound).
 */
inline bool boardTriggersCashFall(const Board& g, int coinThreshold) {
  return countHeldCoins(g) == coinThreshold;
}

/**
 * Coin Respin loop (proto runBaseRespins, procedural open-cell coin landings).
 *
 * Precondition: trigger board already has held coins + armed collector cells
 * marked `held=true` and held coins < heldBonusTrigger. On entry, strips
 * open-cell pays/wild to BL so the respin view is CL+CN held and BL/CN open
 * only. Never upgrades to Cash-Fall regardless of coin count. Does not draw
 * MULT / mid-respin collectors yet — user knobs cover new-coin count + cash.
 */
inline CoinRespinResult playCoinRespin(Rng& rng, const Config& cfg, Board board,
                                       int armedCollectors) {
  CoinRespinResult out;
  out.board = board;
  out.armedCollectors = armedCollectors > 0 ? armedCollectors : countArmedCollectors(out.board);
  if (out.armedCollectors <= 0) out.armedCollectors = 1; // trigger path always arms ≥1

  // Strip trigger-spin normals from view before the first respin step.
  blankOpenRespinCells(out.board);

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
      cell.coinValue = pickRespinCoinCashValue(rng);
      cell.multHits = 0;
      cell.rolledMult = 0;
      cell.held = true; // never replaced on later steps
    }

    // Full locked board (no open cells left) → double collect, end immediately.
    // Reaching 6+ coins mid-respin does NOT trigger Cash-Fall.
    if (openRespinCells(out.board).empty()) {
      out.fullBoard = true;
      out.collectX = collectBaseFullBoardX(out.board, out.armedCollectors);
      clearHeldFeatureCells(out.board);
      out.heldAtEnd = 0;
      return out;
    }

    if (toPlace > 0) {
      respinsLeft = cfg.baseRespinStart;
      if (respinsLeft < 1) respinsLeft = BASE_RESPIN_START;
    } else {
      --respinsLeft;
    }
  }

  // Respins exhausted — armed collectors each sweep the full held sum.
  out.collectX = collectBaseMultiX(out.board, out.armedCollectors);
  clearHeldFeatureCells(out.board);
  out.heldAtEnd = 0;
  return out;
}

/**
 * Play Cash-Fall under remaining ×bet budget — STUB.
 * Returns zero until the bonus step loop is implemented section-by-section.
 */
inline FeatureResult playCashFall(Rng& /*rng*/, const Config& /*cfg*/, Stats& /*st*/,
                                  double /*capX*/,
                                  const std::vector<Coin>& /*carryHeld*/ = {}) {
  FeatureResult out;
  // Future: seed towers from carryHeld, loop while any reel live, resolve
  // coin / COLL / REPL / HEART / MULT, forfeit leftovers.
  return out;
}

/**
 * Buy / force entry into Cash-Fall (sim mode cashfall) — STUB.
 * Mirrors wild-descent buy→FS jump once bonus rules land.
 */
inline FeatureResult playCashFallBuy(Rng& rng, const Config& cfg, Stats& st,
                                     double capX) {
  return playCashFall(rng, cfg, st, capX, {});
}

} // namespace bambootower
