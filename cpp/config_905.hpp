#pragma once

/**
 * 90.5% RTP math pack — weight tables for main / ante / respin / cashfall / bb1 / bb3.
 * Currently a clone of the tables in config.hpp; retune freely.
 * Included from within namespace bambootower (uses outer ModeWeightPack / types).
 * Reelset *definitions*, paytable, paylines, and costs stay shared in config.hpp.
 * Only this pack's tables differ by variant.
 */
namespace config905 {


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
    {0.2, 120.0}, {0.5, 400.0}, {1.0, 800.0}, {2.0, 800.0}, {3.0, 800.0},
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
    {0.2, 120.0}, {0.5, 400.0}, {1.0, 800.0}, {2.0, 800.0}, {3.0, 800.0},
    {5.0, 200.0}, {8.0, 67.0}, {15.0, 67.0}, {25.0, 40.0}, {50.0, 10.0}, {75.0, 1.0}, {100.0, 1.0}, {200.0, 1.0}, {300.0, 1.0}, {400.0, 1.0}, {500.0, 1.0},
  };
  return v;
}
inline const std::vector<std::pair<double, double>>& FS3_COIN_VALUE_W() {
  static const std::vector<std::pair<double, double>> v = {
    {0.2, 44.0}, {0.5, 140.0}, {1.0, 200.0}, {2.0, 200.0}, {3.0, 200.0},
    {5.0, 200.0}, {8.0, 200.0}, {15.0, 162.0}, {25.0, 40.0}, {50.0, 20.0}, {75.0, 15.0}, {100.0, 5.0}, {200.0, 3.0}, {300.0, 2.0}, {400.0, 1.0}, {500.0, 1.0},
  };
  return v;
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
  return {{985.0, 1000.0, 500.0, 1.0}};
}

/** Main Coin Respin new-coin cash table (×bet) — BASE_RESPIN_COIN_VALUE_W.
 *  Used only for coins added during a base Coin Respin. Base-board coins use
 *  BASE_COIN_VALUE_W. */
inline const std::vector<std::pair<double, double>>& BASE_RESPIN_COIN_VALUE_W() {
  static const std::vector<std::pair<double, double>> v = {
    {0.2, 830.0}, {0.5, 830.0}, {1.0, 800.0}, {2.0, 800.0}, {3.0, 800.0},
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
    {"Main1", 11000.0}, {"Main2", 11000.0},
  {"Bad1", 3000.0}, {"Bad2", 3000.0},
  {"MainG1", 500.0}, {"MainG2", 500.0}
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
  return {{10000.0, 10000.0, 5000.0, 10.0}};
}

/** Ante Coin Respin new-coin cash table (×bet) — ANTE_RESPIN_COIN_VALUE_W.
 *  Used only for coins added during an Ante base Coin Respin. Ante base-board
 *  coins use ANTE_COIN_VALUE_W. */
inline const std::vector<std::pair<double, double>>& ANTE_RESPIN_COIN_VALUE_W() {
  static const std::vector<std::pair<double, double>> v = {
    {0.2, 710.0}, {0.5, 710.0}, {1.0, 800.0}, {2.0, 800.0}, {3.0, 800.0},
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


inline ModeWeightPack weightPackForMode(SimMode mode) {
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


/** End-of-base-spin panda triggers, only when no feature triggered naturally.
 *  Bonus probability is indexed by the number of coins on the board (0..6). */
inline std::array<double, 7> pandaBonusP() {return {{0.0, 0.005, 0.005, 0.0105, 0.02, 0.02, 0.0}};}
/** Rolled only if the random bonus roll failed and at least one coin landed. */
inline constexpr double pandaRespinP = 0.015;

/** Low-win coin-land layer copied from Config defaults in config.hpp. */
inline constexpr double fs1LowWinThreshold = 7.5;
inline constexpr double fs1LowWinCoinLandRate = 0.56;

} // namespace config905
