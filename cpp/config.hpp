#pragma once

#include "rng.hpp"
#include "types.hpp"

#include <array>
#include <cmath>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bambootower {

/** RTP math pack selected by CLI `-v` / `--variant` (proto stays on the default pack). */
enum class RtpVariant { VDefault, V94, V905 };

inline RtpVariant& activeRtpVariant() {
  static RtpVariant v = RtpVariant::VDefault;
  return v;
}

inline const char* rtpVariantTag(RtpVariant v = activeRtpVariant()) {
  switch (v) {
    case RtpVariant::V94: return "94";
    case RtpVariant::V905: return "90.5";
    case RtpVariant::VDefault:
    default: return "default";
  }
}

/** Accepts `94` and `90.5` (also `905`, `%` / `0.xx` aliases). `96` selects the existing default pack. */
inline bool setRtpVariant(std::string_view tag) {
  if (tag.empty() || tag == "default" || tag == "96" || tag == "96%" || tag == "0.96") {
    activeRtpVariant() = RtpVariant::VDefault;
    return true;
  }
  if (tag == "94" || tag == "94%" || tag == "0.94") {
    activeRtpVariant() = RtpVariant::V94;
    return true;
  }
  if (tag == "90.5" || tag == "905" || tag == "90.5%" || tag == "0.905") {
    activeRtpVariant() = RtpVariant::V905;
    return true;
  }
  return false;
}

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
 * Layout (wild-descent shape: shared reelsets, per-mode pack switch):
 *   1. Paytable + reelsets
 *   2. Shared shapes + lookup helpers
 *   3. Main
 *   4. Respin
 *   5. CashFall
 *   6. BB1
 *   7. BB3
 *   8. Mode pack + Config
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
  rs.w[static_cast<size_t>(ReelDraw::WW)] = {{0, 5, 5, 10, 10}};
  rs.w[static_cast<size_t>(ReelDraw::H1)] = {{10, 10, 1, 10, 100}};
  rs.w[static_cast<size_t>(ReelDraw::H2)] = {{20, 20, 10, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::H3)] = {{25, 25, 1, 10, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L1)] = {{50, 50, 25, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L2)] = {{50, 50, 1, 25, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L3)] = {{100, 100, 100, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L4)] = {{100, 100, 1, 100, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L5)] = {{100, 100, 100, 1, 100}};
  return rs;
}
inline Reelset makeReelsetMain2() {
  Reelset rs;
  rs.id = "Main2";
  // WW: no wilds on reel 1
  rs.w[static_cast<size_t>(ReelDraw::WW)] = {{0, 5, 5, 10, 10}};
  rs.w[static_cast<size_t>(ReelDraw::H1)] = {{15, 15, 10, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::H2)] = {{25, 25, 1, 10, 100}};
  rs.w[static_cast<size_t>(ReelDraw::H3)] = {{25, 25, 10, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L1)] = {{50, 50, 1, 25, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L2)] = {{50, 50, 25, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L3)] = {{100, 100, 1, 100, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L4)] = {{100, 100, 100, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L5)] = {{100, 100, 1, 100, 100}};
  return rs;
}
inline Reelset makeReelsetMainG1() {
  Reelset rs;
  rs.id = "MainG1";
  // WW: no wilds on reel 1
  rs.w[static_cast<size_t>(ReelDraw::WW)] = {{0, 1, 1, 1, 1}};
  rs.w[static_cast<size_t>(ReelDraw::H1)] = {{100, 100, 100, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::H2)] = {{100, 100, 1, 100, 100}};
  rs.w[static_cast<size_t>(ReelDraw::H3)] = {{100, 100, 100, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L1)] = {{50, 50, 1, 25, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L2)] = {{50, 50, 25, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L3)] = {{25, 25, 1, 10, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L4)] = {{20, 20, 10, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L5)] = {{10, 10, 1, 10, 100}};
  return rs;
}
inline Reelset makeReelsetMainG2() {
  Reelset rs;
  rs.id = "MainG2";
  // WW: no wilds on reel 1
  rs.w[static_cast<size_t>(ReelDraw::WW)] = {{0, 1, 1, 1, 1}};
  rs.w[static_cast<size_t>(ReelDraw::H1)] = {{100, 100, 1, 100, 100}};
  rs.w[static_cast<size_t>(ReelDraw::H2)] = {{100, 100, 100, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::H3)] = {{100, 100, 1, 100, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L1)] = {{50, 50, 25, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L2)] = {{50, 50, 1, 25, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L3)] = {{25, 25, 10, 1, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L4)] = {{20, 20, 1, 10, 100}};
  rs.w[static_cast<size_t>(ReelDraw::L5)] = {{20, 20, 10, 1, 100}};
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
inline const std::vector<Reelset>& REELSETS() {
  static const std::vector<Reelset> sets{
    makeReelsetMain1(),
    makeReelsetMain2(),
    makeReelsetMainG1(),
    makeReelsetMainG2(),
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
    case SymId::H2: return row(6.0, 4.0, 2.0); // BELL
    case SymId::H3: return row(4.0, 2.0, 1.2); // CHR
    case SymId::L1: return row(1.2, 0.6, 0.3); // A
    case SymId::L2: return row(1.2, 0.6, 0.3); // K
    case SymId::L3: return row(1.2, 0.6, 0.3); // Q
    case SymId::L4: return row(0.8, 0.4, 0.2); // J
    case SymId::L5: return row(0.8, 0.4, 0.2); // 10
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
// 2. SHARED SHAPES + LOOKUP HELPERS
// =============================================================================
// Types, bracket lookups, and "copy this row onto every tower reel".
// Mode sections below own the live numbers. Do not retune unless asked.

inline const std::vector<int>& MULT_VALUES() {
  static const std::vector<int> v = {2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 8, 8, 10};
  return v;
}
inline const std::vector<int>& MULT_VALUES_FS3() {
  static const std::vector<int> v = {2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 8, 8, 10};
  return v;
}

/**
 * Authored coin cash table (×bet) — BASE_COIN_VALUE_W.
 * Main / Respin base-board coin cash. Coin Respin new coins use
 * BASE_RESPIN_COIN_VALUE_W. Not a reel weight table.
 */
inline const std::vector<std::pair<double, double>>& BASE_COIN_VALUE_W() {
  static const std::vector<std::pair<double, double>> v = {
    {0.2, 55.0}, {0.5, 210.0}, {1.0, 800.0}, {2.0, 800.0}, {3.0, 800.0},
    {5.0, 200.0}, {8.0, 67.0}, {15.0, 67.0}, {25.0, 40.0}, {50.0, 10.0}, {75.0, 5.0}, {100.0, 1.0}, {200.0, 1.0}, {300.0, 1.0}, {400.0, 1.0}, {500.0, 1.0},
  };
  return v;
}

/**
 * Authored fs1 coin cash table (×bet) — FS1_COIN_VALUE_W.
 * Used by fs1 / Cash-Fall / BB1 / BB3 landed coins (not carried-in base values).
 */
inline const std::vector<std::pair<double, double>>& FS1_COIN_VALUE_W() {
  static const std::vector<std::pair<double, double>> v = {
    {0.2, 55.0}, {0.5, 210.0}, {1.0, 800.0}, {2.0, 800.0}, {3.0, 800.0},
    {5.0, 200.0}, {8.0, 67.0}, {15.0, 67.0}, {25.0, 40.0}, {50.0, 10.0}, {75.0, 1.0}, {100.0, 1.0}, {200.0, 1.0}, {300.0, 1.0}, {400.0, 1.0}, {500.0, 1.0},
  };
  return v;
}
inline const std::vector<std::pair<double, double>>& FS3_COIN_VALUE_W() {
  static const std::vector<std::pair<double, double>> v = {
    {0.2, 44.0}, {0.5, 50.0}, {1.0, 200.0}, {2.0, 200.0}, {3.0, 200.0},
    {5.0, 200.0}, {8.0, 200.0}, {15.0, 162.0}, {25.0, 40.0}, {50.0, 20.0}, {75.0, 15.0}, {100.0, 5.0}, {200.0, 3.0}, {300.0, 2.0}, {400.0, 1.0}, {500.0, 1.0},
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
 * Per-reel fs1 coin-land Bernoulli rate table (coin-first loop).
 * Apply first bracket where coinsOnReel < coinsLessThan.
 * normal = that reel's spinsLeft <= 1; reduced = spinsLeft > 1.
 * Bracket edges: 1..H then H+1 (else, incl. full).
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

inline int clampFs1Col(int col) {
  if (col < 0) return 0;
  if (col >= COLS) return COLS - 1;
  return col;
}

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

inline Fs1SpecialLandRateTable defaultFs3SpecialLandRates(double rate) {
  // Brackets: count <1, <2, <3, <4 (else uses last).
  return {{1, rate}, {2, rate}, {3, rate}, {4, rate}};
}

inline Fs1SpecialLandRateByReel defaultFs3SpecialLandRateWByReel(double rate) {
  Fs1SpecialLandRateByReel out{};
  const auto table = defaultFs3SpecialLandRates(rate);
  for (int c = 0; c < COLS; ++c) out[static_cast<size_t>(c)] = table;
  return out;
}

/** Legacy Coin-slot scalar (unused by coin-first); keep a fixed placeholder. */
inline Fs1ScalarByReel defaultFs1CoinLandWByReel() {
  Fs1ScalarByReel out{};
  out.fill(35.0);
  return out;
}

/**
 * Placeholder sequential rates ≈ old fs1RollW{35,3,2,2,2,52.8} renormalized
 * without Coin, converted to conditional Bernoulli (Coll/Repl/Heart/Mult).
 * Same rate in every count bracket until the user rebalances.
 */
inline constexpr double kFs1PlaceholderCollectorRate = 0.0485;
inline constexpr double kFs1PlaceholderReplicatorRate = 0.0340;
inline constexpr double kFs1PlaceholderHeartRate = 0.0352;
inline constexpr double kFs1PlaceholderMultRate = 0.0365;

inline constexpr double kFs3PlaceholderCollectorRate = 0.05;
inline constexpr double kFs3PlaceholderReplicatorRate = 0.05;
inline constexpr double kFs3PlaceholderHeartRate = 0.05;
inline constexpr double kFs3PlaceholderMultRate = 0.05;

inline Fs1CoinLandRateTable defaultFs1CoinLandRatesForHeight(int height) {
  if (height < 1) height = 1;
  Fs1CoinLandRateTable t;
  t.reserve(static_cast<size_t>(height + 1));
  for (int k = 1; k <= height; ++k)
    t.push_back(Fs1CoinLandRateBracket{k, 0.286, 0.275});
  // else bucket (coinsOnReel >= height, i.e. full tower)
  t.push_back(Fs1CoinLandRateBracket{height + 1, 0.286, 0.275});
  return t;
}

inline Fs1CoinLandRateByReel defaultFs1CoinLandRateWByReel() {
  Fs1CoinLandRateByReel out{};
  for (int c = 0; c < COLS; ++c)
    out[static_cast<size_t>(c)] = defaultFs1CoinLandRatesForHeight(TOWER_H[static_cast<size_t>(c)]);
  return out;
}

inline Fs1CoinLandRateTable defaultFs3CoinLandRatesForHeight(int height) {
  if (height < 1) height = 1;
  Fs1CoinLandRateTable t;
  t.reserve(static_cast<size_t>(height + 1));
  for (int k = 1; k <= height; ++k)
    t.push_back(Fs1CoinLandRateBracket{k, 0.395, 0.35});
  // else bucket (coinsOnReel >= height, i.e. full tower)
  t.push_back(Fs1CoinLandRateBracket{height + 1, 0.395, 0.35});
  return t;
}

inline Fs1CoinLandRateByReel defaultFs3CoinLandRateWByReel() {
  Fs1CoinLandRateByReel out{};
  for (int c = 0; c < COLS; ++c)
    out[static_cast<size_t>(c)] = defaultFs3CoinLandRatesForHeight(TOWER_H[static_cast<size_t>(c)]);
  return out;
}

inline Fs1CoinValueByReel defaultFs1CoinValueWByReel() {
  Fs1CoinValueByReel out{};
  const auto table = FS1_COIN_VALUE_W();
  for (int c = 0; c < COLS; ++c) out[static_cast<size_t>(c)] = table;
  return out;
}

inline Fs1CoinValueByReel defaultFs3CoinValueWByReel() {
  Fs1CoinValueByReel out{};
  const auto table = FS3_COIN_VALUE_W();
  for (int c = 0; c < COLS; ++c) out[static_cast<size_t>(c)] = table;
  return out;
}

inline Fs1MultByReel defaultFs1MultValuesByReel() {
  Fs1MultByReel out{};
  const auto table = MULT_VALUES();
  for (int c = 0; c < COLS; ++c) out[static_cast<size_t>(c)] = table;
  return out;
}

inline Fs1MultByReel defaultFs3MultValuesByReel() {
  Fs1MultByReel out{};
  const auto table = MULT_VALUES_FS3();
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
// 3. MAIN
// =============================================================================
// Paid Main round: reelset pick, collector chance, base / Coin Respin / fs1.

inline constexpr double MAIN_P_COLLECTOR = 0.036;

inline std::vector<std::pair<std::string, double>> MAIN_REELSET_W() {
  return {
    {"Main1", 10000.0}, {"Main2", 10000.0},
  {"Bad1", 3000.0}, {"Bad2", 3000.0},
  {"MainG1", 638.0}, {"MainG2", 638.0}
};
}

/**
 * Authored base coin count weights for counts 0..6 (BASE_COIN_COUNT_W).
 * Not a reel weight table.
 */
inline std::array<double, 7> BASE_COIN_COUNT_W() {
  return {{61000.0, 25000.0, 10000.0, 2500.0, 1500.0, 1000.0, 300.0}};
}

inline std::array<double, 4> MAIN_RESPIN_COIN_COUNT_W() {
  return {{829.0, 1000.0, 500.0, 1.0}};
}

/** Main Coin Respin new-coin cash table (×bet) — BASE_RESPIN_COIN_VALUE_W.
 *  Used only for coins added during a base Coin Respin. Base-board coins use
 *  BASE_COIN_VALUE_W. */
inline const std::vector<std::pair<double, double>>& BASE_RESPIN_COIN_VALUE_W() {
  static const std::vector<std::pair<double, double>> v = {
    {0.2, 800.0}, {0.5, 800.0}, {1.0, 800.0}, {2.0, 800.0}, {3.0, 800.0},
    {5.0, 200.0}, {8.0, 67.0}, {15.0, 67.0}, {25.0, 40.0}, {50.0, 10.0}, {75.0, 5.0}, {100.0, 1.0}, {200.0, 1.0}, {300.0, 1.0}, {400.0, 1.0}, {500.0, 1.0},
  };
  return v;
}

inline Fs1ScalarByReel MAIN_FS1_COIN_LAND_W() { return defaultFs1CoinLandWByReel(); }
inline Fs1CoinLandRateByReel MAIN_FS1_COIN_LAND_RATE_W() {
  return defaultFs1CoinLandRateWByReel();
}
inline Fs1SpecialLandRateByReel MAIN_FS1_COLLECTOR_LAND_RATE_W() {
  return defaultFs1SpecialLandRateWByReel(kFs1PlaceholderCollectorRate);
}
inline Fs1SpecialLandRateByReel MAIN_FS1_REPLICATOR_LAND_RATE_W() {
  return defaultFs1SpecialLandRateWByReel(kFs1PlaceholderReplicatorRate);
}
inline Fs1SpecialLandRateByReel MAIN_FS1_HEART_LAND_RATE_W() {
  return defaultFs1SpecialLandRateWByReel(kFs1PlaceholderHeartRate);
}
inline Fs1SpecialLandRateByReel MAIN_FS1_MULT_LAND_RATE_W() {
  return defaultFs1SpecialLandRateWByReel(kFs1PlaceholderMultRate);
}
inline Fs1CoinValueByReel MAIN_FS1_COIN_VALUE_W() { return defaultFs1CoinValueWByReel(); }
inline Fs1MultByReel MAIN_FS1_MULT_VALUES() { return defaultFs1MultValuesByReel(); }

// =============================================================================
// ANTE
// =============================================================================
// Paid Ante round. Plays like Main. Cost 1.5×.
// Tables below are exact copies of the current Main values, stored separately
// so a later rebalance can diverge. Do not retune unless asked.

inline constexpr double ANTE_P_COLLECTOR = 0.036;

inline std::vector<std::pair<std::string, double>> ANTE_REELSET_W() {
  return {
    {"Main1", 10000.0}, {"Main2", 10000.0},
  {"Bad1", 3000.0}, {"Bad2", 3000.0},
  {"MainG1", 638.0}, {"MainG2", 638.0}
};
}

/** Ante copy of BASE_COIN_COUNT_W — counts 0..6. */
inline std::array<double, 7> ANTE_COIN_COUNT_W() {
  return {{45500.0, 25000.0, 10000.0, 2500.0, 1500.0, 1000.0, 750.0}};
}

/** Ante copy of BASE_COIN_VALUE_W — Ante base-board coin cash. */
inline const std::vector<std::pair<double, double>>& ANTE_COIN_VALUE_W() {
  static const std::vector<std::pair<double, double>> v = {
    {0.2, 55.0}, {0.5, 210.0}, {1.0, 800.0}, {2.0, 800.0}, {3.0, 800.0},
    {5.0, 200.0}, {8.0, 67.0}, {15.0, 67.0}, {25.0, 40.0}, {50.0, 10.0}, {75.0, 5.0}, {100.0, 1.0}, {200.0, 1.0}, {300.0, 1.0}, {400.0, 1.0}, {500.0, 1.0},
  };
  return v;
}

/** Ante copy of MAIN_RESPIN_COIN_COUNT_W — new coins per respin step 0..3. */
inline std::array<double, 4> ANTE_RESPIN_COIN_COUNT_W() {
  return {{8265.0, 10000.0, 5000.0, 10.0}};
}

/** Ante Coin Respin new-coin cash table (×bet) — ANTE_RESPIN_COIN_VALUE_W.
 *  Used only for coins added during an Ante base Coin Respin. Ante base-board
 *  coins use ANTE_COIN_VALUE_W. */
inline const std::vector<std::pair<double, double>>& ANTE_RESPIN_COIN_VALUE_W() {
  static const std::vector<std::pair<double, double>> v = {
    {0.2, 730.0}, {0.5, 730.0}, {1.0, 800.0}, {2.0, 800.0}, {3.0, 800.0},
    {5.0, 200.0}, {8.0, 67.0}, {15.0, 67.0}, {25.0, 40.0}, {50.0, 10.0}, {75.0, 5.0}, {100.0, 1.0}, {200.0, 1.0}, {300.0, 1.0}, {400.0, 1.0}, {500.0, 1.0},
  };
  return v;
}

inline Fs1ScalarByReel ANTE_FS1_COIN_LAND_W() { return defaultFs1CoinLandWByReel(); }
inline Fs1CoinLandRateByReel ANTE_FS1_COIN_LAND_RATE_W() {
  return defaultFs1CoinLandRateWByReel();
}
inline Fs1SpecialLandRateByReel ANTE_FS1_COLLECTOR_LAND_RATE_W() {
  return defaultFs1SpecialLandRateWByReel(kFs1PlaceholderCollectorRate);
}
inline Fs1SpecialLandRateByReel ANTE_FS1_REPLICATOR_LAND_RATE_W() {
  return defaultFs1SpecialLandRateWByReel(kFs1PlaceholderReplicatorRate);
}
inline Fs1SpecialLandRateByReel ANTE_FS1_HEART_LAND_RATE_W() {
  return defaultFs1SpecialLandRateWByReel(kFs1PlaceholderHeartRate);
}
inline Fs1SpecialLandRateByReel ANTE_FS1_MULT_LAND_RATE_W() {
  return defaultFs1SpecialLandRateWByReel(kFs1PlaceholderMultRate);
}
inline Fs1CoinValueByReel ANTE_FS1_COIN_VALUE_W() { return defaultFs1CoinValueWByReel(); }
inline Fs1MultByReel ANTE_FS1_MULT_VALUES() { return defaultFs1MultValuesByReel(); }

// =============================================================================
// 4. RESPIN
// =============================================================================
// Isolated Coin Respin still plays a base round. Own copies of the Main tables
// so this mode can diverge later. 

inline constexpr double RESPIN_P_COLLECTOR = 0.036;

inline std::array<double, 7> RESPIN_BASE_COIN_COUNT_W() {
  return {{61000.0, 25000.0, 10000.0, 2500.0, 1500.0, 1000.0, 300.0}};
}

inline std::array<double, 4> RESPIN_COIN_COUNT_W() {
  return {{829.0, 1000.0, 500.0, 400.0}};
}

/** Alias — respin new-coin cash uses the same authored table as base. */
inline const std::vector<std::pair<double, double>>& RESPIN_COIN_VALUE_W() {
  return BASE_COIN_VALUE_W();
}

inline Fs1ScalarByReel RESPIN_FS1_COIN_LAND_W() { return defaultFs1CoinLandWByReel(); }
inline Fs1CoinLandRateByReel RESPIN_FS1_COIN_LAND_RATE_W() {
  return defaultFs1CoinLandRateWByReel();
}
inline Fs1SpecialLandRateByReel RESPIN_FS1_COLLECTOR_LAND_RATE_W() {
  return defaultFs1SpecialLandRateWByReel(kFs1PlaceholderCollectorRate);
}
inline Fs1SpecialLandRateByReel RESPIN_FS1_REPLICATOR_LAND_RATE_W() {
  return defaultFs1SpecialLandRateWByReel(kFs1PlaceholderReplicatorRate);
}
inline Fs1SpecialLandRateByReel RESPIN_FS1_HEART_LAND_RATE_W() {
  return defaultFs1SpecialLandRateWByReel(kFs1PlaceholderHeartRate);
}
inline Fs1SpecialLandRateByReel RESPIN_FS1_MULT_LAND_RATE_W() {
  return defaultFs1SpecialLandRateWByReel(kFs1PlaceholderMultRate);
}
inline Fs1CoinValueByReel RESPIN_FS1_COIN_VALUE_W() { return defaultFs1CoinValueWByReel(); }
inline Fs1MultByReel RESPIN_FS1_MULT_VALUES() { return defaultFs1MultValuesByReel(); }

// =============================================================================
// 5. CASHFALL
// =============================================================================
// Isolated / forced fs1. No base board. Own copies of the current fs1 tables.

inline Fs1ScalarByReel CASHFALL_FS1_COIN_LAND_W() { return defaultFs1CoinLandWByReel(); }
inline Fs1CoinLandRateByReel CASHFALL_FS1_COIN_LAND_RATE_W() {
  return defaultFs1CoinLandRateWByReel();
}
inline Fs1SpecialLandRateByReel CASHFALL_FS1_COLLECTOR_LAND_RATE_W() {
  return defaultFs1SpecialLandRateWByReel(kFs1PlaceholderCollectorRate);
}
inline Fs1SpecialLandRateByReel CASHFALL_FS1_REPLICATOR_LAND_RATE_W() {
  return defaultFs1SpecialLandRateWByReel(kFs1PlaceholderReplicatorRate);
}
inline Fs1SpecialLandRateByReel CASHFALL_FS1_HEART_LAND_RATE_W() {
  return defaultFs1SpecialLandRateWByReel(kFs1PlaceholderHeartRate);
}
inline Fs1SpecialLandRateByReel CASHFALL_FS1_MULT_LAND_RATE_W() {
  return defaultFs1SpecialLandRateWByReel(kFs1PlaceholderMultRate);
}
inline Fs1CoinValueByReel CASHFALL_FS1_COIN_VALUE_W() { return defaultFs1CoinValueWByReel(); }
inline Fs1MultByReel CASHFALL_FS1_MULT_VALUES() { return defaultFs1MultValuesByReel(); }

// =============================================================================
// 6. BB1
// =============================================================================
// Bonus buy → fs1, 6-coin carry, no base board. Cost 75×. Own fs1 tables.

inline Fs1ScalarByReel BB1_FS1_COIN_LAND_W() { return defaultFs1CoinLandWByReel(); }
inline Fs1CoinLandRateByReel BB1_FS1_COIN_LAND_RATE_W() {
  return defaultFs1CoinLandRateWByReel();
}
inline Fs1SpecialLandRateByReel BB1_FS1_COLLECTOR_LAND_RATE_W() {
  return defaultFs1SpecialLandRateWByReel(kFs1PlaceholderCollectorRate);
}
inline Fs1SpecialLandRateByReel BB1_FS1_REPLICATOR_LAND_RATE_W() {
  return defaultFs1SpecialLandRateWByReel(kFs1PlaceholderReplicatorRate);
}
inline Fs1SpecialLandRateByReel BB1_FS1_HEART_LAND_RATE_W() {
  return defaultFs1SpecialLandRateWByReel(kFs1PlaceholderHeartRate);
}
inline Fs1SpecialLandRateByReel BB1_FS1_MULT_LAND_RATE_W() {
  return defaultFs1SpecialLandRateWByReel(kFs1PlaceholderMultRate);
}
inline Fs1CoinValueByReel BB1_FS1_COIN_VALUE_W() { return defaultFs1CoinValueWByReel(); }
inline Fs1MultByReel BB1_FS1_MULT_VALUES() { return defaultFs1MultValuesByReel(); }

// =============================================================================
// 7. BB3
// =============================================================================
// Bonus buy → fs1, 6-coin carry, no base board. Cost 300×.
// Tables are the BB3 / fs3 tables, stored separately from BB1. Do not retune unless asked.

inline Fs1ScalarByReel BB3_FS1_COIN_LAND_W() { return defaultFs1CoinLandWByReel(); }
inline Fs1CoinLandRateByReel BB3_FS1_COIN_LAND_RATE_W() {
  return defaultFs3CoinLandRateWByReel();
}
inline Fs1SpecialLandRateByReel BB3_FS1_COLLECTOR_LAND_RATE_W() {
  return defaultFs3SpecialLandRateWByReel(kFs3PlaceholderCollectorRate);
}
inline Fs1SpecialLandRateByReel BB3_FS1_REPLICATOR_LAND_RATE_W() {
  return defaultFs3SpecialLandRateWByReel(kFs3PlaceholderReplicatorRate);
}
inline Fs1SpecialLandRateByReel BB3_FS1_HEART_LAND_RATE_W() {
  return defaultFs3SpecialLandRateWByReel(kFs3PlaceholderHeartRate);
}
inline Fs1SpecialLandRateByReel BB3_FS1_MULT_LAND_RATE_W() {
  return defaultFs3SpecialLandRateWByReel(kFs3PlaceholderMultRate);
}
inline Fs1CoinValueByReel BB3_FS1_COIN_VALUE_W() { return defaultFs3CoinValueWByReel(); }
inline Fs1MultByReel BB3_FS1_MULT_VALUES() { return defaultFs3MultValuesByReel(); }

// =============================================================================
// 8. MODE PACK + CONFIG
// =============================================================================
// Wild-descent layout: weightPackForMode switch, one case per bet option.
// Config::forMode copies the pack onto Config. Play reads Config fields.

/**
 * Max win cap × total bet. A paid round's return is clamped to this value.
 * Authored default: 10,000×. Config::maxWinX and the proto read this.
 * Do not retune unless asked.
 */
constexpr double MAX_WIN_X = 10000.0;

struct ModeWeightPack {
  std::vector<std::pair<std::string, double>> reelsetW;
  /** Base collector-land chance. Main, Ante, and Respin packs set this to 0.036. */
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
  Fs1CoinLandRateByReel fs1CoinLandRateW{};
  /** After coin miss: sequential Bernoulli specials (count-on-reel brackets). */
  Fs1SpecialLandRateByReel fs1CollectorLandRateW{};
  Fs1SpecialLandRateByReel fs1ReplicatorLandRateW{};
  Fs1SpecialLandRateByReel fs1HeartLandRateW{};
  Fs1SpecialLandRateByReel fs1MultLandRateW{};
  Fs1CoinValueByReel fs1CoinValueW{};
  Fs1MultByReel fs1MultValues{};
};

inline ModeWeightPack weightPackForModeDefault(SimMode mode) {
  ModeWeightPack p;
  switch (mode) {
    case SimMode::Main:
      p.reelsetW = MAIN_REELSET_W();
      p.pCollector = MAIN_P_COLLECTOR;
      p.hasBaseWeights = true;
      p.coinCountW = BASE_COIN_COUNT_W();
      p.baseCoinValueW = BASE_COIN_VALUE_W();
      p.baseMultValues = MULT_VALUES();
      p.hasRespinWeights = true;
      p.respinCoinCountW = MAIN_RESPIN_COIN_COUNT_W();
      p.respinCoinValueW = BASE_RESPIN_COIN_VALUE_W();
      p.respinMultValues = MULT_VALUES();
      p.hasFs1Weights = true;
      p.fs1CoinLandW = MAIN_FS1_COIN_LAND_W();
      p.fs1CoinLandRateW = MAIN_FS1_COIN_LAND_RATE_W();
      p.fs1CollectorLandRateW = MAIN_FS1_COLLECTOR_LAND_RATE_W();
      p.fs1ReplicatorLandRateW = MAIN_FS1_REPLICATOR_LAND_RATE_W();
      p.fs1HeartLandRateW = MAIN_FS1_HEART_LAND_RATE_W();
      p.fs1MultLandRateW = MAIN_FS1_MULT_LAND_RATE_W();
      p.fs1CoinValueW = MAIN_FS1_COIN_VALUE_W();
      p.fs1MultValues = MAIN_FS1_MULT_VALUES();
      break;
    case SimMode::Respin:
      // Empty reelsetW until respin packs are authored. Do not invent weights.
      p.pCollector = RESPIN_P_COLLECTOR;
      p.hasBaseWeights = true;
      p.coinCountW = RESPIN_BASE_COIN_COUNT_W();
      p.baseCoinValueW = BASE_COIN_VALUE_W();
      p.baseMultValues = MULT_VALUES();
      p.hasRespinWeights = true;
      p.respinCoinCountW = RESPIN_COIN_COUNT_W();
      p.respinCoinValueW = RESPIN_COIN_VALUE_W();
      p.respinMultValues = MULT_VALUES();
      p.hasFs1Weights = true;
      p.fs1CoinLandW = RESPIN_FS1_COIN_LAND_W();
      p.fs1CoinLandRateW = RESPIN_FS1_COIN_LAND_RATE_W();
      p.fs1CollectorLandRateW = RESPIN_FS1_COLLECTOR_LAND_RATE_W();
      p.fs1ReplicatorLandRateW = RESPIN_FS1_REPLICATOR_LAND_RATE_W();
      p.fs1HeartLandRateW = RESPIN_FS1_HEART_LAND_RATE_W();
      p.fs1MultLandRateW = RESPIN_FS1_MULT_LAND_RATE_W();
      p.fs1CoinValueW = RESPIN_FS1_COIN_VALUE_W();
      p.fs1MultValues = RESPIN_FS1_MULT_VALUES();
      break;
    case SimMode::CashFall:
      p.hasFs1Weights = true;
      p.fs1CoinLandW = CASHFALL_FS1_COIN_LAND_W();
      p.fs1CoinLandRateW = CASHFALL_FS1_COIN_LAND_RATE_W();
      p.fs1CollectorLandRateW = CASHFALL_FS1_COLLECTOR_LAND_RATE_W();
      p.fs1ReplicatorLandRateW = CASHFALL_FS1_REPLICATOR_LAND_RATE_W();
      p.fs1HeartLandRateW = CASHFALL_FS1_HEART_LAND_RATE_W();
      p.fs1MultLandRateW = CASHFALL_FS1_MULT_LAND_RATE_W();
      p.fs1CoinValueW = CASHFALL_FS1_COIN_VALUE_W();
      p.fs1MultValues = CASHFALL_FS1_MULT_VALUES();
      break;
    case SimMode::BB1:
      p.hasFs1Weights = true;
      p.fs1CoinLandW = BB1_FS1_COIN_LAND_W();
      p.fs1CoinLandRateW = BB1_FS1_COIN_LAND_RATE_W();
      p.fs1CollectorLandRateW = BB1_FS1_COLLECTOR_LAND_RATE_W();
      p.fs1ReplicatorLandRateW = BB1_FS1_REPLICATOR_LAND_RATE_W();
      p.fs1HeartLandRateW = BB1_FS1_HEART_LAND_RATE_W();
      p.fs1MultLandRateW = BB1_FS1_MULT_LAND_RATE_W();
      p.fs1CoinValueW = BB1_FS1_COIN_VALUE_W();
      p.fs1MultValues = BB1_FS1_MULT_VALUES();
      break;
    case SimMode::Ante:
      // Separate Ante tables: exact copies of the current Main values.
      p.reelsetW = ANTE_REELSET_W();
      p.pCollector = ANTE_P_COLLECTOR;
      p.hasBaseWeights = true;
      p.coinCountW = ANTE_COIN_COUNT_W();
      p.baseCoinValueW = ANTE_COIN_VALUE_W();
      p.baseMultValues = MULT_VALUES();
      p.hasRespinWeights = true;
      p.respinCoinCountW = ANTE_RESPIN_COIN_COUNT_W();
      p.respinCoinValueW = ANTE_RESPIN_COIN_VALUE_W();
      p.respinMultValues = MULT_VALUES();
      p.hasFs1Weights = true;
      p.fs1CoinLandW = ANTE_FS1_COIN_LAND_W();
      p.fs1CoinLandRateW = ANTE_FS1_COIN_LAND_RATE_W();
      p.fs1CollectorLandRateW = ANTE_FS1_COLLECTOR_LAND_RATE_W();
      p.fs1ReplicatorLandRateW = ANTE_FS1_REPLICATOR_LAND_RATE_W();
      p.fs1HeartLandRateW = ANTE_FS1_HEART_LAND_RATE_W();
      p.fs1MultLandRateW = ANTE_FS1_MULT_LAND_RATE_W();
      p.fs1CoinValueW = ANTE_FS1_COIN_VALUE_W();
      p.fs1MultValues = ANTE_FS1_MULT_VALUES();
      break;
    case SimMode::BB3:
      // Separate BB3 tables: the current BB3 / fs3 values.
      p.hasFs1Weights = true;
      p.fs1CoinLandW = BB3_FS1_COIN_LAND_W();
      p.fs1CoinLandRateW = BB3_FS1_COIN_LAND_RATE_W();
      p.fs1CollectorLandRateW = BB3_FS1_COLLECTOR_LAND_RATE_W();
      p.fs1ReplicatorLandRateW = BB3_FS1_REPLICATOR_LAND_RATE_W();
      p.fs1HeartLandRateW = BB3_FS1_HEART_LAND_RATE_W();
      p.fs1MultLandRateW = BB3_FS1_MULT_LAND_RATE_W();
      p.fs1CoinValueW = BB3_FS1_COIN_VALUE_W();
      p.fs1MultValues = BB3_FS1_MULT_VALUES();
      break;
    default:
      break;
  }
  return p;
}

// 94% / 90.5% ModeWeightPack clones (proto sync reads only config.hpp).
#include "config_94.hpp"
#include "config_905.hpp"

/** Active-variant ModeWeightPack (CLI `-v` / `--variant`). Default is config.hpp. */
inline ModeWeightPack weightPackForMode(SimMode mode) {
  switch (activeRtpVariant()) {
    case RtpVariant::V94: return config94::weightPackForMode(mode);
    case RtpVariant::V905: return config905::weightPackForMode(mode);
    case RtpVariant::VDefault:
    default: return weightPackForModeDefault(mode);
  }
}

inline std::array<double, 7> activePandaBonusP() {
  switch (activeRtpVariant()) {
    case RtpVariant::V94: return config94::pandaBonusP();
    case RtpVariant::V905: return config905::pandaBonusP();
    case RtpVariant::VDefault:
    default: return {{0.0, 0.005, 0.005, 0.0105, 0.02, 0.02, 0.0}};
  }
}

inline double activePandaRespinP() {
  switch (activeRtpVariant()) {
    case RtpVariant::V94: return config94::pandaRespinP;
    case RtpVariant::V905: return config905::pandaRespinP;
    case RtpVariant::VDefault:
    default: return 0.015;
  }
}

inline double activeFs1LowWinThreshold() {
  switch (activeRtpVariant()) {
    case RtpVariant::V94: return config94::fs1LowWinThreshold;
    case RtpVariant::V905: return config905::fs1LowWinThreshold;
    case RtpVariant::VDefault:
    default: return 7.5;
  }
}

inline double activeFs1LowWinCoinLandRate() {
  switch (activeRtpVariant()) {
    case RtpVariant::V94: return config94::fs1LowWinCoinLandRate;
    case RtpVariant::V905: return config905::fs1LowWinCoinLandRate;
    case RtpVariant::VDefault:
    default: return 0.56;
  }
}

inline const std::vector<std::pair<double, double>>& activeRespinCoinValueW() {
  switch (activeRtpVariant()) {
    case RtpVariant::V94: return config94::RESPIN_COIN_VALUE_W();
    case RtpVariant::V905: return config905::RESPIN_COIN_VALUE_W();
    case RtpVariant::VDefault:
    default: return RESPIN_COIN_VALUE_W();
  }
}

inline const std::vector<std::pair<double, double>>& activeFs1CoinValueW() {
  switch (activeRtpVariant()) {
    case RtpVariant::V94: return config94::FS1_COIN_VALUE_W();
    case RtpVariant::V905: return config905::FS1_COIN_VALUE_W();
    case RtpVariant::VDefault:
    default: return FS1_COIN_VALUE_W();
  }
}

inline const std::vector<int>& activeMultValues() {
  switch (activeRtpVariant()) {
    case RtpVariant::V94: return config94::MULT_VALUES();
    case RtpVariant::V905: return config905::MULT_VALUES();
    case RtpVariant::VDefault:
    default: return MULT_VALUES();
  }
}

/** Debug override for the panda's end-of-base-spin trigger. */
enum class PandaForce { None, Bonus, Respin, NoTrigger };

struct Config {
  double bet = BET;
  double maxWinX = MAX_WIN_X;
  int heldBonusTrigger = HELD_BONUS_TRIGGER;
  int baseRespinStart = BASE_RESPIN_START;
  int bonusReelSpins = BONUS_REEL_SPINS; // fs1 per-reel spin start (design default 3)
  int maxMultHits = MAX_MULT_HITS;
  ModeWeightPack pack{};

  /** Live reelset pick weights. Copied from the mode pack by forMode. */
  std::vector<std::pair<std::string, double>> reelsetW;
  /** Live base collector-land chance. Copied from the mode pack by forMode. */
  double pCollector = 0.0;

  /** End-of-base-spin panda triggers, only when no feature triggered naturally.
   *  Bonus probability is indexed by the number of coins on the board (0..6). */
  std::array<double, 7> pandaBonusP{{0.0, 0.005, 0.005, 0.0105, 0.02, 0.02, 0.0}};
  /** Rolled only if the random bonus roll failed and at least one coin landed. */
  double pandaRespinP = 0.015;
  PandaForce pandaForce = PandaForce::None;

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
  /** Respin new-coin cash odds. Main default is BASE_RESPIN_COIN_VALUE_W. */
  std::vector<std::pair<double, double>> respinCoinValueW = BASE_RESPIN_COIN_VALUE_W();
  /** Respin multiplier values. Starts as the previously shared MULT_VALUES(). */
  std::vector<int> respinMultValues = MULT_VALUES();

  /**
   * BB1 buy-bonus cost × total bet (1 unit = 1× total bet).
   * Authored default: 75 units → stake = 75 × bet. Do not retune unless asked.
   */
  double bb1CostX = BB1_COST_X;

  /**
   * BB3 buy-bonus cost × total bet. Default 300. Tables are the separate
   * BB3 / fs3 pack (user rebalances later — do not invent).
   */
  double bb3CostX = BB3_COST_X;

  /** Legacy per-reel Coin-slot weight (unused by coin-first). */
  Fs1ScalarByReel fs1CoinLandW = defaultFs1CoinLandWByReel();
  /**
   * Coin-first Bernoulli rates per reel, keyed by coins-on-that-reel brackets.
   * normal = spinsLeft<=1, reduced = spinsLeft>1.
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
   * Low-win coin-land layer (fs1 / BB1 / BB3 identical for now).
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
  bool bb3CostIsSet() const { return bb3CostX > 0.0; }

  static Config defaults() { return forMode(SimMode::Main); }

  static Config forMode(SimMode mode) {
    Config c;
    c.pack = weightPackForMode(mode);
    c.reelsetW = c.pack.reelsetW;
    c.pCollector = c.pack.pCollector;
    if (c.pack.hasBaseWeights) {
      c.coinCountW = c.pack.coinCountW;
      c.baseCoinValueW = c.pack.baseCoinValueW;
      c.baseMultValues = c.pack.baseMultValues;
    }
    if (c.pack.hasRespinWeights) {
      c.respinCoinCountW = c.pack.respinCoinCountW;
      c.respinCoinValueW = c.pack.respinCoinValueW;
      c.respinMultValues = c.pack.respinMultValues;
    }
    if (c.pack.hasFs1Weights) {
      c.fs1CoinLandW = c.pack.fs1CoinLandW;
      c.fs1CoinLandRateW = c.pack.fs1CoinLandRateW;
      c.fs1CollectorLandRateW = c.pack.fs1CollectorLandRateW;
      c.fs1ReplicatorLandRateW = c.pack.fs1ReplicatorLandRateW;
      c.fs1HeartLandRateW = c.pack.fs1HeartLandRateW;
      c.fs1MultLandRateW = c.pack.fs1MultLandRateW;
      c.fs1CoinValueW = c.pack.fs1CoinValueW;
      c.fs1MultValues = c.pack.fs1MultValues;
    }
    c.pandaBonusP = activePandaBonusP();
    c.pandaRespinP = activePandaRespinP();
    c.fs1LowWinThreshold = activeFs1LowWinThreshold();
    c.fs1LowWinCoinLandRate = activeFs1LowWinCoinLandRate();
    return c;
  }
};

inline const Reelset& pickReelset(Rng& rng, const Config& cfg) {
  if (cfg.reelsetW.empty()) return REELSETS().front();
  const std::string id = rng.pickWeighted(cfg.reelsetW);
  return reelsetById(id);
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

inline double pickRespinCoinCashValue(Rng& rng) {
  return rng.pickWeighted(activeRespinCoinValueW());
}

inline double pickRespinCoinCashValue(Rng& rng, const Config& cfg) {
  return rng.pickWeighted(cfg.respinCoinValueW);
}

inline double pickFs1CoinCashValue(Rng& rng, const Config& cfg, int col = 0) {
  col = clampFs1Col(col);
  const auto& table = cfg.fs1CoinValueW[static_cast<size_t>(col)];
  if (table.empty()) return rng.pickWeighted(activeFs1CoinValueW());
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
  if (table.empty()) return rng.pick(activeMultValues());
  return rng.pick(table);
}

} // namespace bambootower
