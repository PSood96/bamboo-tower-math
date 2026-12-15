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
 *   - Towers: heights TOWER_H={3,4,5,6,7}; board grows to 7 rows.
 *   - Carry: the same 6 base coins, same reel, cascade/fall into the lowest
 *     empty tower slots (bottom-up stack). Values + mult hits unchanged.
 *   - Per-reel 3-spin counters (Config::bonusReelSpins).
 *   - Per-step: live reels roll L→R; armed collectors; full-tower pays.
 *   - Per live reel step (coin-first):
 *       1) Bernoulli coin-land via featureLandRate(col, coinsOnThatReel,
 *          normal=spinsLeft<=1, bankedWinX) — while banked pays (×bet) are
 *          below fs1LowWinThreshold use fs1LowWinCoinLandRate; else brackets
 *          from Config::fs1CoinLandRateW[col].
 *          Success + room → Coin; success + full → Collector.
 *       2) Else roll non-coin symbols from fs1RollW[col] with Coin weight 0
 *          (Coll / Repl / Heart / Mult / Blank), renormalized. Empty tower →
 *          Heart=0 & Replicator=0; Replicator-on-empty → Heart.
 *   - Coin cash: pickFs1CoinValue(col).
 *   - Mult: Config::fs1MultValues[col].
 *   - End: all reels dead → leftover tower coins forfeited (no closing collect).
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

struct TowerState {
  std::array<std::vector<Coin>, COLS> towers{};
  std::array<int, COLS> spinsLeft{};
  std::array<bool, COLS> dead{};
  std::array<bool, COLS> pendingCollector{};
};

inline TowerState makeFreshTowers(const Config& cfg) {
  TowerState t;
  const int spins = cfg.bonusReelSpins > 0 ? cfg.bonusReelSpins : BONUS_REEL_SPINS;
  for (int c = 0; c < COLS; ++c) {
    t.spinsLeft[static_cast<size_t>(c)] = spins;
    t.dead[static_cast<size_t>(c)] = false;
    t.pendingCollector[static_cast<size_t>(c)] = false;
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

/** Seed towers from carry — same reel, lowest empty slot, values unchanged. */
inline void seedTowersFromCarry(TowerState& t, const std::vector<CarryCoin>& carry) {
  for (const CarryCoin& cc : carry) {
    if (cc.col < 0 || cc.col >= COLS) continue;
    auto& tower = t.towers[static_cast<size_t>(cc.col)];
    if (static_cast<int>(tower.size()) >= towerCapacity(cc.col)) continue;
    Coin coin;
    coin.value = cc.value; // unchanged from base
    coin.hits = cc.hits;
    tower.push_back(coin);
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
  for (int c = 0; c < COLS; ++c)
    t.towers[static_cast<size_t>(c)].clear();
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
 * Non-coin fs1 roll for column `col`: Coll/Repl/Heart/Mult/Blank from
 * fs1RollW[col] with Coin weight forced to 0 (renormalized by weightedIndex).
 * Empty tower: Heart and Replicator weights forced to 0 (card).
 * Empty + Replicator (if somehow rolled) → Heart (card safety).
 */
inline Fs1Roll pickFs1NonCoinRoll(Rng& rng, const Config& cfg, int col,
                                  bool towerEmpty) {
  col = clampFs1Col(col);
  Fs1RollRow w = cfg.fs1RollW[static_cast<size_t>(col)];
  w[static_cast<size_t>(Fs1Roll::Coin)] = 0.0;
  if (towerEmpty) {
    w[static_cast<size_t>(Fs1Roll::Heart)] = 0.0;
    w[static_cast<size_t>(Fs1Roll::Replicator)] = 0.0;
  }
  std::vector<double> wv(w.begin(), w.end());
  int idx = rng.weightedIndex(wv);
  if (idx < 0) return Fs1Roll::Blank;
  if (idx >= static_cast<int>(Fs1Roll::COUNT)) return Fs1Roll::Blank;
  auto roll = static_cast<Fs1Roll>(idx);
  if (roll == Fs1Roll::Coin) return Fs1Roll::Blank; // defensive — Coin weight is 0
  if (roll == Fs1Roll::Replicator && towerEmpty) roll = Fs1Roll::Heart;
  return roll;
}

/**
 * One live-reel fs1 outcome (coin-first):
 *   Bernoulli featureLandRate(…, bankedWinX) → Coin (or Collector if tower full);
 *   else pickFs1NonCoinRoll.
 * `spinsLeft` is that reel's counter (normal = <=1, reduced = >1).
 * `coinsOnReel` is coins currently on that reel's tower.
 * `bankedWinX` is collector/full-tower pays already banked this bonus (×bet).
 */
inline Fs1Roll pickFs1StepRoll(Rng& rng, const Config& cfg, int col,
                               int coinsOnReel, int spinsLeft, bool towerEmpty,
                               bool towerFull, double bankedWinX = -1.0) {
  col = clampFs1Col(col);
  const bool normal = spinsLeft <= 1;
  const double rate = featureLandRate(cfg, col, coinsOnReel, normal, bankedWinX);
  if (rng.chance(rate))
    return towerFull ? Fs1Roll::Collector : Fs1Roll::Coin;
  return pickFs1NonCoinRoll(rng, cfg, col, towerEmpty);
}

/** @deprecated Prefer pickFs1StepRoll — kept for call sites that lack spin state. */
inline Fs1Roll pickFs1Roll(Rng& rng, const Config& cfg, int col, bool towerEmpty,
                           bool towerFull) {
  // Assume reduced band (spinsLeft > 1) and coins from empty/full flags only.
  const int coins = towerFull ? towerCapacity(col) : (towerEmpty ? 0 : 1);
  return pickFs1StepRoll(rng, cfg, col, coins, /*spinsLeft=*/2, towerEmpty,
                         towerFull, /*bankedWinX=*/0.0);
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
  t.pendingCollector[static_cast<size_t>(c)] = false;
  ++towersCashed;
  return x;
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

    auto& tower = t.towers[ci];
    const int coinsOnReel = static_cast<int>(tower.size());
    const bool towerEmpty = coinsOnReel == 0;
    const bool towerFull = coinsOnReel >= towerCapacity(c);
    const Fs1Roll roll = pickFs1StepRoll(rng, cfg, c, coinsOnReel, t.spinsLeft[ci],
                                         towerEmpty, towerFull, paidX);
    if (trace) trace->noteRoll(c, static_cast<int>(roll));

    bool resetCounter = false;
    bool decrementOnBlank = false;

    switch (roll) {
      case Fs1Roll::Coin: {
        if (static_cast<int>(tower.size()) < towerCapacity(c)) {
          Coin co;
          co.value = pickFs1CoinValue(rng, cfg, c);
          co.hits = 0;
          tower.push_back(co);
        }
        resetCounter = true;
        break;
      }
      case Fs1Roll::Collector: {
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
        // Counter unchanged (card). Needs a coin; empty already converted/zeroed.
        if (!tower.empty()) {
          const int n = 1 + rng.nextInt(static_cast<int>(tower.size())); // 1..all
          std::vector<Coin> bottom;
          bottom.reserve(static_cast<size_t>(n));
          for (int i = 0; i < n; ++i) bottom.push_back(tower[static_cast<size_t>(i)]);
          for (int o = 0; o < COLS; ++o) {
            if (o == c) continue;
            auto& dst = t.towers[static_cast<size_t>(o)];
            for (const Coin& co : bottom) {
              if (static_cast<int>(dst.size()) >= towerCapacity(o)) break;
              dst.push_back(co); // clone by value
            }
          }
        }
        // counter unchanged
        break;
      }
      case Fs1Roll::Heart: {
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
        const int mult = pickFs1MultValue(rng, cfg, c);
        Coin* coin = boostFs1TowerCoin(rng, tower, maxHits);
        if (coin) {
          coin->value = round2(coin->value * static_cast<double>(mult));
          coin->hits++;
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
      // Blank only — Replicator leaves counter unchanged.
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

  // 4. Full towers pay on live reels (dead reels wait for Heart revive).
  for (int c = 0; c < COLS; ++c) {
    const size_t ci = static_cast<size_t>(c);
    if (t.dead[ci]) continue;
    if (static_cast<int>(t.towers[ci].size()) < towerCapacity(c)) continue;
    const double x = payAndEmptyTower(t, c, towersCashed);
    if (trace) trace->noteWin(c, x);
    paidX = round2(paidX + x);
  }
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
  while (anyFs1ReelLive(t)) {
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

} // namespace bambootower
