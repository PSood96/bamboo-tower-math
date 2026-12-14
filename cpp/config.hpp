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
    case SymId::L1: return row(3.0, 2.0, 1.0); // A
    case SymId::L2: return row(2.0, 1.0, 0.5); // K
    case SymId::L3: return row(2.0, 1.0, 0.5); // Q
    case SymId::L4: return row(1.5, 0.6, 0.3); // J
    case SymId::L5: return row(1.5, 0.6, 0.3); // 10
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
  static const std::vector<int> v = {2, 2, 2, 2, 3, 3, 3, 4, 5, 8};
  return v;
}

/**
 * Authored base coin count weights for counts 0..6 (BASE_COIN_COUNT_W).
 * Not a reel weight table.
 */
inline std::array<double, 7> BASE_COIN_COUNT_W() {
  return {{700.0, 250.0, 100.0, 25.0, 15.0, 10.0, 4.0}};
}

/**
 * Authored coin cash table (×bet) — BASE_COIN_VALUE_W.
 * Shared by base, Coin Respin, and fs1 / BB1. Not a reel weight table.
 */
inline const std::vector<std::pair<double, double>>& BASE_COIN_VALUE_W() {
  static const std::vector<std::pair<double, double>> v = {
    {0.2, 800.0}, {0.5, 250.0}, {1.0, 100.0}, {2.0, 50.0}, {3.0, 10.0},
    {5.0, 5.0}, {8.0, 5.0}, {15.0, 3.0}, {25.0, 2.0}, {50.0, 1.0},
  };
  return v;
}

/** Alias — respin new-coin cash uses the same authored table as base. */
inline const std::vector<std::pair<double, double>>& RESPIN_COIN_VALUE_W() {
  return BASE_COIN_VALUE_W();
}

/**
 * Hold & Win jackpot tier odds — BASE_JP_TIER_W.
 * Amounts from jpValue() / JP_*_X. Separate from cash coin value table.
 */
inline const std::vector<std::pair<JpTier, double>>& BASE_JP_TIER_W() {
  static const std::vector<std::pair<JpTier, double>> v = {
    {JpTier::MINI, 95.0}, {JpTier::MINOR, 12.0},
    {JpTier::MAJOR, 3.0}, {JpTier::GRAND, 1.0},
  };
  return v;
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
    {0.2, 750.0}, {0.5, 500.0}, {1.0, 150.0}, {2.0, 100.0}, {3.0, 50.0},
    {5.0, 25.0}, {8.0, 10.0}, {15.0, 5.0}, {25.0, 2.0}, {50.0, 1.0},
  };
  return v;
}

/**
 * Hold & Win jackpot tier odds for fs1 — FS1_JP_TIER_W.
 * Amounts from jpValue() / JP_*_X.
 */
inline const std::vector<std::pair<JpTier, double>>& FS1_JP_TIER_W() {
  static const std::vector<std::pair<JpTier, double>> v = {
    {JpTier::MINI, 95.0}, {JpTier::MINOR, 12.0},
    {JpTier::MAJOR, 3.0}, {JpTier::GRAND, 1.0},
  };
  return v;
}

/**
 * fs1 / Cash-Fall per-reel roll weights (card Blueprint D — hand-set placeholder).
 * Order: Coin, Collector, Replicator, Heart, Multiplier, Blank.
 * Card: 43% / 4% / 3% / 3% / 3% / 44%. Stored as those relative weights.
 * NOT a reel-strip weight table. Do not retune unless asked.
 */
inline std::array<double, 6> defaultFs1RollW() {
  return {{35.0, 3.0, 2.0, 2.0, 2.0, 52.8}};
}

/** Indices into Config::fs1RollW / defaultFs1RollW(). */
enum class Fs1Roll {
  Coin = 0,
  Collector = 1,
  Replicator = 2,
  Heart = 3,
  Mult = 4,
  Blank = 5,
  COUNT = 6
};

// =============================================================================
// 4. MODE PACK + CONFIG
// =============================================================================

struct ModeWeightPack {
  std::vector<std::pair<std::string, double>> reelsetW;
  /** Base collector-land chance. Main and Respin packs set this to 0.1. */
  double pCollector = 0.0;
  /**
   * Per base-board coin: chance the coin is a jackpot coin (tier from jpTierW)
   * instead of cash from baseCoinValueW. Authored 0.015 on Main/Respin packs.
   */
  double baseJackpotChance = 0.0;
  /**
   * Per Coin-Respin new coin: chance the coin is a jackpot coin (tier from
   * jpTierW / BASE_JP_TIER_W) instead of cash from respinCoinValueW.
   * Authored 0.015 on Main/Respin packs.
   */
  double baseRespinJackpotChance = 0.0;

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
  std::array<double, 6> fs1RollW{};
  double fs1CoinLandW = 0.0;
  /**
   * Per fs1-landed coin: chance the coin is a jackpot coin (tier from
   * fs1JpTierW) instead of cash from fs1CoinValueW. Authored 0.03.
   */
  double fs1JackpotChance = 0.0;
  /** fs1 coin cash odds (FS1_COIN_VALUE_W). */
  std::vector<std::pair<double, double>> fs1CoinValueW;
  std::vector<int> fs1MultValues;
  /** Hold & Win jackpot tier odds for base (Mini/Minor/Major/Grand). */
  std::vector<std::pair<JpTier, double>> jpTierW;
  /** Hold & Win jackpot tier odds for fs1 (FS1_JP_TIER_W). */
  std::vector<std::pair<JpTier, double>> fs1JpTierW;
};

inline void fillModeCoinWeights(ModeWeightPack& p, SimMode mode) {
  const bool baseRound = mode == SimMode::Main || mode == SimMode::Respin;
  const bool fs1Mode = baseRound || mode == SimMode::CashFall || mode == SimMode::BB1;
  if (baseRound) {
    p.pCollector = 0.075;
    p.baseJackpotChance = 0.015;
    p.baseRespinJackpotChance = 0.015;
    p.hasBaseWeights = true;
    p.coinCountW = BASE_COIN_COUNT_W();
    p.baseCoinValueW = BASE_COIN_VALUE_W();
    p.baseMultValues = MULT_VALUES();
    p.hasRespinWeights = true;
    p.respinCoinCountW = {{50.0, 10.0, 4.0, 1.0}};
    p.respinCoinValueW = BASE_COIN_VALUE_W();
    p.respinMultValues = MULT_VALUES();
    p.jpTierW = BASE_JP_TIER_W();
  }
  if (fs1Mode) {
    p.hasFs1Weights = true;
    p.fs1JackpotChance = 0.015;
    p.fs1RollW = defaultFs1RollW();
    p.fs1CoinLandW = defaultFs1RollW()[0];
    p.fs1CoinValueW = FS1_COIN_VALUE_W();
    p.fs1MultValues = MULT_VALUES();
    p.fs1JpTierW = FS1_JP_TIER_W();
    if (p.jpTierW.empty())
      p.jpTierW = BASE_JP_TIER_W();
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
   * Per base-board coin: jackpot vs cash. Authored 0.015 via Main/Respin pack.
   * Copied from ModeWeightPack by forMode.
   */
  double baseJackpotChance = 0.0;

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

  /**
   * Coin Respin knobs (procedural — NOT reel weight tables).
   * New coins per respin step use respinCoinCountW + respinCoinValueW /
   * baseRespinJackpotChance. Do not edit REELSETS() for these.
   */
  /**
   * Per Coin-Respin new coin: jackpot vs cash. Authored 0.015 via Main/Respin pack.
   * Tier from jpTierW (BASE_JP_TIER_W). Copied from ModeWeightPack by forMode.
   */
  double baseRespinJackpotChance = 0.0;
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

  /**
   * fs1 / Cash-Fall per-reel roll weights (card Blueprint D — placeholder /
   * hand-set, not tuned). Index order:
   *   0 Coin, 1 Collector, 2 Replicator, 3 Heart, 4 Multiplier, 5 Blank
   * Relative weights (percentages on the card: 43/4/3/3/3/44).
   * NOT reel-strip weight tables. Do not retune unless asked.
   */
  std::array<double, 6> fs1RollW = defaultFs1RollW();
  /** fs1 coin landing weight. Starts as the Coin slot of fs1RollW (43). */
  double fs1CoinLandW = defaultFs1RollW()[static_cast<size_t>(Fs1Roll::Coin)];
  /**
   * Per fs1-landed coin: jackpot vs cash. Authored 0.03 via fs1 pack.
   * Copied from ModeWeightPack by forMode. Respin paths do not use this.
   */
  double fs1JackpotChance = 0.0;
  /** fs1 coin cash odds (FS1_COIN_VALUE_W). */
  std::vector<std::pair<double, double>> fs1CoinValueW = FS1_COIN_VALUE_W();
  /** fs1 multiplier values. Starts as the previously shared MULT_VALUES(). */
  std::vector<int> fs1MultValues = MULT_VALUES();

  /** Hold & Win jackpot tier odds for base (amounts via jpValue / JP_*_X). */
  std::vector<std::pair<JpTier, double>> jpTierW = BASE_JP_TIER_W();
  /** Hold & Win jackpot tier odds for fs1 (FS1_JP_TIER_W). */
  std::vector<std::pair<JpTier, double>> fs1JpTierW = FS1_JP_TIER_W();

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
    c.baseJackpotChance = p.baseJackpotChance;
  }
  if (p.hasRespinWeights) {
    c.respinCoinCountW = p.respinCoinCountW;
    c.respinCoinValueW = p.respinCoinValueW;
    c.respinMultValues = p.respinMultValues;
    c.baseRespinJackpotChance = p.baseRespinJackpotChance;
  }
  if (p.hasFs1Weights) {
    c.fs1RollW = p.fs1RollW;
    c.fs1CoinLandW = p.fs1CoinLandW;
    c.fs1JackpotChance = p.fs1JackpotChance;
    c.fs1CoinValueW = p.fs1CoinValueW;
    c.fs1MultValues = p.fs1MultValues;
    if (!p.fs1JpTierW.empty())
      c.fs1JpTierW = p.fs1JpTierW;
  }
  if (!p.jpTierW.empty())
    c.jpTierW = p.jpTierW;
}

inline double pickBaseCoinCashValue(Rng& rng, const Config& cfg) {
  return rng.pickWeighted(cfg.baseCoinValueW);
}

inline double pickRespinCoinCashValue(Rng& rng, const Config& cfg) {
  return rng.pickWeighted(cfg.respinCoinValueW);
}

inline double pickFs1CoinCashValue(Rng& rng, const Config& cfg) {
  return rng.pickWeighted(cfg.fs1CoinValueW);
}

/** Pick an fs1 Hold & Win jackpot tier from cfg.fs1JpTierW. */
inline JpTier pickFs1JpTier(Rng& rng, const Config& cfg) {
  if (cfg.fs1JpTierW.empty()) return JpTier::MINI;
  return rng.pickWeighted(cfg.fs1JpTierW);
}

/**
 * fs1 landed-coin value: with fs1JackpotChance → jackpot tier + jpValue,
 * else cash from fs1CoinValueW.
 */
inline double pickFs1CoinValue(Rng& rng, const Config& cfg) {
  if (cfg.fs1JackpotChance > 0.0 && rng.chance(cfg.fs1JackpotChance))
    return jpValue(pickFs1JpTier(rng, cfg));
  return pickFs1CoinCashValue(rng, cfg);
}

/** Pick a Hold & Win jackpot tier from cfg.jpTierW (amounts via jpValue). */
inline JpTier pickJpTier(Rng& rng, const Config& cfg) {
  if (cfg.jpTierW.empty()) return JpTier::MINI;
  return rng.pickWeighted(cfg.jpTierW);
}

/**
 * Coin token (base board or Coin Respin): jackpot tier + jpValue, or cash.
 */
struct BaseCoinToken {
  double value = 0.0;
  bool isJackpot = false;
  JpTier jpTier = JpTier::MINI;
};

/**
 * Base-board coin token: with baseJackpotChance → jackpot tier + jpValue,
 * else cash from baseCoinValueW.
 */
inline BaseCoinToken pickBaseCoinToken(Rng& rng, const Config& cfg) {
  BaseCoinToken t;
  if (cfg.baseJackpotChance > 0.0 && rng.chance(cfg.baseJackpotChance)) {
    t.isJackpot = true;
    t.jpTier = pickJpTier(rng, cfg);
    t.value = jpValue(t.jpTier);
    return t;
  }
  t.value = pickBaseCoinCashValue(rng, cfg);
  return t;
}

/**
 * Coin-Respin new-coin token: with baseRespinJackpotChance → jackpot tier +
 * jpValue (tier from jpTierW / BASE_JP_TIER_W), else cash from respinCoinValueW.
 */
inline BaseCoinToken pickRespinCoinToken(Rng& rng, const Config& cfg) {
  BaseCoinToken t;
  if (cfg.baseRespinJackpotChance > 0.0 && rng.chance(cfg.baseRespinJackpotChance)) {
    t.isJackpot = true;
    t.jpTier = pickJpTier(rng, cfg);
    t.value = jpValue(t.jpTier);
    return t;
  }
  t.value = pickRespinCoinCashValue(rng, cfg);
  return t;
}

inline int pickFs1MultValue(Rng& rng, const Config& cfg) {
  return rng.pick(cfg.fs1MultValues);
}

} // namespace bambootower
