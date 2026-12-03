#pragma once

#include "types.hpp"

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

/**
 * Lightweight stats accumulator (wild-descent shape, Cash-Fall labels).
 * Expanded detail bands land with full engine sections later.
 */
struct Stats {
  long long spins = 0;
  double staked = 0.0;
  double stakeX = 1.0;
  double baseWon = 0.0;     // line wins
  double collectWon = 0.0;  // collector / full-board collects
  double featureWon = 0.0;  // Cash-Fall
  // Hit-frequency counters (paid-spin denominators = spins):
  //   hits          — overall: lineWin > 0 and/or collectWin > 0
  //   baseHits      — line win: lineWin > 0
  //   collectHits   — base coin/collect: collectWin > 0 (Coin Respin path)
  long long hits = 0;
  long long baseHits = 0;
  long long collectHits = 0;
  long long collectTrig = 0;
  long long coinRespinTrig = 0;
  long long cashFallTrig = 0;
  long long featureTrig = 0; // alias for cashFallTrig in reports
  double bestX = 0.0;
  double biggestFeatX = 0.0;
  HitWin maxWinCap{};

  HitWin winRange[kWinRangeCount]{};
  HitWin baseWinRange[kBaseWinRangeCount]{};

  /**
   * Per-paid-spin ×bet moments (population Var = E[X²] − E[X]²).
   *   sumX        — total return (line + collect + feature, after cap)
   *   sumBaseX    — base game = line + collect (excludes Cash-Fall)
   *   sumLineX    — line wins only
   *   sumCollectX — base coin / Coin Respin collect only
   */
  double sumX = 0.0;
  double sumX2 = 0.0;
  double sumBaseX = 0.0;
  double sumBaseX2 = 0.0;
  double sumLineX = 0.0;
  double sumLineX2 = 0.0;
  double sumCollectX = 0.0;
  double sumCollectX2 = 0.0;
  long long paidCount = 0;

  void reset() { *this = Stats{}; }

  double varianceTotal() const { return popVariance(sumX, sumX2, paidCount); }
  /** Var of base-game ×bet (line + collect) per paid spin. */
  double varianceBase() const { return popVariance(sumBaseX, sumBaseX2, paidCount); }
  /** Var of line ×bet per paid spin. */
  double varianceLine() const { return popVariance(sumLineX, sumLineX2, paidCount); }
  /** Var of base coin/collect ×bet per paid spin. */
  double varianceCollect() const {
    return popVariance(sumCollectX, sumCollectX2, paidCount);
  }

  /**
   * @param totalX   capped total ×bet for the paid spin
   * @param lineX    line-win ×bet (also drives base_win_range)
   * @param collectX Coin Respin collect ×bet
   * @param featX    Cash-Fall ×bet
   */
  void recordSpin(double totalX, double lineX, double collectX, double featX) {
    const double baseGameX = lineX + collectX;
    sumX += totalX;
    sumX2 += totalX * totalX;
    sumBaseX += baseGameX;
    sumBaseX2 += baseGameX * baseGameX;
    sumLineX += lineX;
    sumLineX2 += lineX * lineX;
    sumCollectX += collectX;
    sumCollectX2 += collectX * collectX;
    paidCount++;

    if (totalX > bestX) bestX = totalX;
    if (featX > biggestFeatX) biggestFeatX = featX;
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

  void finalizeStreaks() {}

  void add(const Stats& o) {
    spins += o.spins;
    staked = round2(staked + o.staked);
    baseWon = round2(baseWon + o.baseWon);
    collectWon = round2(collectWon + o.collectWon);
    featureWon = round2(featureWon + o.featureWon);
    hits += o.hits;
    baseHits += o.baseHits;
    collectHits += o.collectHits;
    collectTrig += o.collectTrig;
    coinRespinTrig += o.coinRespinTrig;
    cashFallTrig += o.cashFallTrig;
    featureTrig += o.featureTrig;
    if (o.bestX > bestX) bestX = o.bestX;
    if (o.biggestFeatX > biggestFeatX) biggestFeatX = o.biggestFeatX;
    maxWinCap.hits += o.maxWinCap.hits;
    maxWinCap.won = round2(maxWinCap.won + o.maxWinCap.won);
    sumX += o.sumX;
    sumX2 += o.sumX2;
    sumBaseX += o.sumBaseX;
    sumBaseX2 += o.sumBaseX2;
    sumLineX += o.sumLineX;
    sumLineX2 += o.sumLineX2;
    sumCollectX += o.sumCollectX;
    sumCollectX2 += o.sumCollectX2;
    paidCount += o.paidCount;
    for (int i = 0; i < kWinRangeCount; ++i) {
      winRange[i].hits += o.winRange[i].hits;
      winRange[i].won = round2(winRange[i].won + o.winRange[i].won);
    }
    for (int i = 0; i < kBaseWinRangeCount; ++i) {
      baseWinRange[i].hits += o.baseWinRange[i].hits;
      baseWinRange[i].won = round2(baseWinRange[i].won + o.baseWinRange[i].won);
    }
  }
};

} // namespace bambootower
