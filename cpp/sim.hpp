#pragma once

#include "base_game.hpp"
#include "bonus_game.hpp"
#include "config.hpp"
#include "rng.hpp"
#include "stats.hpp"
#include "types.hpp"

#include <atomic>
#include <cmath>
#include <cstdio>
#include <chrono>
#include <cstdint>
#include <functional>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace bambootower {

struct SimOptions {
  SimMode mode = SimMode::Main;
  long long spins = 100000;
  std::uint64_t seed = 1;
  /** Worker threads (0 = hardware_concurrency, min 1). */
  int threads = 0;
  Config cfg = Config::defaults();
};

struct SimReport {
  SimMode mode = SimMode::Main;
  long long spins = 0;
  double stakePerSpin = 1.0;
  double staked = 0.0;
  double totalWon = 0.0;
  double baseWon = 0.0;
  double collectWon = 0.0;
  double featureWon = 0.0;
  double bb1Won = 0.0;
  double bb3Won = 0.0;
  double rtp = 0.0;
  double meanX = 0.0;
  double hitRate = 0.0;
  double lineHitRate = 0.0;
  double baseCoinHitRate = 0.0;
  double fs1HitRate = 0.0;
  double bb1HitRate = 0.0;
  double bb3HitRate = 0.0;
  double baseToBonusHf = 0.0;
  double bestX = 0.0;      // max win × total bet (capped)
  long long bestHits = 0;  // rounds that hit that max
  double seconds = 0.0;
  bool bb1CostUnset = false;
  bool bb3CostUnset = false;
  double bet = 1.0;        // total bet; line-symbol avg win is in × bet
  Stats detail{};
};

/**
 * Stake per paid round.
 * BB1 uses Config::bb1CostX when set; if unset (TBD), provisional 1× so RTP
 * accounting stays finite — report flags bb1CostUnset.
 */
inline double stakeForMode(SimMode mode, const Config& cfg) {
  switch (mode) {
    case SimMode::BB1:
      if (cfg.bb1CostIsSet()) return cfg.bet * cfg.bb1CostX;
      return cfg.bet * 1.0; // provisional while bb1CostX is TBD / unset
    case SimMode::BB3:
      if (cfg.bb3CostIsSet()) return cfg.bet * cfg.bb3CostX;
      return cfg.bet * 1.0;
    case SimMode::Ante:
      return cfg.bet * ANTE_COST_X;
    case SimMode::CashFall:
    case SimMode::Main:
    case SimMode::Respin:
    default:
      return cfg.bet;
  }
}

inline void printProgress(int pct, long long spinsDone, long long totalSpins, const Stats& st,
                          double stake, std::chrono::steady_clock::time_point t0, int threads) {
  auto now = std::chrono::steady_clock::now();
  double elapsed = std::chrono::duration<double>(now - t0).count();
  double totalWon = st.baseWon + st.collectWon + st.featureWon + st.bb1Won + st.bb3Won;
  double totalRtp = st.staked > 0 ? 100.0 * totalWon / st.staked : 0.0;
  double baseRtp = st.staked > 0 ? 100.0 * st.baseWon / st.staked : 0.0;
  double bonusRtp =
      st.staked > 0 ? 100.0 * (st.featureWon + st.bb1Won + st.bb3Won) / st.staked : 0.0;
  double hf = st.spins > 0 ? 100.0 * static_cast<double>(st.hits) / st.spins : 0.0;
  double lineHf =
      st.spins > 0 ? 100.0 * static_cast<double>(st.baseHits) / st.spins : 0.0;
  double coinHf =
      st.spins > 0 ? 100.0 * static_cast<double>(st.collectHits) / st.spins : 0.0;
  double rate = elapsed > 0.0 ? static_cast<double>(spinsDone) / elapsed : 0.0;

  std::cerr << std::fixed << std::setprecision(2)
            << "[" << std::setw(3) << pct << "%]"
            << "  elapsed=" << std::setprecision(1) << elapsed << "s"
            << "  spins=" << spinsDone << "/" << totalSpins
            << std::setprecision(2)
            << "  Total RTP=" << totalRtp << "%"
            << "  Base RTP=" << baseRtp << "%"
            << "  Bonus RTP=" << bonusRtp << "%"
            << "  HF=" << hf << "%"
            << "  LineHF=" << lineHf << "%"
            << "  CoinHF=" << coinHf << "%"
            << "  (stake/spin=" << stake << "×"
            << "  threads=" << threads
            << "  " << std::setprecision(0) << rate << " spins/s)\n"
            << std::flush;
}

/**
 * One paid round.
 * Main/Respin/Ante: base → Coin Respin and/or natural fs1 (exactly 6 coins).
 * Ante uses the Ante pack and stakes bet × ANTE_COST_X (default 1.5×).
 * CashFall/fs1: force fs1 with empty carry.
 * BB1: buy → fs1 with the same 6-coin base carry as a natural trigger
 *       (stake = bet × bb1CostX, default 75×).
 * BB3: same 6-coin fs1 entry as BB1 for now, using the copied BB3 pack
 *       (stake = bet × bb3CostX, default 300×).
 */
inline RoundResult playSpin(SimMode mode, Rng& rng, const Config& cfg, Stats& st) {
  RoundResult res;
  if (mode == SimMode::BB1) {
    auto feat = playBb1Buy(rng, cfg, st, cfg.maxWinX);
    res.bb1Buy = true;
    res.cashFall = true;
    res.featureX = feat.boardX;
    res.fs1Steps = feat.steps;
    res.bonusWin = round2(feat.boardX * cfg.bet);
    st.bb1Won = round2(st.bb1Won + res.bonusWin);
    st.bb1Trig++;
    if (res.bonusWin > 0.0) st.bb1Hits++;
    res.totalX = feat.boardX;
    res.total = res.bonusWin;
    if (feat.winCapReached) {
      res.winCapReached = true;
      st.maxWinCap.hits++;
      st.maxWinCap.won = round2(st.maxWinCap.won + res.total);
    }
  } else if (mode == SimMode::BB3) {
    auto feat = playBb3Buy(rng, cfg, st, cfg.maxWinX);
    res.bb3Buy = true;
    res.cashFall = true;
    res.featureX = feat.boardX;
    res.fs1Steps = feat.steps;
    res.bonusWin = round2(feat.boardX * cfg.bet);
    st.bb3Won = round2(st.bb3Won + res.bonusWin);
    st.bb3Trig++;
    if (res.bonusWin > 0.0) st.bb3Hits++;
    res.totalX = feat.boardX;
    res.total = res.bonusWin;
    if (feat.winCapReached) {
      res.winCapReached = true;
      st.maxWinCap.hits++;
      st.maxWinCap.won = round2(st.maxWinCap.won + res.total);
    }
  } else if (mode == SimMode::CashFall) {
    auto feat = playCashFallBuy(rng, cfg, st, cfg.maxWinX);
    res.featureX = feat.boardX;
    res.fs1Steps = feat.steps;
    res.bonusWin = round2(feat.boardX * cfg.bet);
    res.cashFall = true;
    st.featureWon = round2(st.featureWon + res.bonusWin);
    st.cashFallTrig++;
    if (res.bonusWin > 0.0) st.fs1Hits++;
    res.totalX = feat.boardX;
    res.total = res.bonusWin;
    if (feat.winCapReached) {
      res.winCapReached = true;
      st.maxWinCap.hits++;
      st.maxWinCap.won = round2(st.maxWinCap.won + res.total);
    }
  } else {
    res = playBaseRound(rng, cfg, st);
    if (res.cashFall && res.bonusWin > 0.0) st.fs1Hits++;
  }
  return res;
}

inline std::uint64_t workerSeed(std::uint64_t seed, unsigned tid) {
  std::uint64_t x = seed + 0x9E3779B97F4A7C15ULL * (static_cast<std::uint64_t>(tid) + 1ULL);
  x ^= x >> 30;
  x *= 0xBF58476D1CE4E5B9ULL;
  x ^= x >> 27;
  x *= 0x94D049BB133111EBULL;
  x ^= x >> 31;
  return x ? x : 1ULL;
}

inline void runWorkerSpins(SimMode mode, const Config& cfg, double stake,
                           long long spins, std::uint64_t seed, Stats& st,
                           std::atomic<long long>* progress,
                           const std::function<void(long long done, const Stats&)>* onTick) {
  Rng rng(seed);
  st.reset();
  constexpr long long kProgressChunk = 2048;

  for (long long n = 0; n < spins; ++n) {
    st.spins++;
    st.staked = round2(st.staked + stake);

    RoundResult res = playSpin(mode, rng, cfg, st);

    if (res.lineWin > 0.0) st.baseHits++;
    if (res.collectWin > 0.0) st.collectHits++;
    if (res.lineWin > 0.0 || res.collectWin > 0.0) st.hits++;
    if (res.coinRespin) st.coinRespinTrig++;
    {
      const double invBet = cfg.bet > 0.0 ? 1.0 / cfg.bet : 0.0;
      const double lineX = res.lineWin * invBet;
      const double collectX = res.collectWin * invBet;
      const double featX = (res.bb1Buy || res.bb3Buy) ? 0.0 : res.featureX;
      const double bb1X = res.bb1Buy ? res.featureX : 0.0;
      const double bb3X = res.bb3Buy ? res.featureX : 0.0;
      st.recordSpin(res.totalX, lineX, collectX, featX, bb1X, bb3X, cfg.maxWinX);
      if (mode == SimMode::BB1) st.recordCostBands(res.totalX, cfg.bb1CostX);
      else if (mode == SimMode::BB3) st.recordCostBands(res.totalX, cfg.bb3CostX);
    }

    const long long done = n + 1;
    if (progress && (done % kProgressChunk == 0 || done == spins)) {
      const long long chunk =
          (done % kProgressChunk == 0) ? kProgressChunk : (done % kProgressChunk);
      progress->fetch_add(chunk, std::memory_order_relaxed);
    }
    if (onTick && (done % kProgressChunk == 0 || done == spins))
      (*onTick)(done, st);
  }
  st.finalizeStreaks();
}

inline void printFs1BonusSummary(const Fs1BonusStats& b);
inline void printLineSymbolSummary(const SimReport& r);

inline SimReport runSim(const SimOptions& opts) {
  const Config& cfg = opts.cfg;
  double stake = stakeForMode(opts.mode, cfg);

  unsigned hc = std::thread::hardware_concurrency();
  if (hc == 0) hc = 1;
  int threads = opts.threads;
  if (threads <= 0) threads = static_cast<int>(hc);
  if (threads < 1) threads = 1;
  if (static_cast<long long>(threads) > opts.spins)
    threads = static_cast<int>(opts.spins);

  auto t0 = std::chrono::steady_clock::now();
  const long long total = opts.spins;

  std::cerr << "Sim start  mode=" << modeName(opts.mode)
            << "  spins=" << total
            << "  seed=" << opts.seed
            << "  stake/spin=" << stake << "×"
            << (opts.mode == SimMode::BB1 && !cfg.bb1CostIsSet()
                    ? "  (BB1 cost TBD — provisional 1×)"
                    : "")
            << (opts.mode == SimMode::BB3 && !cfg.bb3CostIsSet()
                    ? "  (BB3 cost TBD — provisional 1×)"
                    : "")
            << "  threads=" << threads
            << "\n"
            << std::flush;

  Stats st{};
  std::atomic<long long> progress{0};

  if (threads == 1) {
    int nextPct = 10;
    std::function<void(long long, const Stats&)> tick =
        [&](long long done, const Stats& local) {
          int pct = total > 0 ? static_cast<int>((100.0 * done) / total) : 100;
          while (nextPct <= 100 && pct >= nextPct) {
            printProgress(nextPct, done, total, local, stake, t0, 1);
            nextPct += 10;
          }
        };
    runWorkerSpins(opts.mode, cfg, stake, total, opts.seed, st, nullptr, &tick);
    if (nextPct <= 100) printProgress(100, st.spins, total, st, stake, t0, 1);
  } else {
    std::vector<Stats> locals(static_cast<size_t>(threads));
    std::vector<std::thread> pool;

    long long base = total / threads;
    long long rem = total % threads;
    for (int t = 0; t < threads; ++t) {
      long long n = base + (t < rem ? 1 : 0);
      if (n <= 0) continue;
      pool.emplace_back([&, t, n]() {
        runWorkerSpins(opts.mode, cfg, stake, n,
                       workerSeed(opts.seed, static_cast<unsigned>(t)),
                       locals[static_cast<size_t>(t)], &progress, nullptr);
      });
    }

    int nextPct = 10;
    while (true) {
      long long done = progress.load(std::memory_order_relaxed);
      if (done >= total) break;
      int pct = total > 0 ? static_cast<int>((100.0 * done) / total) : 100;
      while (nextPct < 100 && pct >= nextPct) {
        auto now = std::chrono::steady_clock::now();
        double elapsed = std::chrono::duration<double>(now - t0).count();
        double rate = elapsed > 0.0 ? static_cast<double>(done) / elapsed : 0.0;
        std::cerr << std::fixed << std::setprecision(1)
                  << "[" << std::setw(3) << nextPct << "%]"
                  << "  elapsed=" << elapsed << "s"
                  << "  spins=" << done << "/" << total
                  << "  threads=" << threads
                  << "  " << std::setprecision(0) << rate << " spins/s\n"
                  << std::flush;
        nextPct += 10;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    for (auto& th : pool) th.join();
    for (auto& local : locals) st.add(local);
    printProgress(100, st.spins, total, st, stake, t0, threads);
  }

  auto t1 = std::chrono::steady_clock::now();
  double seconds = std::chrono::duration<double>(t1 - t0).count();

  SimReport r;
  r.mode = opts.mode;
  r.spins = st.spins;
  r.stakePerSpin = stake;
  r.bet = cfg.bet;
  r.staked = st.staked;
  r.baseWon = st.baseWon;
  r.collectWon = st.collectWon;
  r.featureWon = st.featureWon;
  r.bb1Won = st.bb1Won;
  r.bb3Won = st.bb3Won;
  r.totalWon = round2(st.baseWon + st.collectWon + st.featureWon + st.bb1Won + st.bb3Won);
  r.rtp = r.staked > 0 ? r.totalWon / r.staked : 0.0;
  r.meanX = st.spins > 0 ? (r.totalWon / cfg.bet) / st.spins : 0.0;
  r.hitRate = st.spins > 0 ? static_cast<double>(st.hits) / st.spins : 0.0;
  r.lineHitRate =
      st.spins > 0 ? static_cast<double>(st.baseHits) / st.spins : 0.0;
  r.baseCoinHitRate =
      st.spins > 0 ? static_cast<double>(st.collectHits) / st.spins : 0.0;
  r.fs1HitRate =
      st.spins > 0 ? static_cast<double>(st.fs1Hits) / st.spins : 0.0;
  r.bb1HitRate =
      st.spins > 0 ? static_cast<double>(st.bb1Hits) / st.spins : 0.0;
  r.bb3HitRate =
      st.spins > 0 ? static_cast<double>(st.bb3Hits) / st.spins : 0.0;
  r.baseToBonusHf =
      st.spins > 0 ? static_cast<double>(st.fs1Bonus.entriesNatural) / st.spins : 0.0;
  r.bestX = st.bestX;
  r.bestHits = st.bestHits;
  r.seconds = seconds;
  r.bb1CostUnset = (opts.mode == SimMode::BB1 && !cfg.bb1CostIsSet());
  r.bb3CostUnset = (opts.mode == SimMode::BB3 && !cfg.bb3CostIsSet());
  r.detail = st;

  std::cerr << std::fixed << std::setprecision(2)
            << "Hit frequency summary  overall=" << (100.0 * r.hitRate) << "%"
            << "  line=" << (100.0 * r.lineHitRate) << "%"
            << "  base_coin=" << (100.0 * r.baseCoinHitRate) << "%"
            << "  fs1=" << (100.0 * r.fs1HitRate) << "%"
            << "  bb1=" << (100.0 * r.bb1HitRate) << "%"
            << "  bb3=" << (100.0 * r.bb3HitRate) << "%"
            << "  base_to_bonus_hf=" << (100.0 * r.baseToBonusHf) << "%"
            << "  (hits=" << st.hits
            << "  lineHits=" << st.baseHits
            << "  coinHits=" << st.collectHits
            << " / spins=" << st.spins << ")\n"
            << "Variance summary (×bet)  total=" << st.varianceTotal()
            << "  base=" << st.varianceBase()
            << "  line=" << st.varianceLine()
            << "  base_coin=" << st.varianceCollect()
            << "  fs1=" << st.varianceFs1()
            << "  bb1=" << st.varianceBb1()
            << "  bb3=" << st.varianceBb3()
            << "  (n=" << st.paidCount << ")\n"
            << "Max win  " << std::setprecision(4) << st.bestX << "× bet"
            << "  hits=" << st.bestHits;
  if (st.bestHits > 0 && st.spins > 0) {
    std::cerr << "  odds=1 in "
              << (static_cast<double>(st.spins) / static_cast<double>(st.bestHits));
  } else {
    std::cerr << "  odds=n/a";
  }
  std::cerr << "\n"
            << "Max win base  " << std::setprecision(4) << st.bestBaseX << "× bet"
            << "  hits=" << st.bestBaseHits
            << "  line=" << st.bestBaseLineX
            << "  feature=" << st.bestBaseFeatureX << "\n";
  printFs1BonusSummary(st.fs1Bonus);
  printLineSymbolSummary(r);
  std::cerr << std::flush;

  return r;
}

inline void csvEscape(std::ostringstream& o, const std::string& s) {
  bool needQuotes = s.find_first_of(",\"\n\r") != std::string::npos;
  if (!needQuotes) {
    o << s;
    return;
  }
  o << '"';
  for (char c : s) {
    if (c == '"') o << "\"\"";
    else o << c;
  }
  o << '"';
}

inline void csvRow(std::ostringstream& o, const std::string& section, const std::string& label,
                   long long hits, double oddsPct, double avgX, double rtpPct) {
  csvEscape(o, section);
  o << ',';
  csvEscape(o, label);
  o << ',' << hits << ',' << std::fixed << std::setprecision(6)
    << oddsPct << ',' << avgX << ',' << rtpPct << '\n';
}

inline void appendFs1BonusCsv(std::ostringstream& o, const Fs1BonusStats& b) {
  const double n = b.bonuses > 0 ? static_cast<double>(b.bonuses) : 0.0;
  csvRow(o, "fs1", "entries", b.bonuses, 0.0, 0.0, 0.0);
  csvRow(o, "fs1", "entries_natural", b.entriesNatural, 0.0, 0.0, 0.0);
  csvRow(o, "fs1", "entries_bb1", b.entriesBb1, 0.0, 0.0, 0.0);
  csvRow(o, "fs1", "entries_bb3", b.entriesBb3, 0.0, 0.0, 0.0);
  if (b.entriesForce > 0)
    csvRow(o, "fs1", "entries_force", b.entriesForce, 0.0, 0.0, 0.0);

  double allWin = 0.0;
  for (int c = 0; c < COLS; ++c) {
    allWin += b.winX[c];
    csvRow(o, "fs1_win", std::string("reel_") + std::to_string(c + 1),
           b.bonuses, 0.0, b.avgWinReel(c), 0.0);
  }
  csvRow(o, "fs1_win", "overall", b.bonuses, 0.0,
         n > 0.0 ? allWin / n : 0.0, 0.0);

  const long long allRolls = b.rollsOverall();
  auto oddsRow = [&](const std::string& label, long long count, long long rolls,
                     long long seen) {
    const double perRoll =
        rolls > 0 ? 100.0 * static_cast<double>(count) / static_cast<double>(rolls)
                  : 0.0;
    const double perBonus = n > 0.0 ? static_cast<double>(count) / n : 0.0;
    const double seenPct =
        n > 0.0 ? 100.0 * static_cast<double>(seen) / n : 0.0;
    csvRow(o, "fs1_odds", label, count, perRoll, perBonus, seenPct);
  };
  for (int c = 0; c < COLS; ++c) {
    for (int s = 0; s < kFs1SymCount; ++s) {
      oddsRow(std::string("reel_") + std::to_string(c + 1) + "_" + fs1SymName(s),
              b.sym[c][s], b.rolls[c], b.seenBonus[c][s]);
    }
  }
  for (int s = 0; s < kFs1SymCount; ++s)
    oddsRow(std::string("overall_") + fs1SymName(s), b.symOverall(s), allRolls,
            b.seenAny[s]);

  for (int c = 0; c < COLS; ++c) {
    csvRow(o, "fs1_spins", std::string("reel_") + std::to_string(c + 1),
           b.maxSpins[c], 0.0, b.avgSpinsReel(c), 0.0);
  }
  csvRow(o, "fs1_spins", "overall", b.maxSteps, 0.0, b.avgSpinsOverall(), 0.0);
  csvRow(o, "fs1_spins", "steps", b.maxSteps, 0.0, b.avgSteps(), 0.0);
}

/**
 * Base line-symbol rows. hits = winning paylines; odds_pct = line hits per paid
 * spin; avg_x = average win of one hit in × total bet; rtp_pct = share of stake.
 * Symbol rows (H1..L5) sum their oak rows. total sums every line win.
 */
inline void lineSymbolRow(std::ostringstream& o, const SimReport& r, const std::string& label,
                          const HitWin& w) {
  const double spins = static_cast<double>(r.spins > 0 ? r.spins : 1);
  const double avgX = w.hits > 0 && r.bet > 0.0
                          ? w.won / static_cast<double>(w.hits) / r.bet
                          : 0.0;
  const double rtpPct = r.staked > 0.0 ? 100.0 * w.won / r.staked : 0.0;
  csvRow(o, "line_sym", label, w.hits, 100.0 * static_cast<double>(w.hits) / spins, avgX,
         rtpPct);
}

inline void appendLineSymbolCsv(std::ostringstream& o, const SimReport& r) {
  const Stats& st = r.detail;
  if (st.baseBoards <= 0) return;
  HitWin all;
  for (int s = 0; s < kLineSymCount; ++s) {
    for (int k = 0; k < kLineOakCount; ++k)
      lineSymbolRow(o, r, lineSymLabel(s, k), st.lineSymOak[s][k]);
    const HitWin t = st.lineSymTotal(s);
    all.hits += t.hits;
    all.won += t.won;
    lineSymbolRow(o, r, lineSymLabel(s, 0).substr(0, 2), t);
  }
  lineSymbolRow(o, r, "total", all);
}

/** stderr table for the line-symbol rows; skipped for modes without a base board. */
inline void printLineSymbolSummary(const SimReport& r) {
  const Stats& st = r.detail;
  if (st.baseBoards <= 0) return;
  std::cerr << "Line symbols (base; hits = winning paylines, odds = line hits per paid spin,"
               " avg = × bet, RTP = share of stake)\n";
  std::cerr << std::fixed;
  for (int s = 0; s < kLineSymCount; ++s) {
    for (int k = 0; k <= kLineOakCount; ++k) {
      const HitWin w = k < kLineOakCount ? st.lineSymOak[s][k] : st.lineSymTotal(s);
      const std::string label =
          k < kLineOakCount ? lineSymLabel(s, k) : lineSymLabel(s, 0).substr(0, 2) + "_any";
      const double odds = r.spins > 0 ? 100.0 * static_cast<double>(w.hits) /
                                            static_cast<double>(r.spins)
                                      : 0.0;
      const double avgX = w.hits > 0 && r.bet > 0.0
                              ? w.won / static_cast<double>(w.hits) / r.bet
                              : 0.0;
      const double rtpPct = r.staked > 0.0 ? 100.0 * w.won / r.staked : 0.0;
      std::cerr << "  " << std::left << std::setw(8) << label << std::right
                << "  hits=" << std::setw(10) << w.hits
                << "  odds=" << std::setprecision(4) << std::setw(9) << odds << "%"
                << "  avg=" << std::setprecision(4) << std::setw(9) << avgX << "×"
                << "  rtp=" << std::setprecision(4) << std::setw(9) << rtpPct << "%\n";
    }
  }
  std::cerr << "  total     rtp=" << std::setprecision(4)
            << (r.staked > 0.0 ? 100.0 * st.lineSymWon() / r.staked : 0.0) << "%\n";
}

inline void printFs1BonusSummary(const Fs1BonusStats& b) {
  std::cerr << "fs1 bonus  entries=" << b.bonuses
            << "  natural=" << b.entriesNatural
            << "  bb1=" << b.entriesBb1
            << "  bb3=" << b.entriesBb3;
  if (b.entriesForce > 0) std::cerr << "  force=" << b.entriesForce;
  std::cerr << "\n";
  if (b.bonuses <= 0) {
    std::cerr << "  (no fs1 bonuses in this run)\n";
    return;
  }
  std::cerr << std::fixed << std::setprecision(4);
  double allWin = 0.0;
  std::cerr << "  win ×bet";
  for (int c = 0; c < COLS; ++c) {
    allWin += b.winX[c];
    std::cerr << "  reel" << (c + 1) << "=" << b.avgWinReel(c);
  }
  std::cerr << "  overall=" << (allWin / static_cast<double>(b.bonuses)) << "\n";

  const long long allRolls = b.rollsOverall();
  std::cerr << std::setprecision(2);
  std::cerr << "  symbol odds  (per-roll % / per-bonus count / seen-in-bonus %)\n";
  auto printOdds = [&](const char* label, const long long* counts, long long rolls,
                       const long long* seen) {
    std::cerr << "    " << label;
    for (int s = 0; s < kFs1SymCount; ++s) {
      const double perRoll =
          rolls > 0 ? 100.0 * static_cast<double>(counts[s]) /
                          static_cast<double>(rolls)
                    : 0.0;
      const double perBonus =
          static_cast<double>(counts[s]) / static_cast<double>(b.bonuses);
      const double seenPct =
          100.0 * static_cast<double>(seen[s]) / static_cast<double>(b.bonuses);
      std::cerr << "  " << fs1SymName(s) << "=" << perRoll << "/" << std::setprecision(3)
                << perBonus << std::setprecision(2) << "/" << seenPct;
    }
    std::cerr << "\n";
  };
  for (int c = 0; c < COLS; ++c) {
    char label[16];
    std::snprintf(label, sizeof(label), "reel %d", c + 1);
    printOdds(label, b.sym[c], b.rolls[c], b.seenBonus[c]);
  }
  long long overallCount[kFs1SymCount]{};
  for (int s = 0; s < kFs1SymCount; ++s) overallCount[s] = b.symOverall(s);
  printOdds("overall", overallCount, allRolls, b.seenAny);

  std::cerr << std::setprecision(4);
  std::cerr << "  spins";
  for (int c = 0; c < COLS; ++c)
    std::cerr << "  reel" << (c + 1) << "=" << b.avgSpinsReel(c) << "/"
              << b.maxSpins[c];
  std::cerr << "  overall=" << b.avgSpinsOverall()
            << "  steps=" << b.avgSteps() << "/" << b.maxSteps << "\n";
  std::cerr << "  (spins shown as average/max; overall is rolls per bonus; steps is average/max steps)\n";
}

inline std::string formatReport(const SimReport& r) {
  const Stats& st = r.detail;
  std::ostringstream o;
  o << "section,label,hits,odds_pct,avg_x,rtp_pct\n";

  const double spins = static_cast<double>(r.spins > 0 ? r.spins : 1);
  auto odds = [&](long long h) { return 100.0 * static_cast<double>(h) / spins; };
  auto avg = [&](long long h, double wonCredits) {
    return h > 0 ? (wonCredits / static_cast<double>(h)) / r.stakePerSpin : 0.0;
  };
  auto rtp = [&](double wonCredits) {
    return r.staked > 0 ? 100.0 * wonCredits / r.staked : 0.0;
  };

  csvRow(o, "summary", "spins", r.spins, 100.0, r.meanX, 100.0 * r.rtp);
  csvRow(o, "summary", "total", r.spins, 100.0, r.meanX, 100.0 * r.rtp);
  csvRow(o, "summary", "overall_hit_freq", st.hits, odds(st.hits), 0.0, 0.0);
  csvRow(o, "summary", "line_hit_freq", st.baseHits, odds(st.baseHits), 0.0, 0.0);
  csvRow(o, "summary", "base_coin_hit_freq", st.collectHits, odds(st.collectHits),
         0.0, 0.0);
  csvRow(o, "summary", "fs1_hit_freq", st.fs1Hits, odds(st.fs1Hits), 0.0, 0.0);
  csvRow(o, "summary", "bb1_hit_freq", st.bb1Hits, odds(st.bb1Hits), 0.0, 0.0);
  csvRow(o, "summary", "bb3_hit_freq", st.bb3Hits, odds(st.bb3Hits), 0.0, 0.0);
  csvRow(o, "summary", "base_to_bonus_hf", st.fs1Bonus.entriesNatural,
         odds(st.fs1Bonus.entriesNatural), 0.0, 0.0);
  // max_win: avg_x = highest capped return in bet units (× total bet).
  // max_win_odds: avg_x = N where the max was hit 1 time in N paid rounds.
  const double maxWinOddsN =
      st.bestHits > 0 ? spins / static_cast<double>(st.bestHits) : 0.0;
  csvRow(o, "summary", "max_win", st.bestHits, odds(st.bestHits), st.bestX, 0.0);
  csvRow(o, "summary", "max_win_odds", st.bestHits, odds(st.bestHits), maxWinOddsN,
         0.0);
  // Base-game-only maxima. avg_x is the highest ×bet win. odds avg_x is 1 in N.
  // max_win_base = line + Coin Respin. fs1 is excluded.
  auto baseOddsN = [&](long long h) {
    return h > 0 ? spins / static_cast<double>(h) : 0.0;
  };
  csvRow(o, "summary", "max_win_base", st.bestBaseHits, odds(st.bestBaseHits),
         st.bestBaseX, 0.0);
  csvRow(o, "summary", "max_win_base_odds", st.bestBaseHits, odds(st.bestBaseHits),
         baseOddsN(st.bestBaseHits), 0.0);
  csvRow(o, "summary", "max_win_base_line", st.bestBaseLineHits, odds(st.bestBaseLineHits),
         st.bestBaseLineX, 0.0);
  csvRow(o, "summary", "max_win_base_line_odds", st.bestBaseLineHits,
         odds(st.bestBaseLineHits), baseOddsN(st.bestBaseLineHits), 0.0);
  csvRow(o, "summary", "max_win_base_feature", st.bestBaseFeatureHits,
         odds(st.bestBaseFeatureHits), st.bestBaseFeatureX, 0.0);
  csvRow(o, "summary", "max_win_base_feature_odds", st.bestBaseFeatureHits,
         odds(st.bestBaseFeatureHits), baseOddsN(st.bestBaseFeatureHits), 0.0);
  auto oneIn = [&](long long h) {
    return h > 0 ? spins / static_cast<double>(h) : 0.0;
  };
  csvRow(o, "summary", "zero_win_rate", st.zeroWins, odds(st.zeroWins), oneIn(st.zeroWins),
         0.0);
  csvRow(o, "summary", "cap_hit", st.capHits, odds(st.capHits), oneIn(st.capHits), 0.0);
  csvRow(o, "summary", "overall_hit_odds", st.hits, odds(st.hits), oneIn(st.hits), 0.0);
  csvRow(o, "summary", "line_hit_odds", st.baseHits, odds(st.baseHits), oneIn(st.baseHits),
         0.0);
  csvRow(o, "summary", "base_coin_odds", st.collectHits, odds(st.collectHits),
         oneIn(st.collectHits), 0.0);
  csvRow(o, "summary", "coin_respin_odds", st.coinRespinTrig, odds(st.coinRespinTrig),
         oneIn(st.coinRespinTrig), 0.0);
  csvRow(o, "summary", "fs1_odds", st.cashFallTrig, odds(st.cashFallTrig),
         oneIn(st.cashFallTrig), 0.0);
  csvRow(o, "summary", "base_to_bonus_odds", st.fs1Bonus.entriesNatural,
         odds(st.fs1Bonus.entriesNatural), oneIn(st.fs1Bonus.entriesNatural), 0.0);
  csvRow(o, "summary", "bb1_odds", st.bb1Trig, odds(st.bb1Trig), oneIn(st.bb1Trig), 0.0);
  csvRow(o, "summary", "bb3_odds", st.bb3Trig, odds(st.bb3Trig), oneIn(st.bb3Trig), 0.0);
  const double sd = std::sqrt(st.varianceTotal());
  const double nPaid = static_cast<double>(st.paidCount > 0 ? st.paidCount : 1);
  const double stakeX = r.stakePerSpin;
  const double rtpSe =
      stakeX > 0.0 ? 100.0 * (sd / std::sqrt(nPaid)) / stakeX : 0.0;
  const double rtpPct = 100.0 * r.rtp;
  csvRow(o, "summary", "total_stddev", 0, 0.0, sd, 0.0);
  csvRow(o, "summary", "rtp_se", 0, 0.0, rtpSe, 0.0);
  csvRow(o, "summary", "rtp_ci95_low", 0, 0.0, rtpPct - 1.96 * rtpSe, 0.0);
  csvRow(o, "summary", "rtp_ci95_high", 0, 0.0, rtpPct + 1.96 * rtpSe, 0.0);
  csvRow(o, "summary", "under_cost", st.bbUnderCost, odds(st.bbUnderCost),
         oneIn(st.bbUnderCost), 0.0);
  csvRow(o, "summary", "over_cost", st.bbOverCost, odds(st.bbOverCost),
         oneIn(st.bbOverCost), 0.0);
  csvRow(o, "summary", "over_cost_1_5x", st.bbOver15, odds(st.bbOver15),
         oneIn(st.bbOver15), 0.0);
  csvRow(o, "summary", "over_cost_2x", st.bbOver2, odds(st.bbOver2), oneIn(st.bbOver2),
         0.0);
  csvRow(o, "summary", "over_cost_3x", st.bbOver3, odds(st.bbOver3), oneIn(st.bbOver3),
         0.0);
  csvRow(o, "summary", "over_cost_5x", st.bbOver5, odds(st.bbOver5), oneIn(st.bbOver5),
         0.0);
  csvRow(o, "summary", "total_variance", 0, 0.0, st.varianceTotal(), 0.0);
  csvRow(o, "summary", "base_variance", 0, 0.0, st.varianceBase(), 0.0);
  csvRow(o, "summary", "line_variance", 0, 0.0, st.varianceLine(), 0.0);
  csvRow(o, "summary", "base_coin_variance", 0, 0.0, st.varianceCollect(), 0.0);
  csvRow(o, "summary", "fs1_variance", 0, 0.0, st.varianceFs1(), 0.0);
  csvRow(o, "summary", "bb1_variance", 0, 0.0, st.varianceBb1(), 0.0);
  csvRow(o, "summary", "bb3_variance", 0, 0.0, st.varianceBb3(), 0.0);
  csvRow(o, "summary", "base_lines", st.baseHits, odds(st.baseHits),
         avg(st.baseHits, st.baseWon), rtp(st.baseWon));
  csvRow(o, "summary", "collect", st.collectTrig, odds(st.collectTrig),
         avg(st.collectTrig, st.collectWon), rtp(st.collectWon));
  csvRow(o, "summary", "fs1", st.cashFallTrig, odds(st.cashFallTrig),
         avg(st.cashFallTrig, st.featureWon), rtp(st.featureWon));
  csvRow(o, "summary", "cashfall", st.cashFallTrig, odds(st.cashFallTrig),
         avg(st.cashFallTrig, st.featureWon), rtp(st.featureWon));
  csvRow(o, "summary", "bb1", st.bb1Trig, odds(st.bb1Trig),
         avg(st.bb1Trig, st.bb1Won), rtp(st.bb1Won));
  csvRow(o, "summary", "bb3", st.bb3Trig, odds(st.bb3Trig),
         avg(st.bb3Trig, st.bb3Won), rtp(st.bb3Won));
  csvRow(o, "summary", "coin_respin", st.coinRespinTrig, odds(st.coinRespinTrig),
         avg(st.coinRespinTrig, st.collectWon), rtp(st.collectWon));
  csvRow(o, "summary", "panda_random_bonus", st.pandaBonus.hits, odds(st.pandaBonus.hits),
         avg(st.pandaBonus.hits, st.pandaBonus.won), rtp(st.pandaBonus.won));
  csvRow(o, "summary", "panda_random_respin", st.pandaRespin.hits, odds(st.pandaRespin.hits),
         avg(st.pandaRespin.hits, st.pandaRespin.won), rtp(st.pandaRespin.won));

  const double boards = static_cast<double>(st.baseBoards > 0 ? st.baseBoards : 1);
  auto boardOdds = [&](long long h) {
    return st.baseBoards > 0 ? 100.0 * static_cast<double>(h) / boards : 0.0;
  };
  auto boardOneIn = [&](long long h) {
    return h > 0 && st.baseBoards > 0
               ? static_cast<double>(st.baseBoards) / static_cast<double>(h)
               : 0.0;
  };
  csvRow(o, "base_gen", "collector_land", st.collectorLands, boardOdds(st.collectorLands),
         boardOneIn(st.collectorLands), 0.0);
  for (int c = 0; c <= 6; ++c) {
    csvRow(o, "base_gen", std::string("coin_count_") + std::to_string(c),
           st.coinCountHits[c], boardOdds(st.coinCountHits[c]),
           boardOneIn(st.coinCountHits[c]), 0.0);
  }
  csvRow(o, "base_gen", "reelset_Main1", st.reelMain1, boardOdds(st.reelMain1),
         boardOneIn(st.reelMain1), 0.0);
  csvRow(o, "base_gen", "reelset_Main2", st.reelMain2, boardOdds(st.reelMain2),
         boardOneIn(st.reelMain2), 0.0);
  csvRow(o, "base_gen", "reelset_Bad1", st.reelBad1, boardOdds(st.reelBad1),
         boardOneIn(st.reelBad1), 0.0);
  csvRow(o, "base_gen", "reelset_Bad2", st.reelBad2, boardOdds(st.reelBad2),
         boardOneIn(st.reelBad2), 0.0);
  if (st.reelOther > 0)
    csvRow(o, "base_gen", "reelset_other", st.reelOther, boardOdds(st.reelOther),
           boardOneIn(st.reelOther), 0.0);

  csvRow(o, "win_pct", "p50", st.paidCount, 0.0, st.winPercentile(0.50), 0.0);
  csvRow(o, "win_pct", "p90", st.paidCount, 0.0, st.winPercentile(0.90), 0.0);
  csvRow(o, "win_pct", "p95", st.paidCount, 0.0, st.winPercentile(0.95), 0.0);
  csvRow(o, "win_pct", "p99", st.paidCount, 0.0, st.winPercentile(0.99), 0.0);

  for (int i = 0; i < kWinRangeCount; ++i) {
    csvRow(o, "win_range", winRangeName(i), st.winRange[i].hits, odds(st.winRange[i].hits),
           avg(st.winRange[i].hits, st.winRange[i].won), rtp(st.winRange[i].won));
  }
  for (int i = 0; i < kBaseWinRangeCount; ++i) {
    csvRow(o, "base_win_range", baseWinRangeName(i), st.baseWinRange[i].hits,
           odds(st.baseWinRange[i].hits),
           avg(st.baseWinRange[i].hits, st.baseWinRange[i].won),
           rtp(st.baseWinRange[i].won));
  }

  appendFs1BonusCsv(o, st.fs1Bonus);
  appendLineSymbolCsv(o, r);

  o << "meta,mode," << modeName(r.mode) << ",,,,," << "\n";
  o << "meta,seconds," << std::fixed << std::setprecision(3) << r.seconds << ",,,,," << "\n";
  o << "meta,note,fs1_live_bb1_cost_"
    << (r.bb1CostUnset ? "TBD_provisional_1x" : "set") << ",,,,," << "\n";
  if (r.mode == SimMode::BB3) {
    o << "meta,note,fs1_live_bb3_cost_"
      << (r.bb3CostUnset ? "TBD_provisional_1x" : "set") << ",,,,," << "\n";
  }
  return o.str();
}

} // namespace bambootower
