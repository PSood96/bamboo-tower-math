#pragma once

#include "rng.hpp"
#include "types.hpp"

#include <array>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace bambootower {

/**
 * Config / weight-pack scaffold (wild-descent shape).
 *
 * Reelset *definitions* are shared; per-mode packs pick among them.
 * Base Main1/Main2 column weights are authored (wild-descent paste); Respin1 /
 * Bonus1 stay empty until asked. Do not retune weights unless asked.
 *
 * Design hooks (from cashfall proto):
 *   Main   — pay symbols + wild (CN/CL placed procedurally)
 *   Respin — blank / coin / mult / collector
 *   CashFall — tower fill + COLL / REPL / HEART / MULT specials (often procedural)
 *
 * Layout:
 *   1. Paytable + reelsets
 *   2. Main / Respin weight tables
 *   3. fs1 / BB1 weight tables
 *   4. Mode pack + Config (+ pick helpers)
 */

// =============================================================================
// 1. PAYTABLE + REELSETS
// =============================================================================

enum class ReelDraw {
  H1, H2, H3, L1, L2, L3, L4, L5,
  WW, CN, CL, RP, MU, HT, BL,
  COUNT
};
constexpr int kReelDrawCount = static_cast<int>(ReelDraw::COUNT);

struct Reelset {
  std::string id;
  /**
   * Per-symbol, per-column weights: w[draw][col].
   * Main1/Main2 authored; other sets zero until packs are authored.
   */
  std::array<std::array<double, COLS>, kReelDrawCount> w{};
};

inline Reelset makeEmptyReelset(const std::string& id) {
  Reelset rs;
  rs.id = id;
  // w default-initialized to 0
  return rs;
}

inline Reelset makeReelsetMain1() {
  Reelset rs;
  rs.id = "Main1";
  // WW: no wilds on reel 1
  rs.w[static_cast<size_t>(ReelDraw::WW)] = {{0, 8, 10, 10, 10}};
  rs.w[static_cast<size_t>(ReelDraw::H1)] = {{5, 50, 5, 50, 5}};
  rs.w[static_cast<size_t>(ReelDraw::H2)] = {{50, 5, 50, 5, 50}};
  rs.w[static_cast<size_t>(ReelDraw::H3)] = {{20, 50, 20, 50, 20}};
  rs.w[static_cast<size_t>(ReelDraw::L1)] = {{50, 5, 50, 5, 50}};
  rs.w[static_cast<size_t>(ReelDraw::L2)] = {{20, 50, 20, 50, 20}};
  rs.w[static_cast<size_t>(ReelDraw::L3)] = {{100, 80, 100, 80, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L4)] = {{80, 100, 80, 100, 80}};
  rs.w[static_cast<size_t>(ReelDraw::L5)] = {{100, 80, 100, 80, 100}};
  return rs;
}
inline Reelset makeReelsetMain2() {
  Reelset rs;
  rs.id = "Main2";
  // WW: no wilds on reel 1
  rs.w[static_cast<size_t>(ReelDraw::WW)] = {{0, 8, 10, 10, 10}};
  rs.w[static_cast<size_t>(ReelDraw::H1)] = {{50, 5, 50, 5, 50}};
  rs.w[static_cast<size_t>(ReelDraw::H2)] = {{5, 50, 5, 50, 5}};
  rs.w[static_cast<size_t>(ReelDraw::H3)] = {{50, 20, 50, 20, 50}};
  rs.w[static_cast<size_t>(ReelDraw::L1)] = {{5, 50, 5, 50, 5}};
  rs.w[static_cast<size_t>(ReelDraw::L2)] = {{50, 20, 50, 20, 50}};
  rs.w[static_cast<size_t>(ReelDraw::L3)] = {{80, 100, 80, 100, 80}};
  rs.w[static_cast<size_t>(ReelDraw::L4)] = {{100, 80, 100, 80, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L5)] = {{80, 100, 80, 100, 80}};
  return rs;
}

inline Reelset makeReelsetBad1() {
  Reelset rs;
  rs.id = "Bad1";
  // WW: no wilds on reel 1
  rs.w[static_cast<size_t>(ReelDraw::WW)] = {{0, 0, 0, 0, 0}};
  rs.w[static_cast<size_t>(ReelDraw::H1)] = {{100, 1, 100, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::H2)] = {{1, 100, 1, 100, 1}};
  rs.w[static_cast<size_t>(ReelDraw::H3)] = {{100, 1, 100, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L1)] = {{1, 100, 1, 100, 1}};
  rs.w[static_cast<size_t>(ReelDraw::L2)] = {{100, 1, 100, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L3)] = {{1, 100, 1, 100, 1}};
  rs.w[static_cast<size_t>(ReelDraw::L4)] = {{100, 1, 100, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L5)] = {{1, 100, 1, 100, 1}};
  return rs;
}
inline Reelset makeReelsetBad2() {
  Reelset rs;
  rs.id = "Bad2";
  // WW: no wilds on reel 1
  rs.w[static_cast<size_t>(ReelDraw::WW)] = {{0, 0, 0, 0, 0}};
  rs.w[static_cast<size_t>(ReelDraw::H1)] = {{1, 100, 1, 100, 1}};
  rs.w[static_cast<size_t>(ReelDraw::H2)] = {{100, 1, 100, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::H3)] = {{1, 100, 1, 100, 1}};
  rs.w[static_cast<size_t>(ReelDraw::L1)] = {{100, 1, 100, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L2)] = {{1, 100, 1, 100, 1}};
  rs.w[static_cast<size_t>(ReelDraw::L3)] = {{100, 1, 100, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L4)] = {{1, 100, 1, 100, 1}};
  rs.w[static_cast<size_t>(ReelDraw::L5)] = {{100, 1, 100, 1, 100}};
  return rs;
}

/**
 * Registered reelsets (shared across modes):
 *   Main1 / Main2 — base game (authored WD paste; H4 omitted)
 *   Respin1       — coin-respin open cells (empty until authored)
 *   Bonus1        — Cash-Fall scaffold (may stay procedural)
 */
inline const std::vector<Reelset>& REELSETS() {
  static const std::vector<Reelset> sets{
    makeReelsetMain1(),
    makeReelsetMain2(),
    makeReelsetBad1(),
    makeReelsetBad2(),
    makeEmptyReelset("Respin1"),
    makeEmptyReelset("Bonus1"),
  };
  return sets;
}

inline const Reelset& reelsetById(const std::string& id) {
  for (const auto& rs : REELSETS())
    if (rs.id == id) return rs;
  return REELSETS().front();
}

inline SymId reelDrawToSym(ReelDraw d) {
  switch (d) {
    case ReelDraw::H1: return SymId::H1;
    case ReelDraw::H2: return SymId::H2;
    case ReelDraw::H3: return SymId::H3;
    case ReelDraw::L1: return SymId::L1;
    case ReelDraw::L2: return SymId::L2;
    case ReelDraw::L3: return SymId::L3;
    case ReelDraw::L4: return SymId::L4;
    case ReelDraw::L5: return SymId::L5;
    case ReelDraw::WW: return SymId::W;
    case ReelDraw::CN: return SymId::CN;
    case ReelDraw::CL: return SymId::CL;
    case ReelDraw::RP: return SymId::RP;
    case ReelDraw::MU: return SymId::MU;
    case ReelDraw::HT: return SymId::HT;
    case ReelDraw::BL: return SymId::BL;
    default: return SymId::EM;
  }
}

inline const char* reelDrawName(ReelDraw d) {
  return symName(reelDrawToSym(d));
}

/**
 * Scaffold pay+wild fill pool (proto BASE_POOL ratios, features stripped).
 * NOT stored in REELSETS(). Used only when the active reelset column has no
 * positive normal weights (e.g. empty Respin1/Bonus1) so fills stay playable.
 */
inline SymId pickScaffoldNormal(Rng& rng) {
  static const std::vector<std::pair<ReelDraw, double>> items = {
    {ReelDraw::H1, 32.0},  // FIRE7
    {ReelDraw::H2, 63.0},  // BELL
    {ReelDraw::H3, 63.0},  // CHR
    {ReelDraw::L1, 95.0},  // A
    {ReelDraw::L2, 127.0}, // K
    {ReelDraw::L3, 127.0}, // Q
    {ReelDraw::L4, 158.0}, // J
    {ReelDraw::L5, 158.0}, // 10
    {ReelDraw::WW, 63.0},  // WILD
  };
  return reelDrawToSym(rng.pickWeighted(items));
}

/**
 * Weighted draw from one reel column.
 * normalsOnly + empty column → scaffold pay/wild pool (not EM).
 * Full draw + empty column → EM (no invented feature lands from strips).
 */
inline SymId pickFromReel(Rng& rng, const Reelset& rs, int col,
                          bool normalsOnly = false) {
  if (col < 0) col = 0;
  if (col >= COLS) col = COLS - 1;
  std::vector<std::pair<ReelDraw, double>> items;
  items.reserve(static_cast<size_t>(kReelDrawCount));
  for (int i = 0; i < kReelDrawCount; ++i) {
    const auto d = static_cast<ReelDraw>(i);
    if (normalsOnly) {
      // Base fill step: pays + wild only (CN/CL placed procedurally).
      if (!(d <= ReelDraw::L5 || d == ReelDraw::WW)) continue;
    }
    double w = rs.w[static_cast<size_t>(i)][static_cast<size_t>(col)];
    if (w > 0.0) items.emplace_back(d, w);
  }
  if (items.empty()) {
    if (normalsOnly) return pickScaffoldNormal(rng);
    return SymId::EM;
  }
  return reelDrawToSym(rng.pickWeighted(items));
}

/** Pay + wild draw for remaining-cell fill after collector/coins. */
inline SymId pickNormalFromReel(Rng& rng, const Reelset& rs, int col) {
  return pickFromReel(rng, rs, col, /*normalsOnly=*/true);
}

/**
 * Line pays as × total bet for oak 5 / 4 / 3 (matches proto PAY table shape).
 * Proto: FIRE7/BELL/CHR/A/K/Q/J/10 — mapped to H1..L5.
 * Placeholder values from the HTML — not a weight-table retune.
 */
inline double paytableTotalBet(SymId sym, int oak) {
  // Proto: runLen>=5 uses the 5oak row (board is only 5 wide, but clamp anyway).
  if (!isPaySym(sym) || oak < 3) return 0.0;
  auto row = [&](double a5, double a4, double a3) -> double {
    if (oak >= 5) return a5;
    if (oak == 4) return a4;
    return a3;
  };
  switch (sym) {
    case SymId::H1: return row(10.0, 5.0, 3.0); // FIRE7
    case SymId::H2: return row(8.0, 4.0, 2.0); // BELL
    case SymId::H3: return row(6.0, 3.0, 1.5); // CHR
    case SymId::L1: return row(2.0, 1.0, 0.4); // A
    case SymId::L2: return row(2.0, 1.0, 0.4); // K
    case SymId::L3: return row(2.0, 1.0, 0.4); // Q
    case SymId::L4: return row(1.2, 0.6, 0.3); // J
    case SymId::L5: return row(1.2, 0.6, 0.3); // 10
    default: return 0.0;
  }
}

/** Alias kept for harness / wild-descent naming familiarity. */
inline double paytableLineBet(SymId sym, int oak) {
  // Proto pays are already × total bet (not line-bet multiples).
  return paytableTotalBet(sym, oak);
}

/**
 * 30 fixed paylines — row index per reel (0=top). From proto LINES[].
 */
inline const std::vector<std::array<int, COLS>>& PAYLINES() {
  static const std::vector<std::array<int, COLS>> lines = {
    {{0,0,0,0,0}}, {{1,1,1,1,1}}, {{2,2,2,2,2}}, {{0,0,1,0,0}}, {{0,1,0,1,0}},
    {{0,1,1,1,0}}, {{0,1,2,1,0}}, {{1,0,0,0,1}}, {{1,0,1,0,1}}, {{1,1,0,1,1}},
    {{1,1,2,1,1}}, {{1,2,1,2,1}}, {{1,2,2,2,1}}, {{2,1,0,1,2}}, {{2,1,1,1,2}},
    {{2,1,2,1,2}}, {{2,2,1,2,2}}, {{0,0,0,0,1}}, {{0,0,0,1,0}}, {{0,0,0,1,1}},
    {{0,0,0,1,2}}, {{0,0,1,0,1}}, {{0,0,1,1,0}}, {{0,0,1,1,1}}, {{0,0,1,1,2}},
    {{0,0,1,2,1}}, {{0,0,1,2,2}}, {{0,1,0,0,0}}, {{0,1,0,0,1}}, {{0,1,0,1,1}},
  };
  return lines;
}

/** Every distinct landable token currently present on reelsets (weight > 0). */
inline std::vector<std::string> landableReelTokens() {
  std::vector<std::string> out;
  for (const auto& rs : REELSETS()) {
    for (int di = 0; di < kReelDrawCount; ++di) {
      for (int c = 0; c < COLS; ++c) {
        const double w = rs.w[static_cast<size_t>(di)][static_cast<size_t>(c)];
        if (!(w > 0.0) || !std::isfinite(w)) continue;
        const std::string tok = reelDrawName(static_cast<ReelDraw>(di));
        bool seen = false;
        for (const auto& t : out)
          if (t == tok) { seen = true; break; }
        if (!seen) out.push_back(tok);
      }
    }
  }
  return out;
}

/** Tokens on strips/weight tables that are outside the symbol list. */
inline std::vector<std::string> oddReelTokens() {
  std::vector<std::string> odd;
  for (const auto& tok : landableReelTokens()) {
    SymId id{};
    if (!parseSymName(tok, id) || !isStripToken(id))
      odd.push_back(tok);
  }
  return odd;
}

// =============================================================================
// 2. MAIN / RESPIN WEIGHT TABLES
// =============================================================================

inline const std::vector<int>& MULT_VALUES() {
  static const std::vector<int> v = {2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 8, 8, 10};
  return v;
}

/**
 * Authored base coin count weights for counts 0..6 (BASE_COIN_COUNT_W).
 * Not a reel weight table.
 */
inline std::array<double, 7> BASE_COIN_COUNT_W() {
  return {{610.0, 250.0, 100.0, 25.0, 15.0, 10.0, 6.0}};
}

/**
 * Authored coin cash table (×bet) — BASE_COIN_VALUE_W.
 * Shared by base, Coin Respin, and fs1 / BB1. Not a reel weight table.
 */
inline const std::vector<std::pair<double, double>>& BASE_COIN_VALUE_W() {
  static const std::vector<std::pair<double, double>> v = {
    {0.2, 175.0}, {0.5, 175.0}, {1.0, 75.0}, {2.0, 75.0}, {3.0, 20.0},
    {5.0, 20.0}, {8.0, 10.0}, {15.0, 10.0}, {25.0, 5.0}, {50.0, 5.0}, {75.0, 2.0}, {100.0, 1.0},
  };
  return v;
}

/** Alias — respin new-coin cash uses the same authored table as base. */
inline const std::vector<std::pair<double, double>>& RESPIN_COIN_VALUE_W() {
  return BASE_COIN_VALUE_W();
}

inline double pickRespinCoinCashValue(Rng& rng) {
  return rng.pickWeighted(RESPIN_COIN_VALUE_W());
}

/**
 * Pick coin land count in 0..6 from config weights.
 * Empty / all-zero → 0 (safe placeholder).
 */
inline int pickCoinCount(Rng& rng, const std::array<double, 7>& weights) {
  std::vector<double> w(weights.begin(), weights.end());
  const int idx = rng.weightedIndex(w);
  if (idx < 0) return 0;
  return idx; // index == count
}

/**
 * Pick Coin Respin new-coin count in 0..3 from config weights.
 * Empty / all-zero → 0.
 */
inline int pickRespinCoinCount(Rng& rng, const std::array<double, 4>& weights) {
  std::vector<double> w(weights.begin(), weights.end());
  const int idx = rng.weightedIndex(w);
  if (idx < 0) return 0;
  if (idx > 3) return 3;
  return idx; // index == count
}

// =============================================================================
// 3. FS1 / BB1 WEIGHT TABLES
// =============================================================================

/**
 * Authored fs1 coin cash table (×bet) — FS1_COIN_VALUE_W.
 * Used by fs1 / Cash-Fall / BB1 landed coins (not carried-in base values).
 */
inline const std::vector<std::pair<double, double>>& FS1_COIN_VALUE_W() {
  static const std::vector<std::pair<double, double>> v = {
    {0.2, 180.0}, {0.5, 180.0}, {1.0, 100.0}, {2.0, 100.0}, {3.0, 50.0},
    {5.0, 50.0}, {8.0, 50.0}, {15.0, 25.0}, {25.0, 10.0}, {50.0, 5.0}, {75.0, 2.0}, {100.0, 1.0},
  };
  return v;
}

/**
 * fs1 outcome labels (stats / switch). Not a weight table — specials use
 * per-symbol Bernoulli land-rate brackets (see Fs1SpecialLandRateBracket).
 */
enum class Fs1Roll {
  Coin = 0,
  Collector = 1,
  Replicator = 2,
  Heart = 3,
  Mult = 4,
  Blank = 5,
  COUNT = 6
};

using Fs1ScalarByReel = std::array<double, COLS>;
using Fs1CoinValueByReel =
    std::array<std::vector<std::pair<double, double>>, COLS>;
using Fs1MultByReel = std::array<std::vector<int>, COLS>;

inline int clampFs1Col(int col) {
  if (col < 0) return 0;
  if (col >= COLS) return COLS - 1;
  return col;
}

/** Legacy Coin-slot scalar (unused by coin-first); keep a fixed placeholder. */
inline Fs1ScalarByReel defaultFs1CoinLandWByReel() {
  Fs1ScalarByReel out{};
  out.fill(35.0);
  return out;
}

/**
 * Per-reel special-symbol land rate bracket (after coin-land miss).
 * Apply first bracket where featureCountOnReel < countLessThan (same shape as
 * coin-land brackets). Sequential order: Collector → Replicator → Heart → Mult;
 * first hit wins; none → Blank. Editable — do not invent final math.
 */
struct Fs1SpecialLandRateBracket {
  int countLessThan = 0;
  double rate = 0.0;
  bool operator==(const Fs1SpecialLandRateBracket& o) const {
    return countLessThan == o.countLessThan && rate == o.rate;
  }
  bool operator!=(const Fs1SpecialLandRateBracket& o) const { return !(*this == o); }
};

using Fs1SpecialLandRateTable = std::vector<Fs1SpecialLandRateBracket>;
using Fs1SpecialLandRateByReel = std::array<Fs1SpecialLandRateTable, COLS>;

/**
 * Placeholder sequential rates ≈ old fs1RollW{35,3,2,2,2,52.8} renormalized
 * without Coin, converted to conditional Bernoulli (Coll/Repl/Heart/Mult).
 * Same rate in every count bracket until the user rebalances.
 */
inline Fs1SpecialLandRateTable defaultFs1SpecialLandRates(double rate) {
  // Brackets: count <1, <2, <3, <4 (else uses last).
  return {{1, rate}, {2, rate}, {3, rate}, {4, rate}};
}

inline Fs1SpecialLandRateByReel defaultFs1SpecialLandRateWByReel(double rate) {
  Fs1SpecialLandRateByReel out{};
  const auto table = defaultFs1SpecialLandRates(rate);
  for (int c = 0; c < COLS; ++c) out[static_cast<size_t>(c)] = table;
  return out;
}

inline double fs1SpecialLandRate(const Fs1SpecialLandRateTable& table, int count) {
  if (count < 0) count = 0;
  for (const auto& b : table) {
    if (count < b.countLessThan) return b.rate;
  }
  if (!table.empty()) return table.back().rate;
  return 0.0;
}

// Sequential placeholders (≈ old non-coin marginals).
inline constexpr double kFs1PlaceholderCollectorRate = 0.0485;
inline constexpr double kFs1PlaceholderReplicatorRate = 0.0340;
inline constexpr double kFs1PlaceholderHeartRate = 0.0352;
inline constexpr double kFs1PlaceholderMultRate = 0.0365;

inline Fs1CoinValueByReel defaultFs1CoinValueWByReel() {
  Fs1CoinValueByReel out{};
  const auto table = FS1_COIN_VALUE_W();
  for (int c = 0; c < COLS; ++c) out[static_cast<size_t>(c)] = table;
  return out;
}

inline Fs1MultByReel defaultFs1MultValuesByReel() {
  Fs1MultByReel out{};
  const auto table = MULT_VALUES();
  for (int c = 0; c < COLS; ++c) out[static_cast<size_t>(c)] = table;
  return out;
}

/**
 * Per-reel fs1 coin-land Bernoulli rate table (coin-first loop).
 * Apply first bracket where coinsOnReel < coinsLessThan.
 * normal = that reel's spinsLeft <= 1; reduced = spinsLeft > 1.
 * Bracket edges: 1..H then H+1 (else, incl. full). Authored per-bracket normal/reduced rates (see defaultFs1CoinLandRatesForHeight).
 * Easily editable per reel.
 */
struct Fs1CoinLandRateBracket {
  int coinsLessThan = 0;
  double rateNormal = 0.37;   // spinsLeft <= 1
  double rateReduced = 0.34;  // spinsLeft > 1
  bool operator==(const Fs1CoinLandRateBracket& o) const {
    return coinsLessThan == o.coinsLessThan && rateNormal == o.rateNormal &&
           rateReduced == o.rateReduced;
  }
  bool operator!=(const Fs1CoinLandRateBracket& o) const { return !(*this == o); }
};

using Fs1CoinLandRateTable = std::vector<Fs1CoinLandRateBracket>;
using Fs1CoinLandRateByReel = std::array<Fs1CoinLandRateTable, COLS>;

inline Fs1CoinLandRateTable defaultFs1CoinLandRatesForHeight(int height) {
  if (height < 1) height = 1;
  Fs1CoinLandRateTable t;
  t.reserve(static_cast<size_t>(height + 1));
  for (int k = 1; k <= height; ++k)
    t.push_back(Fs1CoinLandRateBracket{k, 0.298, 0.28});
  // else bucket (coinsOnReel >= height, i.e. full tower)
  t.push_back(Fs1CoinLandRateBracket{height + 1, 0.298, 0.28});
  return t;
}

inline Fs1CoinLandRateByReel defaultFs1CoinLandRateWByReel() {
  Fs1CoinLandRateByReel out{};
  for (int c = 0; c < COLS; ++c)
    out[static_cast<size_t>(c)] = defaultFs1CoinLandRatesForHeight(TOWER_H[static_cast<size_t>(c)]);
  return out;
}

// =============================================================================
// 4. MODE PACK + CONFIG
// =============================================================================

struct ModeWeightPack {
  std::vector<std::pair<std::string, double>> reelsetW;
  /** Base collector-land chance. Main and Respin packs set this to 0.1. */
  double pCollector = 0.0;

  /** Set by weightPackForMode. Values match the tables that were on Config. */
  bool hasBaseWeights = false;
  bool hasRespinWeights = false;
  bool hasFs1Weights = false;
  std::array<double, 7> coinCountW{};
  std::vector<std::pair<double, double>> baseCoinValueW;
  std::vector<int> baseMultValues;
  std::array<double, 4> respinCoinCountW{};
  std::vector<std::pair<double, double>> respinCoinValueW;
  std::vector<int> respinMultValues;
  /** Per-reel fs1 tables (index = tower column 0..4). */
  Fs1ScalarByReel fs1CoinLandW{}; // legacy; coin-first uses rate tables
  /**
   * Per-reel coin-first Bernoulli rates keyed by coins-on-reel brackets
   * (normal = spinsLeft<=1, reduced = spinsLeft>1). Authored in defaultFs1CoinLandRatesForHeight.
   */
  Fs1CoinLandRateByReel fs1CoinLandRateW{};
  /** After coin miss: sequential Bernoulli specials (count-on-reel brackets). */
  Fs1SpecialLandRateByReel fs1CollectorLandRateW{};
  Fs1SpecialLandRateByReel fs1ReplicatorLandRateW{};
  Fs1SpecialLandRateByReel fs1HeartLandRateW{};
  Fs1SpecialLandRateByReel fs1MultLandRateW{};
  Fs1CoinValueByReel fs1CoinValueW{};
  Fs1MultByReel fs1MultValues{};
};

inline void fillModeCoinWeights(ModeWeightPack& p, SimMode mode) {
  const bool baseRound = mode == SimMode::Main || mode == SimMode::Respin;
  const bool fs1Mode = baseRound || mode == SimMode::CashFall || mode == SimMode::BB1;
  if (baseRound) {
    p.pCollector = 0.075;
    p.hasBaseWeights = true;
    p.coinCountW = BASE_COIN_COUNT_W();
    p.baseCoinValueW = BASE_COIN_VALUE_W();
    p.baseMultValues = MULT_VALUES();
    p.hasRespinWeights = true;
    p.respinCoinCountW = {{50.0, 10.0, 4.0, 1.0}};
    p.respinCoinValueW = BASE_COIN_VALUE_W();
    p.respinMultValues = MULT_VALUES();
  }
  if (fs1Mode) {
    p.hasFs1Weights = true;
    p.fs1CoinLandW = defaultFs1CoinLandWByReel();
    p.fs1CoinLandRateW = defaultFs1CoinLandRateWByReel();
    p.fs1CollectorLandRateW =
        defaultFs1SpecialLandRateWByReel(kFs1PlaceholderCollectorRate);
    p.fs1ReplicatorLandRateW =
        defaultFs1SpecialLandRateWByReel(kFs1PlaceholderReplicatorRate);
    p.fs1HeartLandRateW = defaultFs1SpecialLandRateWByReel(kFs1PlaceholderHeartRate);
    p.fs1MultLandRateW = defaultFs1SpecialLandRateWByReel(kFs1PlaceholderMultRate);
    p.fs1CoinValueW = defaultFs1CoinValueWByReel();
    p.fs1MultValues = defaultFs1MultValuesByReel();
  }
}

inline ModeWeightPack weightPackForMode(SimMode mode) {
  ModeWeightPack p;
  switch (mode) {
    case SimMode::Main:
      // Equal Main1/Main2 pick (wild-descent base pair both at 100).
      p.reelsetW = {{"Main1", 100.0}, {"Main2", 100.0},{"Bad1", 22.0}, {"Bad2", 22.0}};
      break;
    case SimMode::Respin:
    case SimMode::CashFall: // fs1 force/isolate — Bonus1 pack empty until authored
    case SimMode::BB1:      // BB1 buy → fs1; same empty pack until authored
    default:
      // Empty until respin / fs1 packs are authored. Do not invent weights.
      break;
  }
  fillModeCoinWeights(p, mode);
  return p;
}

inline const Reelset& pickReelset(Rng& rng, const ModeWeightPack& pack) {
  if (pack.reelsetW.empty()) return REELSETS().front();
  const std::string id = rng.pickWeighted(pack.reelsetW);
  return reelsetById(id);
}

struct Config {
  double bet = BET;
  double maxWinX = MAX_WIN_X;
  int heldBonusTrigger = HELD_BONUS_TRIGGER;
  int baseRespinStart = BASE_RESPIN_START;
  int bonusReelSpins = BONUS_REEL_SPINS; // fs1 per-reel spin start (design default 3)
  int maxMultHits = MAX_MULT_HITS;
  ModeWeightPack pack{};

  /**
   * Base board-gen knobs (procedural — NOT reel weight tables).
   * Coin cash uses baseCoinValueW (discrete weighted ×bet table).
   * Override in tests or when tuning. Do not edit REELSETS() for these.
   */
  std::array<double, 7> coinCountW = BASE_COIN_COUNT_W(); // weights for 0..6
  /** Base-gen coin cash odds. Overwritten from the mode pack by forMode. */
  std::vector<std::pair<double, double>> baseCoinValueW = BASE_COIN_VALUE_W();
  /** Base multiplier values. Starts as the previously shared MULT_VALUES(). */
  std::vector<int> baseMultValues = MULT_VALUES();
  
  std::array<double, 4> respinCoinCountW{{50.0, 10.0, 4.0, 1.0}}; // 0..3
  /** Respin new-coin cash odds. Same authored table as base. */
  std::vector<std::pair<double, double>> respinCoinValueW = BASE_COIN_VALUE_W();
  /** Respin multiplier values. Starts as the previously shared MULT_VALUES(). */
  std::vector<int> respinMultValues = MULT_VALUES();

  /**
   * BB1 buy-bonus cost × total bet (1 unit = 1× total bet).
   * Authored default: 75 units → stake = 75 × bet. Do not retune unless asked.
   */
  double bb1CostX = BB1_COST_X;

  /** Legacy per-reel Coin-slot weight (unused by coin-first). */
  Fs1ScalarByReel fs1CoinLandW = defaultFs1CoinLandWByReel();
  /**
   * Coin-first Bernoulli rates per reel, keyed by coins-on-that-reel brackets.
   * normal = spinsLeft<=1, reduced = spinsLeft>1. Defaults from defaultFs1CoinLandRateWByReel().
   * Overridden by fs1LowWinCoinLandRate while banked bonus win (×bet) is below
   * fs1LowWinThreshold — see featureLandRate(..., bankedWinX).
   */
  Fs1CoinLandRateByReel fs1CoinLandRateW = defaultFs1CoinLandRateWByReel();

  /**
   * After coin-land miss: sequential Bernoulli specials (Coll → Repl → Heart → Mult).
   * Per-reel brackets keyed by how many times that special has already landed
   * on that reel this bonus (round-long; never decrease). Placeholders ≈ old
   * shared roll-table marginals.
   */
  Fs1SpecialLandRateByReel fs1CollectorLandRateW =
      defaultFs1SpecialLandRateWByReel(kFs1PlaceholderCollectorRate);
  Fs1SpecialLandRateByReel fs1ReplicatorLandRateW =
      defaultFs1SpecialLandRateWByReel(kFs1PlaceholderReplicatorRate);
  Fs1SpecialLandRateByReel fs1HeartLandRateW =
      defaultFs1SpecialLandRateWByReel(kFs1PlaceholderHeartRate);
  Fs1SpecialLandRateByReel fs1MultLandRateW =
      defaultFs1SpecialLandRateWByReel(kFs1PlaceholderMultRate);

  /**
   * Low-win coin-land layer (fs1 / BB1 identical).
   * While banked collector/full-tower pays so far this bonus (× total bet) are
   * strictly below fs1LowWinThreshold, every reel step uses
   * fs1LowWinCoinLandRate instead of the per-reel bracket tables.
   * Once bankedWinX >= threshold, brackets apply as usual.
   * Editable; do not retune unless asked. Threshold <= 0 disables the layer.
   */
  double fs1LowWinThreshold = 7.5;
  double fs1LowWinCoinLandRate = 0.56;

  /** Per-reel fs1 coin cash odds (copies of FS1_COIN_VALUE_W). */
  Fs1CoinValueByReel fs1CoinValueW = defaultFs1CoinValueWByReel();
  /** Per-reel fs1 multiplier values (copies of MULT_VALUES). */
  Fs1MultByReel fs1MultValues = defaultFs1MultValuesByReel();

  /** True when BB1 cost has been explicitly set (> 0). */
  bool bb1CostIsSet() const { return bb1CostX > 0.0; }

  static Config defaults() { return forMode(SimMode::Main); }

  static Config forMode(SimMode mode) {
    Config c;
    c.pack = weightPackForMode(mode);
    applyModeWeightPack(c);
    return c;
  }

  static void applyModeWeightPack(Config& c);
};

inline void Config::applyModeWeightPack(Config& c) {
  const ModeWeightPack& p = c.pack;
  if (p.hasBaseWeights) {
    c.coinCountW = p.coinCountW;
    c.baseCoinValueW = p.baseCoinValueW;
    c.baseMultValues = p.baseMultValues;
  }
  if (p.hasRespinWeights) {
    c.respinCoinCountW = p.respinCoinCountW;
    c.respinCoinValueW = p.respinCoinValueW;
    c.respinMultValues = p.respinMultValues;
  }
  if (p.hasFs1Weights) {
    c.fs1CoinLandW = p.fs1CoinLandW;
    c.fs1CoinLandRateW = p.fs1CoinLandRateW;
    c.fs1CollectorLandRateW = p.fs1CollectorLandRateW;
    c.fs1ReplicatorLandRateW = p.fs1ReplicatorLandRateW;
    c.fs1HeartLandRateW = p.fs1HeartLandRateW;
    c.fs1MultLandRateW = p.fs1MultLandRateW;
    c.fs1CoinValueW = p.fs1CoinValueW;
    c.fs1MultValues = p.fs1MultValues;
  }
}

/**
 * Coin-land rate for tower column `col` given coins currently on that reel
 * and whether the reel is in the normal (spinsLeft <= 1) band.
 *
 * `bankedWinX` = sum of collector / full-tower pays already banked this bonus
 * (× total bet). When >= 0 and cfg.fs1LowWinThreshold > 0 and
 * bankedWinX < threshold, returns fs1LowWinCoinLandRate (overrides brackets).
 * Pass bankedWinX < 0 to query bracket rates only (tests / legacy callers).
 */
inline double featureLandRate(const Config& cfg, int col, int coinsOnReel,
                              bool normal, double bankedWinX = -1.0) {
  if (bankedWinX >= 0.0 && cfg.fs1LowWinThreshold > 0.0 &&
      bankedWinX < cfg.fs1LowWinThreshold) {
    return cfg.fs1LowWinCoinLandRate;
  }
  col = clampFs1Col(col);
  if (coinsOnReel < 0) coinsOnReel = 0;
  const auto& table = cfg.fs1CoinLandRateW[static_cast<size_t>(col)];
  for (const auto& b : table) {
    if (coinsOnReel < b.coinsLessThan)
      return normal ? b.rateNormal : b.rateReduced;
  }
  if (!table.empty()) {
    const auto& b = table.back();
    return normal ? b.rateNormal : b.rateReduced;
  }
  return 0.36;
}

inline double pickBaseCoinCashValue(Rng& rng, const Config& cfg) {
  return rng.pickWeighted(cfg.baseCoinValueW);
}

inline double pickRespinCoinCashValue(Rng& rng, const Config& cfg) {
  return rng.pickWeighted(cfg.respinCoinValueW);
}

inline double pickFs1CoinCashValue(Rng& rng, const Config& cfg, int col = 0) {
  col = clampFs1Col(col);
  const auto& table = cfg.fs1CoinValueW[static_cast<size_t>(col)];
  if (table.empty()) return rng.pickWeighted(FS1_COIN_VALUE_W());
  return rng.pickWeighted(table);
}

/** fs1 landed-coin cash for tower column `col` from that reel's cash table. */
inline double pickFs1CoinValue(Rng& rng, const Config& cfg, int col = 0) {
  col = clampFs1Col(col);
  return pickFs1CoinCashValue(rng, cfg, col);
}

/** Coin token (base board or Coin Respin): cash from the mode table. */
struct BaseCoinToken {
  double value = 0.0;
};

/** Base-board coin token: cash from baseCoinValueW. */
inline BaseCoinToken pickBaseCoinToken(Rng& rng, const Config& cfg) {
  BaseCoinToken t;
  t.value = pickBaseCoinCashValue(rng, cfg);
  return t;
}

/** Coin-Respin new-coin token: cash from respinCoinValueW. */
inline BaseCoinToken pickRespinCoinToken(Rng& rng, const Config& cfg) {
  BaseCoinToken t;
  t.value = pickRespinCoinCashValue(rng, cfg);
  return t;
}

inline int pickFs1MultValue(Rng& rng, const Config& cfg, int col = 0) {
  col = clampFs1Col(col);
  const auto& table = cfg.fs1MultValues[static_cast<size_t>(col)];
  if (table.empty()) return rng.pick(MULT_VALUES());
  return rng.pick(table);
}

} // namespace bambootower
