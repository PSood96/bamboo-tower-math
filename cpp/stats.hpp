#pragma once

#include "config.hpp"
#include "types.hpp"

#include <cmath>
#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace bambootower {

struct HitWin {
  long long hits = 0;
  double won = 0.0; // credits
};

/** Population variance: E[X²] − E[X]² for per-paid-spin ×bet samples. */
inline double popVariance(double sum, double sum2, long long n) {
  if (n <= 0) return 0.0;
  const double mean = sum / static_cast<double>(n);
  const double v = sum2 / static_cast<double>(n) - mean * mean;
  return v > 0.0 ? v : 0.0;
}

constexpr int kLineSymCount = 8;  // paying symbols H1..L5, in SymId order
constexpr int kLineOakCount = 3;  // 3oak, 4oak, 5oak

/** "H1_3oak" ... "L5_5oak". sym is 0..7, oakIdx is 0..2 (oak − 3). */
inline std::string lineSymLabel(int sym, int oakIdx) {
  static const char* names[kLineSymCount] = {"H1", "H2", "H3", "L1", "L2", "L3", "L4", "L5"};
  if (sym < 0 || sym >= kLineSymCount || oakIdx < 0 || oakIdx >= kLineOakCount) return "?";
  return std::string(names[sym]) + "_" + std::to_string(oakIdx + 3) + "oak";
}

constexpr int kFs1SymCount = 6; // Coin, Collector, Replicator, Heart, Mult, Blank

inline const char* fs1SymName(int i) {
  static const char* names[kFs1SymCount] = {
      "coin", "collector", "replicator", "heart", "multiplier", "blank"};
  if (i < 0 || i >= kFs1SymCount) return "?";
  return names[i];
}

/**
 * Per-bonus scratch, merged into Fs1BonusStats after each fs1 feature.
 * Symbol counts are resolved rolls (Coin-on-full → Collector, etc.).
 */
struct Fs1BonusTrace {
  double winX[COLS]{};
  long long rolls[COLS]{};
  long long sym[COLS][kFs1SymCount]{};
  bool seen[COLS][kFs1SymCount]{};
  int steps = 0;

  void noteRoll(int reel, int symIdx) {
    if (reel < 0 || reel >= COLS) return;
    if (symIdx < 0 || symIdx >= kFs1SymCount) return;
    rolls[reel]++;
    sym[reel][symIdx]++;
    seen[reel][symIdx] = true;
  }

  void noteWin(int reel, double x) {
    if (reel < 0 || reel >= COLS) return;
    winX[reel] += x;
  }
};

enum class Fs1Entry { Natural = 0, Force = 1, Bb1 = 2, Bb3 = 3 };

/** Accumulated fs1 bonus-game stats, pooled across every entry into fs1. */
struct Fs1BonusStats {
  long long bonuses = 0;
  long long entriesNatural = 0;
  long long entriesForce = 0;
  long long entriesBb1 = 0;
  long long entriesBb3 = 0;
  double winX[COLS]{};
  long long rolls[COLS]{};
  long long sym[COLS][kFs1SymCount]{};
  long long seenBonus[COLS][kFs1SymCount]{};
  long long seenAny[kFs1SymCount]{};
  int maxSpins[COLS]{};
  long long sumSteps = 0;
  int maxSteps = 0;

  void absorb(const Fs1BonusTrace& t, Fs1Entry entry = Fs1Entry::Natural) {
    bonuses++;
    if (entry == Fs1Entry::Bb1) entriesBb1++;
    else if (entry == Fs1Entry::Bb3) entriesBb3++;
    else if (entry == Fs1Entry::Force) entriesForce++;
    else entriesNatural++;
    sumSteps += t.steps;
    if (t.steps > maxSteps) maxSteps = t.steps;
    bool any[kFs1SymCount]{};
    for (int c = 0; c < COLS; ++c) {
      winX[c] += t.winX[c];
      rolls[c] += t.rolls[c];
      if (static_cast<int>(t.rolls[c]) > maxSpins[c])
        maxSpins[c] = static_cast<int>(t.rolls[c]);
      for (int s = 0; s < kFs1SymCount; ++s) {
        sym[c][s] += t.sym[c][s];
        if (t.seen[c][s]) {
          seenBonus[c][s]++;
          any[s] = true;
        }
      }
    }
    for (int s = 0; s < kFs1SymCount; ++s)
      if (any[s]) seenAny[s]++;
  }

  void add(const Fs1BonusStats& o) {
    bonuses += o.bonuses;
    entriesNatural += o.entriesNatural;
    entriesForce += o.entriesForce;
    entriesBb1 += o.entriesBb1;
    entriesBb3 += o.entriesBb3;
    sumSteps += o.sumSteps;
    if (o.maxSteps > maxSteps) maxSteps = o.maxSteps;
    for (int c = 0; c < COLS; ++c) {
      winX[c] += o.winX[c];
      rolls[c] += o.rolls[c];
      if (o.maxSpins[c] > maxSpins[c]) maxSpins[c] = o.maxSpins[c];
      for (int s = 0; s < kFs1SymCount; ++s) {
        sym[c][s] += o.sym[c][s];
        seenBonus[c][s] += o.seenBonus[c][s];
      }
    }
    for (int s = 0; s < kFs1SymCount; ++s) seenAny[s] += o.seenAny[s];
  }

  double avgWinReel(int c) const {
    if (bonuses <= 0 || c < 0 || c >= COLS) return 0.0;
    return winX[c] / static_cast<double>(bonuses);
  }

  double avgSpinsReel(int c) const {
    if (bonuses <= 0 || c < 0 || c >= COLS) return 0.0;
    return static_cast<double>(rolls[c]) / static_cast<double>(bonuses);
  }

  double avgSpinsOverall() const {
    if (bonuses <= 0) return 0.0;
    long long total = 0;
    for (int c = 0; c < COLS; ++c) total += rolls[c];
    return static_cast<double>(total) / static_cast<double>(bonuses);
  }

  double avgSteps() const {
    if (bonuses <= 0) return 0.0;
    return static_cast<double>(sumSteps) / static_cast<double>(bonuses);
  }

  long long rollsReel(int c) const {
    if (c < 0 || c >= COLS) return 0;
    return rolls[c];
  }

  long long rollsOverall() const {
    long long total = 0;
    for (int c = 0; c < COLS; ++c) total += rolls[c];
    return total;
  }

  long long symOverall(int s) const {
    long long n = 0;
    if (s < 0 || s >= kFs1SymCount) return 0;
    for (int c = 0; c < COLS; ++c) n += sym[c][s];
    return n;
  }
};

/**
 * Lightweight stats accumulator (wild-descent shape, Cash-Fall / fs1 / BB1 labels).
 */
struct Stats {
  Fs1BonusStats fs1Bonus{};
  long long spins = 0;
  double staked = 0.0;
  double baseWon = 0.0;     // line wins
  double collectWon = 0.0;  // collector / full-board collects
  double featureWon = 0.0;  // fs1 / Cash-Fall (natural + force)
  double bb1Won = 0.0;      // BB1-buy path fs1 credits (separate from natural)
  double bb3Won = 0.0;      // BB3-buy path fs1 credits (separate from BB1)

  // Hit-frequency counters (paid-spin denominators = spins):
  //   hits          — overall: lineWin > 0 and/or collectWin > 0
  //   baseHits      — line win: lineWin > 0
  //   collectHits   — base coin/collect: collectWin > 0 (Coin Respin path)
  //   fs1Hits       — natural/force fs1 with bonusWin > 0
  //   bb1Hits       — BB1 buy with bonusWin > 0
  long long hits = 0;
  long long baseHits = 0;
  long long collectHits = 0;
  long long fs1Hits = 0;
  long long bb1Hits = 0;
  long long bb3Hits = 0;
  long long collectTrig = 0;
  long long coinRespinTrig = 0;
  long long cashFallTrig = 0; // natural/force fs1 entries
  HitWin pandaBonus{};        // subset of cashFallTrig / featureWon
  HitWin pandaRespin{};       // subset of coinRespinTrig / collectWon
  long long bb1Trig = 0;      // BB1 buy entries
  long long bb3Trig = 0;      // BB3 buy entries
  double bestX = 0.0;       // highest capped paid-round return, × total bet
  long long bestHits = 0;  // paid rounds that landed on that same bestX
  // Base-game-only maxima, × total bet. fs1 / BB1 / BB3 are excluded.
  // bestBaseX is line + Coin Respin on that paid round.
  double bestBaseX = 0.0;
  long long bestBaseHits = 0;
  double bestBaseLineX = 0.0;     // highest base line win
  long long bestBaseLineHits = 0;
  double bestBaseFeatureX = 0.0;  // highest Coin Respin collect from the base game
  long long bestBaseFeatureHits = 0;
  HitWin maxWinCap{};
  long long capHits = 0;    // paid rounds whose capped return reached the max-win cap
  long long zeroWins = 0;   // paid rounds with totalX <= 0

  // BB1 / BB3 cost bands. Win is the bonus return in bet units; cost is the buy stake.
  long long bbUnderCost = 0;  // win <= cost
  long long bbOverCost = 0;   // win > cost
  long long bbOver15 = 0;     // win > 1.5 × cost
  long long bbOver2 = 0;      // win > 2 × cost
  long long bbOver3 = 0;      // win > 3 × cost
  long long bbOver5 = 0;      // win > 5 × cost

  // Base-board rates (Main / Respin only; buy modes leave these at 0).
  long long baseBoards = 0;
  long long collectorLands = 0;
  long long coinCountHits[7]{};
  long long reelMain1 = 0;
  long long reelMain2 = 0;
  long long reelBad1 = 0;
  long long reelBad2 = 0;
  long long reelOther = 0;

  // Base line wins by paying symbol (H1..L5) and oak (3/4/5). One hit per
  // winning payline, so a spin can add several hits. won is credits.
  HitWin lineSymOak[kLineSymCount][kLineOakCount]{};

  // Sparse win histogram in 0.01× bet bins, 0 .. cap. Exact for round2 returns.
  std::map<int, long long> winHist;

  HitWin winRange[kWinRangeCount]{};
  HitWin baseWinRange[kBaseWinRangeCount]{};

  /**
   * Per-paid-spin ×bet moments (population Var = E[X²] − E[X]²).
   *   sumX        — total return (line + collect + feature, after cap)
   *   sumBaseX    — base game = line + collect (excludes fs1)
   *   sumLineX    — line wins only
   *   sumCollectX — base coin / Coin Respin collect only
   *   sumFeatX    — fs1 ×bet (natural/force path credits)
   *   sumBb1X     — BB1-buy fs1 ×bet
   */
  double sumX = 0.0;
  double sumX2 = 0.0;
  double sumBaseX = 0.0;
  double sumBaseX2 = 0.0;
  double sumLineX = 0.0;
  double sumLineX2 = 0.0;
  double sumCollectX = 0.0;
  double sumCollectX2 = 0.0;
  double sumFeatX = 0.0;
  double sumFeatX2 = 0.0;
  double sumBb1X = 0.0;
  double sumBb1X2 = 0.0;
  double sumBb3X = 0.0;
  double sumBb3X2 = 0.0;
  long long paidCount = 0;

  void reset() { *this = Stats{}; }

  double varianceTotal() const { return popVariance(sumX, sumX2, paidCount); }
  double varianceBase() const { return popVariance(sumBaseX, sumBaseX2, paidCount); }
  double varianceLine() const { return popVariance(sumLineX, sumLineX2, paidCount); }
  double varianceCollect() const {
    return popVariance(sumCollectX, sumCollectX2, paidCount);
  }
  double varianceFs1() const { return popVariance(sumFeatX, sumFeatX2, paidCount); }
  double varianceBb1() const { return popVariance(sumBb1X, sumBb1X2, paidCount); }
  double varianceBb3() const { return popVariance(sumBb3X, sumBb3X2, paidCount); }

  /**
   * @param totalX   capped total ×bet for the paid spin
   * @param lineX    line-win ×bet
   * @param collectX Coin Respin collect ×bet
   * @param featX    fs1 ×bet (natural / cashfall-force; 0 on pure BB1 row use bb1X)
   * @param bb1X     BB1-buy fs1 ×bet (0 on main/natural path)
   */
  void recordSpin(double totalX, double lineX, double collectX, double featX,
                  double bb1X = 0.0, double bb3X = 0.0,
                  double maxWinX = MAX_WIN_X) {
    const double baseGameX = lineX + collectX;
    sumX += totalX;
    sumX2 += totalX * totalX;
    sumBaseX += baseGameX;
    sumBaseX2 += baseGameX * baseGameX;
    sumLineX += lineX;
    sumLineX2 += lineX * lineX;
    sumCollectX += collectX;
    sumCollectX2 += collectX * collectX;
    sumFeatX += featX;
    sumFeatX2 += featX * featX;
    sumBb1X += bb1X;
    sumBb1X2 += bb1X * bb1X;
    sumBb3X += bb3X;
    sumBb3X2 += bb3X * bb3X;
    paidCount++;
    if (totalX <= 0.0) zeroWins++;
    if (totalX + 1e-9 >= maxWinX) capHits++;
    noteWinHist(totalX, maxWinX);

    // Max win is the highest capped ×bet return. Hits count rounds that
    // match that exact max (1e-9), so odds can be reported as 1 in N.
    if (totalX > bestX + 1e-9) {
      bestX = totalX;
      bestHits = 1;
    } else if (std::fabs(totalX - bestX) <= 1e-9) {
      bestHits++;
    }
    // Base-game-only win is line + Coin Respin. A round cap cannot report a
    // base win above the amount paid on that round. fs1 is not included.
    auto noteBest = [](double value, double& best, long long& hits) {
      if (value > best + 1e-9) {
        best = value;
        hits = 1;
      } else if (std::fabs(value - best) <= 1e-9) {
        hits++;
      }
    };
    double baseOnlyX = lineX + collectX;
    if (baseOnlyX > totalX) baseOnlyX = totalX;
    double lineSeen = lineX > totalX ? totalX : lineX;
    double featureSeen = collectX > totalX ? totalX : collectX;
    noteBest(baseOnlyX, bestBaseX, bestBaseHits);
    noteBest(lineSeen, bestBaseLineX, bestBaseLineHits);
    noteBest(featureSeen, bestBaseFeatureX, bestBaseFeatureHits);
    const int wi = winRangeIndex(totalX);
    if (wi >= 0 && wi < kWinRangeCount) {
      winRange[wi].hits++;
      winRange[wi].won = round2(winRange[wi].won + totalX * BET);
    }
    const int bi = baseWinRangeIndex(lineX);
    if (bi >= 0 && bi < kBaseWinRangeCount) {
      baseWinRange[bi].hits++;
      baseWinRange[bi].won = round2(baseWinRange[bi].won + lineX * BET);
    }
  }

  void noteWinHist(double totalX, double maxWinX = MAX_WIN_X) {
    int bin = 0;
    if (totalX > 0.0) {
      long long cents = std::llround(totalX * 100.0);
      if (cents < 0) cents = 0;
      long long capCents = std::llround(maxWinX * 100.0);
      if (capCents < 0) capCents = 0;
      if (cents > capCents) cents = capCents;
      bin = static_cast<int>(cents);
    }
    winHist[bin]++;
  }

  /** Nearest-rank percentile of capped paid-round return, × bet. p in 0..1. */
  double winPercentile(double p) const {
    if (paidCount <= 0 || winHist.empty()) return 0.0;
    if (p < 0.0) p = 0.0;
    if (p > 1.0) p = 1.0;
    long long target = static_cast<long long>(std::ceil(p * static_cast<double>(paidCount)));
    if (target < 1) target = 1;
    long long cum = 0;
    for (const auto& kv : winHist) {
      cum += kv.second;
      if (cum >= target) return static_cast<double>(kv.first) / 100.0;
    }
    return bestX;
  }

  void noteBaseBoard(bool collectorLanded, int coinsPlaced, const std::string& reelsetId) {
    baseBoards++;
    if (collectorLanded) collectorLands++;
    if (coinsPlaced < 0) coinsPlaced = 0;
    if (coinsPlaced > 6) coinsPlaced = 6;
    coinCountHits[coinsPlaced]++;
    if (reelsetId == "Main1") reelMain1++;
    else if (reelsetId == "Main2") reelMain2++;
    else if (reelsetId == "Bad1") reelBad1++;
    else if (reelsetId == "Bad2") reelBad2++;
    else reelOther++;
  }

  /** Record one winning payline. symbol is the line anchor (all-wild pays H1). */
  void noteLineWin(int symbol, int oak, double payX, double bet) {
    if (symbol < 0 || symbol >= kLineSymCount) return;
    if (oak < 3) return;
    const int oakIdx = oak >= 5 ? kLineOakCount - 1 : oak - 3;
    HitWin& cell = lineSymOak[symbol][oakIdx];
    cell.hits++;
    cell.won += payX * bet;
  }

  HitWin lineSymTotal(int symbol) const {
    HitWin t;
    if (symbol < 0 || symbol >= kLineSymCount) return t;
    for (int o = 0; o < kLineOakCount; ++o) {
      t.hits += lineSymOak[symbol][o].hits;
      t.won += lineSymOak[symbol][o].won;
    }
    return t;
  }

  double lineSymWon() const {
    double won = 0.0;
    for (int s = 0; s < kLineSymCount; ++s) won += lineSymTotal(s).won;
    return won;
  }

  void recordCostBands(double winX, double costX) {
    if (!(costX > 0.0)) return;
    if (winX <= costX) bbUnderCost++;
    if (winX > costX) bbOverCost++;
    if (winX > 1.5 * costX) bbOver15++;
    if (winX > 2.0 * costX) bbOver2++;
    if (winX > 3.0 * costX) bbOver3++;
    if (winX > 5.0 * costX) bbOver5++;
  }

  void finalizeStreaks() {}

  void add(const Stats& o) {
    spins += o.spins;
    staked = round2(staked + o.staked);
    baseWon = round2(baseWon + o.baseWon);
    collectWon = round2(collectWon + o.collectWon);
    featureWon = round2(featureWon + o.featureWon);
    bb1Won = round2(bb1Won + o.bb1Won);
    bb3Won = round2(bb3Won + o.bb3Won);
    hits += o.hits;
    baseHits += o.baseHits;
    collectHits += o.collectHits;
    fs1Hits += o.fs1Hits;
    bb1Hits += o.bb1Hits;
    bb3Hits += o.bb3Hits;
    collectTrig += o.collectTrig;
    coinRespinTrig += o.coinRespinTrig;
    cashFallTrig += o.cashFallTrig;
    pandaBonus.hits += o.pandaBonus.hits;
    pandaBonus.won = round2(pandaBonus.won + o.pandaBonus.won);
    pandaRespin.hits += o.pandaRespin.hits;
    pandaRespin.won = round2(pandaRespin.won + o.pandaRespin.won);
    bb1Trig += o.bb1Trig;
    bb3Trig += o.bb3Trig;
    if (o.bestX > bestX + 1e-9) {
      bestX = o.bestX;
      bestHits = o.bestHits;
    } else if (std::fabs(o.bestX - bestX) <= 1e-9) {
      bestHits += o.bestHits;
    }
    auto mergeBest = [](double other, long long otherHits, double& best, long long& hits) {
      if (other > best + 1e-9) {
        best = other;
        hits = otherHits;
      } else if (std::fabs(other - best) <= 1e-9) {
        hits += otherHits;
      }
    };
    mergeBest(o.bestBaseX, o.bestBaseHits, bestBaseX, bestBaseHits);
    mergeBest(o.bestBaseLineX, o.bestBaseLineHits, bestBaseLineX, bestBaseLineHits);
    mergeBest(o.bestBaseFeatureX, o.bestBaseFeatureHits, bestBaseFeatureX, bestBaseFeatureHits);
    maxWinCap.hits += o.maxWinCap.hits;
    maxWinCap.won = round2(maxWinCap.won + o.maxWinCap.won);
    capHits += o.capHits;
    zeroWins += o.zeroWins;
    bbUnderCost += o.bbUnderCost;
    bbOverCost += o.bbOverCost;
    bbOver15 += o.bbOver15;
    bbOver2 += o.bbOver2;
    bbOver3 += o.bbOver3;
    bbOver5 += o.bbOver5;
    baseBoards += o.baseBoards;
    collectorLands += o.collectorLands;
    for (int i = 0; i < 7; ++i) coinCountHits[i] += o.coinCountHits[i];
    reelMain1 += o.reelMain1;
    reelMain2 += o.reelMain2;
    reelBad1 += o.reelBad1;
    reelBad2 += o.reelBad2;
    reelOther += o.reelOther;
    for (const auto& kv : o.winHist) winHist[kv.first] += kv.second;
    sumX += o.sumX;
    sumX2 += o.sumX2;
    sumBaseX += o.sumBaseX;
    sumBaseX2 += o.sumBaseX2;
    sumLineX += o.sumLineX;
    sumLineX2 += o.sumLineX2;
    sumCollectX += o.sumCollectX;
    sumCollectX2 += o.sumCollectX2;
    sumFeatX += o.sumFeatX;
    sumFeatX2 += o.sumFeatX2;
    sumBb1X += o.sumBb1X;
    sumBb1X2 += o.sumBb1X2;
    sumBb3X += o.sumBb3X;
    sumBb3X2 += o.sumBb3X2;
    paidCount += o.paidCount;
    fs1Bonus.add(o.fs1Bonus);
    for (int i = 0; i < kWinRangeCount; ++i) {
      winRange[i].hits += o.winRange[i].hits;
      winRange[i].won = round2(winRange[i].won + o.winRange[i].won);
    }
    for (int i = 0; i < kBaseWinRangeCount; ++i) {
      baseWinRange[i].hits += o.baseWinRange[i].hits;
      baseWinRange[i].won = round2(baseWinRange[i].won + o.baseWinRange[i].won);
    }
    for (int s = 0; s < kLineSymCount; ++s) {
      for (int k = 0; k < kLineOakCount; ++k) {
        lineSymOak[s][k].hits += o.lineSymOak[s][k].hits;
        lineSymOak[s][k].won += o.lineSymOak[s][k].won;
      }
    }
  }
};

} // namespace bambootower
