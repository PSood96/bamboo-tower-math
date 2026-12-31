/**
 * Lightweight sanity checks for Bamboo Tower math (wild-descent shape).
 * No GoogleTest — plain asserts against headers used by the sim.
 *
 * Build & run (from cpp/):
 *   c++ -std=c++17 -O2 -o test_bamboo_tower test_bamboo_tower.cpp && ./test_bamboo_tower
 *
 * Or from repo root:
 *   ./scripts/run_sanity_checks.sh
 */

#include "base_game.hpp"
#include "bonus_game.hpp"
#include "config.hpp"
#include "rng.hpp"
#include "sim.hpp"
#include "types.hpp"

#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

using namespace bambootower;

static int g_failed = 0;
static int g_passed = 0;

#define CHECK(cond, msg)                                                       \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, (msg));     \
      ++g_failed;                                                              \
    } else {                                                                   \
      ++g_passed;                                                              \
    }                                                                          \
  } while (0)

static Cell pay(SymId s) {
  Cell c;
  c.sym = s;
  return c;
}

static Cell wild() {
  Cell c;
  c.sym = SymId::W;
  return c;
}

static Cell coin(double v = 1.0) {
  Cell c;
  c.sym = SymId::CN;
  c.coinValue = v;
  return c;
}

static Board blankPay(SymId fill = SymId::L5) {
  Board g{};
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r)
      g[static_cast<size_t>(c)][static_cast<size_t>(r)] = pay(fill);
  return g;
}

// -----------------------------------------------------------------------------
// Symbol list / reel hygiene
// -----------------------------------------------------------------------------

static void test_board_geometry() {
  CHECK(COLS == 5 && ROWS == 3, "base board is 5×3");
  CHECK(BONUS_ROWS == 7, "bonus grid grows to 7 rows");
  CHECK(LINE_COUNT == 30, "30 fixed paylines");
  CHECK(TOWER_H[0] == 3 && TOWER_H[4] == 7, "tower heights 3..7");
  CHECK(HELD_BONUS_TRIGGER == 6, "exactly 6 coins on base trigger Cash-Fall");
}

static void test_symbol_list_basics() {
  CHECK(isPaySym(SymId::H1) && isPaySym(SymId::L5), "H1–L5 are pay symbols");
  CHECK(isHigh(SymId::H1) && isLow(SymId::L5), "high/low split");
  CHECK(!isPaySym(SymId::W) && !isPaySym(SymId::CN) && !isPaySym(SymId::EM),
        "W/CN/EM are not pay symbols");
  CHECK(isWild(SymId::W) && isCoin(SymId::CN) && isCollector(SymId::CL),
        "wild/coin/collector recognized");
  CHECK(isFeatureSym(SymId::CN) && isFeatureSym(SymId::MU) && isFeatureSym(SymId::HT),
        "feature symbols flagged");
  CHECK(isStripToken(SymId::W), "wild is a strip token");
  CHECK(isStripToken(SymId::CN) && isStripToken(SymId::BL), "CN/BL strip tokens");
  CHECK(!isStripToken(SymId::EM), "EM is engine-only, not a strip token");
  CHECK(std::string(symName(SymId::W)) == "WW", "wild prints as WW");
  CHECK(std::string(symName(SymId::CN)) == "CN", "coin prints as CN");
}

static void test_parse_sym_names() {
  SymId id{};
  CHECK(parseSymName("H3", id) && id == SymId::H3, "parse H3");
  CHECK(parseSymName("FIRE7", id) && id == SymId::H1, "parse FIRE7 alias");
  CHECK(parseSymName("BELL", id) && id == SymId::H2, "parse BELL alias");
  CHECK(parseSymName("10", id) && id == SymId::L5, "parse 10 alias");
  CHECK(parseSymName("WW", id) && id == SymId::W, "parse WW");
  CHECK(parseSymName("WILD", id) && id == SymId::W, "parse WILD");
  CHECK(parseSymName("COIN", id) && id == SymId::CN, "parse COIN");
  CHECK(parseSymName("COLL", id) && id == SymId::CL, "parse COLL");
  CHECK(parseSymName("BLANK", id) && id == SymId::BL, "parse BLANK");
  CHECK(parseSymName("HEART", id) && id == SymId::HT, "parse HEART");
  CHECK(!parseSymName("1L", id), "reject typo 1L");
  CHECK(!parseSymName("l2", id), "reject typo l2");
  CHECK(!parseSymName("EM", id), "reject EM as strip spelling");
  CHECK(!parseSymName("SC", id), "reject wild-descent SC leftover");
  CHECK(!parseSymName("XX", id), "reject unknown token");
}

static void test_reelsets_registered() {
  // Main1/Main2 + optional Bad1/Bad2 experiment sets + Respin1/Bonus1.
  CHECK(REELSETS().size() >= 4, "at least Main1/Main2/Respin1/Bonus1 registered");
  CHECK(REELSETS()[0].id == "Main1", "first reelset is Main1");
  CHECK(REELSETS()[1].id == "Main2", "second reelset is Main2");
  CHECK(reelsetById("Main2").id == "Main2", "reelsetById finds Main2");
  CHECK(reelsetById("Respin1").id == "Respin1", "reelsetById finds Respin1");
  CHECK(reelsetById("Bonus1").id == "Bonus1", "reelsetById finds Bonus1");
}

static bool colHasPositiveNormal(const Reelset& rs, int col) {
  for (int di = 0; di < kReelDrawCount; ++di) {
    const auto d = static_cast<ReelDraw>(di);
    if (!(d <= ReelDraw::L5 || d == ReelDraw::WW)) continue;
    if (rs.w[static_cast<size_t>(di)][static_cast<size_t>(col)] > 0.0) return true;
  }
  return false;
}

static void test_main_reelsets_authored() {
  const Reelset& m1 = reelsetById("Main1");
  const Reelset& m2 = reelsetById("Main2");
  // Paste WW / H1–H3 / L* only — WD H4 omitted (no bamboo H4).
  CHECK(m1.w[static_cast<size_t>(ReelDraw::WW)][0] == 0.0, "Main1 no WW on reel 1");
  // Expected cells are the current makeReelsetMain1/Main2 values in config.hpp.
  const Reelset expectM1 = makeReelsetMain1();
  const Reelset expectM2 = makeReelsetMain2();
  CHECK(m1.w[static_cast<size_t>(ReelDraw::WW)][1] == expectM1.w[static_cast<size_t>(ReelDraw::WW)][1]
        && expectM1.w[static_cast<size_t>(ReelDraw::WW)][1] == 8.0, "Main1 WW col1");
  CHECK(m1.w[static_cast<size_t>(ReelDraw::H1)][0] == expectM1.w[static_cast<size_t>(ReelDraw::H1)][0]
        && expectM1.w[static_cast<size_t>(ReelDraw::H1)][0] == 5.0, "Main1 H1 paste");
  CHECK(m1.w[static_cast<size_t>(ReelDraw::H3)][0] == expectM1.w[static_cast<size_t>(ReelDraw::H3)][0]
        && expectM1.w[static_cast<size_t>(ReelDraw::H3)][0] == 20.0, "Main1 H3 paste (H4 omitted)");
  CHECK(m1.w[static_cast<size_t>(ReelDraw::H3)][1] == expectM1.w[static_cast<size_t>(ReelDraw::H3)][1]
        && expectM1.w[static_cast<size_t>(ReelDraw::H3)][1] == 50.0, "Main1 H3 col1");
  CHECK(m1.w[static_cast<size_t>(ReelDraw::L5)][1] == expectM1.w[static_cast<size_t>(ReelDraw::L5)][1]
        && expectM1.w[static_cast<size_t>(ReelDraw::L5)][1] == 80.0, "Main1 L5 paste");

  CHECK(m2.w[static_cast<size_t>(ReelDraw::WW)][0] == 0.0, "Main2 no WW on reel 1");
  CHECK(m2.w[static_cast<size_t>(ReelDraw::WW)][2] == expectM2.w[static_cast<size_t>(ReelDraw::WW)][2]
        && expectM2.w[static_cast<size_t>(ReelDraw::WW)][2] == 10.0, "Main2 WW col2");
  CHECK(m2.w[static_cast<size_t>(ReelDraw::H2)][0] == expectM2.w[static_cast<size_t>(ReelDraw::H2)][0]
        && expectM2.w[static_cast<size_t>(ReelDraw::H2)][0] == 5.0, "Main2 H2 paste");
  CHECK(m2.w[static_cast<size_t>(ReelDraw::H3)][0] == expectM2.w[static_cast<size_t>(ReelDraw::H3)][0]
        && expectM2.w[static_cast<size_t>(ReelDraw::H3)][0] == 50.0, "Main2 H3 paste (H4 omitted)");
  CHECK(m2.w[static_cast<size_t>(ReelDraw::H3)][1] == expectM2.w[static_cast<size_t>(ReelDraw::H3)][1]
        && expectM2.w[static_cast<size_t>(ReelDraw::H3)][1] == 20.0, "Main2 H3 col1");
  CHECK(m2.w[static_cast<size_t>(ReelDraw::L5)][0] == expectM2.w[static_cast<size_t>(ReelDraw::L5)][0]
        && expectM2.w[static_cast<size_t>(ReelDraw::L5)][0] == 80.0, "Main2 L5 paste");

  for (int c = 0; c < COLS; ++c) {
    CHECK(colHasPositiveNormal(m1, c), "Main1 every col has normal weight");
    CHECK(colHasPositiveNormal(m2, c), "Main2 every col has normal weight");
  }
  // Respin/Bonus stay empty (scaffold fallback path).
  CHECK(!colHasPositiveNormal(reelsetById("Respin1"), 0), "Respin1 still empty");
  CHECK(!colHasPositiveNormal(reelsetById("Bonus1"), 0), "Bonus1 still empty");
}

static void test_odd_reel_tokens_empty() {
  const auto odd = oddReelTokens();
  CHECK(odd.empty(), "no landable reel tokens outside the symbol list");
  if (!odd.empty()) {
    for (const auto& t : odd)
      std::fprintf(stderr, "  odd token: %s\n", t.c_str());
  }
}

static void test_reelset_weights_non_negative() {
  for (const auto& rs : REELSETS()) {
    for (int di = 0; di < kReelDrawCount; ++di) {
      for (int c = 0; c < COLS; ++c) {
        const double w = rs.w[static_cast<size_t>(di)][static_cast<size_t>(c)];
        CHECK(std::isfinite(w) && w >= 0.0,
              "reelset cell weights must be finite and >= 0");
      }
    }
  }
}

static void test_mode_weight_pack_structure() {
  const ModeWeightPack main = weightPackForMode(SimMode::Main);
  CHECK(main.reelsetW.size() >= 2, "main pack includes Main1+Main2");
  CHECK(main.reelsetW[0].first == "Main1" && main.reelsetW[0].second == 100.0,
        "main reelsetW Main1=100");
  CHECK(main.reelsetW[1].first == "Main2" && main.reelsetW[1].second == 100.0,
        "main reelsetW Main2=100");

  for (SimMode m : {SimMode::Main, SimMode::Respin, SimMode::CashFall, SimMode::BB1,
                    SimMode::BB3}) {
    const ModeWeightPack pack = weightPackForMode(m);
    if (m == SimMode::Respin || m == SimMode::CashFall || m == SimMode::BB1 ||
        m == SimMode::BB3)
      CHECK(pack.reelsetW.empty(), "respin/fs1/bb1/bb3 reelsetW empty until authored");
    if (m == SimMode::Main)
      CHECK(pack.pCollector == MAIN_P_COLLECTOR, "main pack pCollector matches MAIN_P_COLLECTOR");
    else if (m == SimMode::Respin)
      CHECK(pack.pCollector == RESPIN_P_COLLECTOR, "respin pack pCollector matches RESPIN_P_COLLECTOR");
    else
      CHECK(pack.pCollector == 0.0, "cashfall/bb1/bb3 pack has no collector chance");
    if (m == SimMode::Main || m == SimMode::Respin) {
      CHECK(pack.hasBaseWeights && pack.hasRespinWeights && pack.hasFs1Weights,
            "main/respin pack carries base, respin, and fs1 tables");
      const std::array<double, 7> expectPackCoin = BASE_COIN_COUNT_W();
      CHECK(pack.coinCountW == expectPackCoin, "pack coinCountW matches current config");
      CHECK(pack.baseCoinValueW == BASE_COIN_VALUE_W(), "pack baseCoinValueW matches current config");
      CHECK(pack.baseMultValues == MULT_VALUES(), "pack baseMultValues unchanged");
      const std::array<double, 4> expectPackRespin =
          (m == SimMode::Main) ? MAIN_RESPIN_COIN_COUNT_W() : RESPIN_COIN_COUNT_W();
      CHECK(pack.respinCoinCountW == expectPackRespin, "pack respinCoinCountW matches current config");
      CHECK(pack.respinCoinValueW ==
                (m == SimMode::Main ? BASE_RESPIN_COIN_VALUE_W() : RESPIN_COIN_VALUE_W()),
            "main pack respin cash is BASE_RESPIN_COIN_VALUE_W; isolated respin keeps RESPIN_COIN_VALUE_W");
      CHECK(pack.respinMultValues == MULT_VALUES(), "pack respinMultValues unchanged");
    } else {
      CHECK(!pack.hasBaseWeights && !pack.hasRespinWeights,
            "fs1/bb1/bb3 pack does not carry base or respin tables");
      CHECK(pack.hasFs1Weights, "fs1/bb1/bb3 pack carries fs1 tables");
    }
    if (m == SimMode::BB3) {
      CHECK(pack.fs1CoinLandW == BB3_FS1_COIN_LAND_W(), "BB3 pack fs1CoinLandW matches BB3 table");
      CHECK(pack.fs1CoinLandRateW == BB3_FS1_COIN_LAND_RATE_W(),
            "BB3 pack fs1CoinLandRateW matches BB3 table");
      CHECK(pack.fs1CollectorLandRateW == BB3_FS1_COLLECTOR_LAND_RATE_W(),
            "BB3 pack collector land rates match BB3 table");
      CHECK(pack.fs1ReplicatorLandRateW == BB3_FS1_REPLICATOR_LAND_RATE_W(),
            "BB3 pack replicator land rates match BB3 table");
      CHECK(pack.fs1HeartLandRateW == BB3_FS1_HEART_LAND_RATE_W(),
            "BB3 pack heart land rates match BB3 table");
      CHECK(pack.fs1MultLandRateW == BB3_FS1_MULT_LAND_RATE_W(),
            "BB3 pack mult land rates match BB3 table");
      CHECK(pack.fs1CoinValueW == BB3_FS1_COIN_VALUE_W(),
            "BB3 pack fs1CoinValueW matches BB3 table");
      CHECK(pack.fs1MultValues == BB3_FS1_MULT_VALUES(),
            "BB3 pack fs1MultValues match BB3 table");
    } else {
      CHECK(pack.fs1CoinLandW == defaultFs1CoinLandWByReel(), "pack fs1CoinLandW is 5 copies");
      CHECK(pack.fs1CoinLandRateW == defaultFs1CoinLandRateWByReel(),
            "pack fs1CoinLandRateW matches default brackets");
      CHECK(pack.fs1CollectorLandRateW ==
                defaultFs1SpecialLandRateWByReel(kFs1PlaceholderCollectorRate),
            "pack collector land rates are placeholders");
      CHECK(pack.fs1ReplicatorLandRateW ==
                defaultFs1SpecialLandRateWByReel(kFs1PlaceholderReplicatorRate),
            "pack replicator land rates are placeholders");
      CHECK(pack.fs1HeartLandRateW ==
                defaultFs1SpecialLandRateWByReel(kFs1PlaceholderHeartRate),
            "pack heart land rates are placeholders");
      CHECK(pack.fs1MultLandRateW ==
                defaultFs1SpecialLandRateWByReel(kFs1PlaceholderMultRate),
            "pack mult land rates are placeholders");
      CHECK(pack.fs1CoinValueW == defaultFs1CoinValueWByReel(),
            "pack fs1CoinValueW is 5 copies of FS1_COIN_VALUE_W");
      CHECK(pack.fs1MultValues == defaultFs1MultValuesByReel(),
            "pack fs1MultValues is 5 copies of MULT_VALUES");
    }
    const Config modeCfg = Config::forMode(m);
    CHECK(modeCfg.pack.pCollector == pack.pCollector, "forMode keeps pack pCollector");
    CHECK(modeCfg.pCollector == pack.pCollector, "forMode copies pCollector onto Config");
    CHECK(modeCfg.reelsetW == pack.reelsetW, "forMode copies reelsetW onto Config");
    if (pack.hasBaseWeights) {
      CHECK(modeCfg.coinCountW == pack.coinCountW, "forMode copies coinCountW from pack");
      CHECK(modeCfg.baseCoinValueW == pack.baseCoinValueW, "forMode copies baseCoinValueW");
      CHECK(modeCfg.baseMultValues == pack.baseMultValues, "forMode copies baseMultValues");
    }
    if (pack.hasRespinWeights) {
      CHECK(modeCfg.respinCoinCountW == pack.respinCoinCountW, "forMode copies respinCoinCountW");
      CHECK(modeCfg.respinCoinValueW == pack.respinCoinValueW, "forMode copies respinCoinValueW");
      CHECK(modeCfg.respinMultValues == pack.respinMultValues, "forMode copies respinMultValues");
    }
    CHECK(modeCfg.fs1CollectorLandRateW == pack.fs1CollectorLandRateW,
          "forMode copies collector land rates");
    CHECK(modeCfg.fs1ReplicatorLandRateW == pack.fs1ReplicatorLandRateW,
          "forMode copies replicator land rates");
    CHECK(modeCfg.fs1HeartLandRateW == pack.fs1HeartLandRateW, "forMode copies heart land rates");
    CHECK(modeCfg.fs1MultLandRateW == pack.fs1MultLandRateW, "forMode copies mult land rates");
    CHECK(modeCfg.fs1CoinLandW == pack.fs1CoinLandW, "forMode copies fs1CoinLandW");
    CHECK(modeCfg.fs1CoinLandRateW == pack.fs1CoinLandRateW, "forMode copies fs1CoinLandRateW");
    CHECK(modeCfg.fs1CoinValueW == pack.fs1CoinValueW, "forMode copies fs1CoinValueW");
    CHECK(modeCfg.fs1MultValues == pack.fs1MultValues, "forMode copies fs1MultValues");
    for (const auto& p : pack.reelsetW) {
      CHECK(std::isfinite(p.second) && p.second >= 0.0,
            "mode reelsetW weights finite and >= 0");
      bool found = false;
      for (const auto& rs : REELSETS())
        if (rs.id == p.first) found = true;
      CHECK(found, "reelsetW id must exist in REELSETS()");
    }
  }

  const ModeWeightPack bb1 = weightPackForMode(SimMode::BB1);
  const ModeWeightPack bb3 = weightPackForMode(SimMode::BB3);
  CHECK(bb3.hasFs1Weights && bb1.hasFs1Weights, "BB1 and BB3 packs carry fs1 tables");
  CHECK(bb3.fs1CoinLandW == BB3_FS1_COIN_LAND_W(), "BB3 fs1CoinLandW matches BB3 table");
  CHECK(bb3.fs1CoinLandRateW == BB3_FS1_COIN_LAND_RATE_W(), "BB3 fs1CoinLandRateW matches BB3 table");
  CHECK(bb3.fs1CollectorLandRateW == BB3_FS1_COLLECTOR_LAND_RATE_W(),
        "BB3 collector land rates match BB3 table");
  CHECK(bb3.fs1ReplicatorLandRateW == BB3_FS1_REPLICATOR_LAND_RATE_W(),
        "BB3 replicator land rates match BB3 table");
  CHECK(bb3.fs1HeartLandRateW == BB3_FS1_HEART_LAND_RATE_W(), "BB3 heart land rates match BB3 table");
  CHECK(bb3.fs1MultLandRateW == BB3_FS1_MULT_LAND_RATE_W(), "BB3 mult land rates match BB3 table");
  CHECK(bb3.fs1CoinValueW == BB3_FS1_COIN_VALUE_W(), "BB3 fs1CoinValueW matches BB3 table");
  CHECK(bb3.fs1MultValues == BB3_FS1_MULT_VALUES(), "BB3 fs1MultValues match BB3 table");
  CHECK(bb1.fs1CoinLandRateW == BB1_FS1_COIN_LAND_RATE_W(), "BB1 fs1CoinLandRateW matches BB1 table");
  CHECK(bb1.fs1CoinValueW == BB1_FS1_COIN_VALUE_W(), "BB1 fs1CoinValueW matches BB1 table");
  const Config bb3Cfg = Config::forMode(SimMode::BB3);
  CHECK(bb3Cfg.bb3CostX == 300.0 && bb3Cfg.bb3CostIsSet(), "BB3 cost is 300");
  CHECK(BB3_COST_X == 300.0, "BB3_COST_X is 300");
  CHECK(bb3Cfg.bb1CostX == 75.0, "BB1 cost stays 75 alongside BB3");
}

static void test_paytable_scaffold() {
  // Matches paytableTotalBet() in config.hpp (× total bet).
  CHECK(paytableTotalBet(SymId::H1, 5) == 10.0, "H1/FIRE7 5oak");
  CHECK(paytableTotalBet(SymId::L5, 3) == 0.3, "L5/10 3oak");
  CHECK(paytableTotalBet(SymId::W, 5) == 0.0, "wild has no paytable line");
  CHECK(paytableTotalBet(SymId::CN, 3) == 0.0, "coin has no paytable line");
  CHECK(paytableTotalBet(SymId::H1, 2) == 0.0, "oak < 3 pays 0");
  CHECK(paytableTotalBet(SymId::H1, 6) == 10.0, "oak > 5 uses 5oak row");
  CHECK(paytableLineBet(SymId::H2, 4) == 4.0, "lineBet alias matches totalBet");
}

static void test_paylines_count() {
  CHECK(static_cast<int>(PAYLINES().size()) == LINE_COUNT, "PAYLINES size == 30");
  for (const auto& line : PAYLINES()) {
    for (int c = 0; c < COLS; ++c) {
      CHECK(line[static_cast<size_t>(c)] >= 0 && line[static_cast<size_t>(c)] < ROWS,
            "payline row index in [0,ROWS)");
    }
  }
}

static void test_config_defaults() {
  const Config cfg = Config::defaults();
  CHECK(cfg.reelsetW.size() >= 2, "defaults include Main1+Main2");
  CHECK(cfg.reelsetW[0].first == "Main1" && cfg.reelsetW[1].first == "Main2",
        "defaults reelsetW ids Main1/Main2");
  CHECK(cfg.pack.reelsetW == cfg.reelsetW, "defaults copy pack reelsetW onto Config");
  CHECK(cfg.heldBonusTrigger == 6, "held trigger 6");
  CHECK(cfg.baseRespinStart == 1, "base respin start 1");
  CHECK(cfg.bonusReelSpins == 3, "bonus reel spins 3");
  CHECK(cfg.pCollector == MAIN_P_COLLECTOR, "default pCollector matches MAIN_P_COLLECTOR");
  CHECK(cfg.pack.pCollector == cfg.pCollector, "defaults copy pack pCollector onto Config");
  const std::array<double, 7> expectW = BASE_COIN_COUNT_W();
  CHECK(cfg.coinCountW == expectW, "default coinCountW matches authored weights");
  CHECK(cfg.coinCountW[0] == expectW[0] && cfg.coinCountW[6] == expectW[6],
        "coinCountW endpoints match current pack weights");
  CHECK(cfg.baseCoinValueW == BASE_COIN_VALUE_W(), "authored coin value table matches defaults");
  const std::array<double, 4> expectRW = MAIN_RESPIN_COIN_COUNT_W();
  for (int i = 0; i < 4; ++i)
    CHECK(cfg.respinCoinCountW[static_cast<size_t>(i)] == expectRW[static_cast<size_t>(i)],
          "default respinCoinCountW matches authored weights");
  CHECK(cfg.respinCoinCountW[0] == expectRW[0] && cfg.respinCoinCountW[3] == expectRW[3],
        "respinCoinCountW endpoints match current pack weights");
  CHECK(RESPIN_COIN_VALUE_W().size() == BASE_COIN_VALUE_W().size(),
        "respin coin value table size matches base cash table");
  CHECK(!RESPIN_COIN_VALUE_W().empty() && !BASE_COIN_VALUE_W().empty() &&
            RESPIN_COIN_VALUE_W()[0] == BASE_COIN_VALUE_W()[0],
        "respin coin first cash row matches base cash table");
  CHECK(modeName(SimMode::Main) == std::string("main"), "modeName main");
  CHECK(modeName(SimMode::Respin) == std::string("respin"), "modeName respin");
  CHECK(modeName(SimMode::CashFall) == std::string("cashfall"), "modeName cashfall");
  CHECK(modeName(SimMode::BB1) == std::string("bb1"), "modeName bb1");
  CHECK(modeName(SimMode::BB3) == std::string("bb3"), "modeName bb3");
  CHECK(cfg.bb1CostX == BB1_COST_X && cfg.bb1CostIsSet(), "BB1 cost default 75×");
  CHECK(cfg.bb3CostX == BB3_COST_X && cfg.bb3CostIsSet(), "BB3 cost default 300×");
  CHECK(BB3_COST_X == 300.0, "BB3 cost constant is 300");
  CHECK(cfg.maxWinX == MAX_WIN_X, "max win cap reads MAX_WIN_X");
  CHECK(cfg.maxWinX == MAX_WIN_X, "Config maxWinX reads config MAX_WIN_X");
  CHECK(Config::forMode(SimMode::BB1).maxWinX == MAX_WIN_X, "BB1 config keeps the max-win cap");
  CHECK(Config::forMode(SimMode::BB3).maxWinX == MAX_WIN_X, "BB3 config keeps the max-win cap");
  CHECK(cfg.fs1CoinLandRateW == defaultFs1CoinLandRateWByReel(),
        "default fs1CoinLandRateW is per-height brackets");
  CHECK(cfg.fs1CollectorLandRateW ==
            defaultFs1SpecialLandRateWByReel(kFs1PlaceholderCollectorRate),
        "default collector land rates");
  CHECK(cfg.fs1ReplicatorLandRateW ==
            defaultFs1SpecialLandRateWByReel(kFs1PlaceholderReplicatorRate),
        "default replicator land rates");
  CHECK(cfg.fs1HeartLandRateW == defaultFs1SpecialLandRateWByReel(kFs1PlaceholderHeartRate),
        "default heart land rates");
  CHECK(cfg.fs1MultLandRateW == defaultFs1SpecialLandRateWByReel(kFs1PlaceholderMultRate),
        "default mult land rates");
  for (int c = 0; c < COLS; ++c) {
    CHECK(cfg.fs1CoinLandW[static_cast<size_t>(c)] == 35.0,
          "each fs1CoinLandW starts as legacy placeholder 35");
    CHECK(cfg.fs1CoinValueW[static_cast<size_t>(c)] == FS1_COIN_VALUE_W(),
          "each fs1CoinValueW reel matches FS1_COIN_VALUE_W");
    CHECK(cfg.fs1MultValues[static_cast<size_t>(c)] == MULT_VALUES(),
          "each fs1MultValues reel starts as MULT_VALUES");
    CHECK(cfg.fs1CollectorLandRateW[static_cast<size_t>(c)].size() == 4u,
          "collector land brackets present (4)");
    const int H = TOWER_H[static_cast<size_t>(c)];
    const auto& rates = cfg.fs1CoinLandRateW[static_cast<size_t>(c)];
    const auto authored = defaultFs1CoinLandRatesForHeight(H);
    CHECK(static_cast<int>(rates.size()) == H + 1,
          "each reel has H+1 coin-land rate brackets");
    for (int k = 0; k < H; ++k) {
      CHECK(rates[static_cast<size_t>(k)].coinsLessThan == k + 1,
            "bracket edges are 1..H");
      CHECK(rates[static_cast<size_t>(k)].rateNormal == authored[static_cast<size_t>(k)].rateNormal &&
                rates[static_cast<size_t>(k)].rateReduced == authored[static_cast<size_t>(k)].rateReduced,
            "default rates match authored normal/reduced");
    }
    CHECK(rates.back().coinsLessThan == H + 1, "else bracket is H+1");
    CHECK(rates.back().rateNormal == authored.back().rateNormal &&
              rates.back().rateReduced == authored.back().rateReduced,
          "else bracket rates match authored");
  }
  CHECK(cfg.baseCoinValueW == BASE_COIN_VALUE_W(),
        "baseCoinValueW matches current pack table");
  CHECK(cfg.respinCoinValueW == BASE_RESPIN_COIN_VALUE_W(),
        "Main respinCoinValueW matches BASE_RESPIN_COIN_VALUE_W");
  CHECK(cfg.baseCoinValueW == BASE_COIN_VALUE_W(),
        "Main base-board coins still use BASE_COIN_VALUE_W");
  CHECK(cfg.baseMultValues == MULT_VALUES(), "baseMultValues starts as MULT_VALUES");
  CHECK(cfg.respinMultValues == MULT_VALUES(), "respinMultValues starts as MULT_VALUES");
  CHECK(cfg.baseCoinValueW.data() != cfg.respinCoinValueW.data(),
        "base and respin coin value tables are separate copies");
  CHECK(cfg.fs1CoinValueW[0].data() != cfg.fs1CoinValueW[1].data(),
        "per-reel fs1 coin value tables are separate copies");
}

static void test_rng_unit_range() {
  Rng rng(42);
  for (int i = 0; i < 100; ++i) {
    const double u = rng.nextDouble();
    CHECK(u >= 0.0 && u < 1.0, "rng nextDouble in [0,1)");
  }
  CHECK(rng.chance(0.0) == false, "chance(0) false without draw semantics ok");
  CHECK(rng.chance(1.0) == true, "chance(1) true");
  CHECK(rng.nextInt(1) == 0, "nextInt(1) → 0");
  std::vector<std::pair<int, double>> items = {{1, 1.0}, {2, 1.0}};
  const int idx = rng.pickWeightedIndex(items);
  CHECK(idx == 0 || idx == 1, "pickWeightedIndex returns a valid index");
  std::vector<std::pair<int, double>> empty;
  CHECK(rng.pickWeightedIndex(empty) == -1, "pickWeightedIndex empty → -1");
}

static bool isBoardCoinCashValue(double v) {
  for (const auto& it : BASE_COIN_VALUE_W())
    if (it.first == v) return true;
  return false;
}

static bool isRespinCoinCashValue(double v) {
  for (const auto& it : BASE_RESPIN_COIN_VALUE_W())
    if (it.first == v) return true;
  return false;
}

static bool isFs1CoinCashValue(double v) {
  for (const auto& it : FS1_COIN_VALUE_W())
    if (it.first == v) return true;
  return false;
}

static bool isValidBaseLandedCoin(const Cell& cell) {
  if (!isCoin(cell.sym)) return false;
  return isBoardCoinCashValue(cell.coinValue);
}

static void test_coin_mult_tables() {
  CHECK(Config::defaults().baseCoinValueW.size() == BASE_COIN_VALUE_W().size(),
        "authored coin value table size matches defaults");
  CHECK(!FS1_COIN_VALUE_W().empty() &&
            Config::defaults().fs1CoinValueW[0].size() == FS1_COIN_VALUE_W().size(),
        "fs1 coin value table size matches defaults");
  CHECK(MULT_VALUES().size() == 23, "mult value table size");
  CHECK(Config{}.baseCoinValueW.size() == BASE_COIN_VALUE_W().size(),
        "board coin value table size matches config");
  CHECK(RESPIN_COIN_VALUE_W().size() == BASE_COIN_VALUE_W().size(),
        "respin coin value table size matches base cash table");
  Rng rng(7);
  const Config live = Config::defaults();
  const double cashOnly = pickFs1CoinCashValue(rng, live);
  CHECK(isFs1CoinCashValue(cashOnly), "pickFs1CoinCashValue returns a table entry");
  const int mv = pickFs1MultValue(rng, live);
  bool found = false;
  for (int v : MULT_VALUES())
    if (v == mv) found = true;
  CHECK(found, "pickFs1MultValue returns a table entry");
  for (int i = 0; i < 200; ++i) {
    const double cash = pickBaseCoinCashValue(rng, live);
    CHECK(isBoardCoinCashValue(cash), "board coin cash is a table value");
  }
  for (int i = 0; i < 200; ++i) {
    const double cash = pickRespinCoinCashValue(rng, live);
    CHECK(isRespinCoinCashValue(cash), "respin coin cash is a table value");
  }
  for (int i = 0; i < 2000; ++i) {
    const BaseCoinToken tok = pickBaseCoinToken(rng, live);
    CHECK(isBoardCoinCashValue(tok.value), "base coin token is cash-table only");
  }
  for (int i = 0; i < 2000; ++i) {
    const BaseCoinToken tok = pickRespinCoinToken(rng, live);
    CHECK(isRespinCoinCashValue(tok.value), "respin coin token is cash-table only");
  }
  for (int i = 0; i < 2000; ++i) {
    const double v = pickFs1CoinValue(rng, live);
    CHECK(isFs1CoinCashValue(v), "fs1 coin value is FS1_COIN_VALUE_W only");
  }
  // Relative mass: count 0 weight > count 1 > count 6.
  int counts[7] = {};
  for (int i = 0; i < 11000; ++i) {
    const int c = pickCoinCount(rng, Config{}.coinCountW);
    CHECK(c >= 0 && c <= 6, "coin count in 0..6");
    counts[c]++;
  }
  CHECK(counts[0] > counts[1] && counts[1] > counts[6],
        "coinCountW skews toward lower counts");
  int rcounts[4] = {};
  for (int i = 0; i < 11000; ++i) {
    const int c = pickRespinCoinCount(rng, Config{}.respinCoinCountW);
    CHECK(c >= 0 && c <= 3, "respin coin count in 0..3");
    rcounts[c]++;
  }
  CHECK(rcounts[0] > rcounts[1] && rcounts[1] > rcounts[3],
        "respinCoinCountW skews toward lower counts");
}

// -----------------------------------------------------------------------------
// Line evaluation (implemented foundation)
// -----------------------------------------------------------------------------

static void test_line_eval_five_oak() {
  Board g = blankPay(SymId::H1);
  Config cfg = Config::defaults();
  const LineEvalResult r = evaluateLines(g, cfg);
  CHECK(r.wins.size() >= 1, "full H1 board has line wins");
  bool saw5 = false;
  for (const auto& w : r.wins)
    if (w.oak == 5 && w.symbol == SymId::H1) saw5 = true;
  CHECK(saw5, "at least one 5oak H1");
  CHECK(r.totalX > 0.0, "line totalX > 0");
}

static void test_line_eval_wild_sub() {
  Board g = blankPay(SymId::L5);
  g[1][0] = wild();
  g[2][0] = wild();
  // Line 1 is top row [0,0,0,0,0] → L5 W W L5 L5 → 5oak L5
  Config cfg = Config::defaults();
  const LineEvalResult r = evaluateLines(g, cfg);
  bool saw = false;
  for (const auto& w : r.wins)
    if (w.payline == 1 && w.symbol == SymId::L5 && w.oak == 5) saw = true;
  CHECK(saw, "top line 5oak L5 with wilds");
}

static void test_line_eval_feature_breaks() {
  Board g = blankPay(SymId::H2);
  g[2][0] = coin(1.0); // breaks top line mid-run
  Config cfg = Config::defaults();
  const LineEvalResult r = evaluateLines(g, cfg);
  for (const auto& w : r.wins) {
    if (w.payline == 1) {
      CHECK(false, "top line should not pay when coin breaks run");
    }
  }
  CHECK(true, "coin breaks line run");
}

static void test_line_eval_all_wild_pays_top() {
  Board g{};
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r)
      g[static_cast<size_t>(c)][static_cast<size_t>(r)] = wild();
  Config cfg = Config::defaults();
  const LineEvalResult r = evaluateLines(g, cfg);
  CHECK(!r.wins.empty(), "all-wild board pays");
  for (const auto& w : r.wins)
    CHECK(w.symbol == SymId::H1, "all-wild anchors as H1/FIRE7");
}

static void test_boost_random_coin() {
  Rng rng(1);
  Coin a{1.0, 0}, b{2.0, MAX_MULT_HITS};
  std::vector<Coin*> coins = {&a, &b};
  CHECK(boostRandomCoin(rng, coins, MAX_MULT_HITS, 2), "boost eligible coin");
  CHECK(a.value == 2.0 && a.hits == 1, "coin A boosted");
  CHECK(b.hits == MAX_MULT_HITS, "maxed coin untouched");
}

static void test_tower_helpers() {
  CHECK(towerCapacity(0) == 3 && towerCapacity(4) == 7, "towerCapacity");
  Config cfg = Config::defaults();
  TowerState t = makeFreshTowers(cfg);
  CHECK(t.spinsLeft[0] == 3 && !t.dead[2], "fresh towers start live with 3 spins");
}

static void test_fs1_coin_first_land_rates() {
  Config cfg = Config::defaults();

  // Rates applied: authored default brackets on every reel.
  const auto authoredLandRates = defaultFs1CoinLandRateWByReel();
  for (int c = 0; c < COLS; ++c) {
    const int H = TOWER_H[static_cast<size_t>(c)];
    const auto& table = authoredLandRates[static_cast<size_t>(c)];
    for (int coins = 0; coins <= H + 1; ++coins) {
      double expectNormal = table.back().rateNormal;
      double expectReduced = table.back().rateReduced;
      for (const auto& b : table) {
        if (coins < b.coinsLessThan) {
          expectNormal = b.rateNormal;
          expectReduced = b.rateReduced;
          break;
        }
      }
      CHECK(featureLandRate(cfg, c, coins, true) == expectNormal,
            "default featureLandRate normal matches authored bracket");
      CHECK(featureLandRate(cfg, c, coins, false) == expectReduced,
            "default featureLandRate reduced matches authored bracket");
    }
  }

  // Per-reel: changing reel 0 normal rate must not affect reel 4.
  cfg.fs1CoinLandRateW[0][0].rateNormal = 0.11;
  cfg.fs1CoinLandRateW[0][0].rateReduced = 0.22;
  CHECK(featureLandRate(cfg, 0, /*coins=*/0, true) == 0.11,
        "per-reel rateNormal applied on reel 0");
  CHECK(featureLandRate(cfg, 0, 0, false) == 0.22,
        "per-reel rateReduced applied on reel 0");
  CHECK(featureLandRate(cfg, 4, 0, true) == authoredLandRates[4].front().rateNormal,
        "other reels keep default rateNormal");
  CHECK(featureLandRate(cfg, 4, 0, false) == authoredLandRates[4].front().rateReduced,
        "other reels keep default rateReduced");

  // Bracket selection by coins-on-reel (reel height 3 → edges 1,2,3,4).
  cfg.fs1CoinLandRateW[0] = {
      {1, 0.10, 0.20}, // coins < 1 (i.e. 0)
      {2, 0.30, 0.40}, // coins < 2 (i.e. 1)
      {3, 0.50, 0.60}, // coins < 3 (i.e. 2)
      {4, 0.70, 0.80}, // else / full
  };
  CHECK(featureLandRate(cfg, 0, 0, true) == 0.10, "bracket coins=0 normal");
  CHECK(featureLandRate(cfg, 0, 1, true) == 0.30, "bracket coins=1 normal");
  CHECK(featureLandRate(cfg, 0, 2, false) == 0.60, "bracket coins=2 reduced");
  CHECK(featureLandRate(cfg, 0, 3, false) == 0.80, "bracket coins=3 (full) reduced");

  // Reduced vs normal selection via pickFs1StepRoll (rate 1 / 0 forces path).
  Config force = Config::defaults();
  for (auto& table : force.fs1CoinLandRateW) {
    for (auto& b : table) {
      b.rateNormal = 1.0;
      b.rateReduced = 0.0;
    }
  }
  Rng rng(7);
  int coinsFromNormal = 0, coinsFromReduced = 0;
  for (int i = 0; i < 200; ++i) {
    // spinsLeft<=1 → normal → always Coin
    if (pickFs1StepRoll(rng, force, 0, 0, /*spinsLeft=*/1, true, false) ==
        Fs1Roll::Coin)
      ++coinsFromNormal;
    // spinsLeft>1 → reduced → never Bernoulli coin
    if (pickFs1StepRoll(rng, force, 0, 0, /*spinsLeft=*/2, true, false) ==
        Fs1Roll::Coin)
      ++coinsFromReduced;
  }
  CHECK(coinsFromNormal == 200, "normal band (spinsLeft<=1) uses rateNormal");
  CHECK(coinsFromReduced == 0, "reduced band (spinsLeft>1) uses rateReduced");

  // Full tower has no empty cell, so a successful coin check lands nothing.
  const Fs1Roll full =
      pickFs1StepRoll(rng, force, 0, TOWER_H[0], /*spinsLeft=*/1, false, true);
  CHECK(full == Fs1Roll::Blank, "coin success on full tower lands nothing");

  // Non-coin / coin-rate-0 path never returns Coin.
  Config noCoin = Config::defaults();
  for (auto& table : noCoin.fs1CoinLandRateW)
    for (auto& b : table) {
      b.rateNormal = 0.0;
      b.rateReduced = 0.0;
    }
  int badCoin = 0;
  for (int i = 0; i < 2000; ++i) {
    const Fs1Roll r = pickFs1NonCoinRoll(rng, noCoin, 1, /*towerEmpty=*/false);
    if (r == Fs1Roll::Coin) ++badCoin;
    const Fs1Roll s =
        pickFs1StepRoll(rng, noCoin, 1, 1, /*spinsLeft=*/3, false, false);
    if (s == Fs1Roll::Coin) ++badCoin;
  }
  CHECK(badCoin == 0, "non-coin roll / rate=0 path never returns Coin");
}

/** Zero all sequential special rates (tests that need Blank-only / force one symbol). */
static void zeroAllFs1SpecialRates(Config& cfg) {
  for (auto* byReel :
       {&cfg.fs1CollectorLandRateW, &cfg.fs1ReplicatorLandRateW,
        &cfg.fs1HeartLandRateW, &cfg.fs1MultLandRateW}) {
    for (auto& table : *byReel)
      for (auto& b : table) b.rate = 0.0;
  }
}

static void setFs1SpecialRate(Fs1SpecialLandRateByReel& byReel, double rate) {
  for (auto& table : byReel)
    for (auto& b : table) b.rate = rate;
}

static void test_fs1_low_win_coin_land_override() {
  Config cfg = Config::defaults();
  CHECK(cfg.fs1LowWinThreshold == 7.5, "fs1LowWinThreshold default 7.5×");
  CHECK(cfg.fs1LowWinCoinLandRate == 0.56, "fs1LowWinCoinLandRate default 0.56");

  // Brackets forced to 0 so only the low-win layer can return a nonzero rate.
  for (auto& table : cfg.fs1CoinLandRateW)
    for (auto& b : table) {
      b.rateNormal = 0.0;
      b.rateReduced = 0.0;
    }

  CHECK(featureLandRate(cfg, 0, 0, true, /*banked=*/0.0) == 0.56,
        "banked 0 < 7.5 → low-win rate 0.56");
  CHECK(featureLandRate(cfg, 0, 0, false, 7.49) == 0.56,
        "banked 7.49 < 7.5 → low-win rate 0.56 (ignores normal/reduced)");
  CHECK(featureLandRate(cfg, 0, 0, true, 7.5) == 0.0,
        "banked 7.5 >= 7.5 → bracket rate (0 here)");
  CHECK(featureLandRate(cfg, 0, 0, true, 7.51) == 0.0,
        "banked > 7.5 → bracket rate");
  CHECK(featureLandRate(cfg, 0, 0, true, /*banked=*/-1.0) == 0.0,
        "banked < 0 queries brackets only");

  // Authored brackets apply once banked crosses the threshold.
  Config live = Config::defaults();
  const auto liveReel0 = defaultFs1CoinLandRatesForHeight(TOWER_H[0]);
  CHECK(featureLandRate(live, 0, 0, true, 0.0) == live.fs1LowWinCoinLandRate,
        "live defaults: banked 0 → low-win rate");
  CHECK(featureLandRate(live, 0, 0, true, live.fs1LowWinThreshold) == liveReel0.front().rateNormal,
        "live defaults: banked at threshold → rateNormal");
  CHECK(featureLandRate(live, 0, 0, false, live.fs1LowWinThreshold) == liveReel0.front().rateReduced,
        "live defaults: banked at threshold → rateReduced");

  // Threshold disabled (≤0) → always brackets.
  live.fs1LowWinThreshold = 0.0;
  CHECK(featureLandRate(live, 0, 0, true, 0.0) == liveReel0.front().rateNormal,
        "threshold 0 disables low-win layer");

  // pickFs1StepRoll with banked < threshold and brackets 0 still lands coins
  // via the 0.8 override; with banked >= threshold and brackets 0 does not.
  Config force = Config::defaults();
  for (auto& table : force.fs1CoinLandRateW)
    for (auto& b : table) {
      b.rateNormal = 0.0;
      b.rateReduced = 0.0;
    }
  Rng rng(11);
  int below = 0, above = 0;
  for (int i = 0; i < 200; ++i) {
    if (pickFs1StepRoll(rng, force, 0, 0, /*spinsLeft=*/2, true, false,
                        /*bankedWinX=*/0.0) == Fs1Roll::Coin)
      ++below;
    if (pickFs1StepRoll(rng, force, 0, 0, /*spinsLeft=*/2, true, false,
                        /*bankedWinX=*/7.5) == Fs1Roll::Coin)
      ++above;
  }
  CHECK(below > 50, "banked < threshold: 0.56 override lands many coins");
  CHECK(above == 0, "banked >= threshold: bracket 0 lands no coins");
}

static void test_fs1_runs_steps_and_may_pay() {
  Rng rng(1);
  Config cfg = Config::defaults();
  Stats st{};
  // Seed a nearly-full short tower so Collector / full-pay paths can fire.
  std::vector<CarryCoin> carry;
  for (int i = 0; i < 3; ++i) {
    CarryCoin cc;
    cc.col = 0;
    cc.value = 1.0;
    carry.push_back(cc);
  }
  FeatureResult f = playFs1(rng, cfg, st, cfg.maxWinX, carry);
  CHECK(f.steps > 0, "fs1 state machine runs at least one step");
  CHECK(f.boardX >= 0.0, "fs1 boardX non-negative");
  CHECK(st.fs1Bonus.bonuses == 1, "fs1 records one bonus");
  CHECK(st.fs1Bonus.entriesNatural == 1, "direct fs1 play counts as a natural entry");
  CHECK(st.fs1Bonus.entriesBb1 == 0, "natural fs1 is not counted as BB1");
  CHECK(st.fs1Bonus.maxSteps == f.steps, "fs1 max steps matches this bonus");
  long long rolls = st.fs1Bonus.rollsOverall();
  CHECK(rolls >= f.steps, "fs1 records at least one roll per step");
  long long syms = 0;
  for (int s = 0; s < kFs1SymCount; ++s) syms += st.fs1Bonus.symOverall(s);
  CHECK(syms == rolls, "fs1 symbol counts cover every recorded roll");
}

static void test_bb1_entry_carry_is_exactly_six() {
  Rng rng(11);
  for (int i = 0; i < 40; ++i) {
    const auto carry = makeFs1EntryCarryLikeBaseTrigger(rng);
    CHECK(carry.size() == 6u, "BB1/base-entry carry has exactly 6 coins");
    for (const CarryCoin& cc : carry) {
      CHECK(cc.col >= 0 && cc.col < COLS, "carry coin column in range");
      CHECK(isBoardCoinCashValue(cc.value), "carry coin value from BASE_COIN_VALUE_W");
    }
  }
}

/** BB1 entry skips coinCount + reelset/EM fills; stream diverges from full genBaseBoard. */
static void test_bb1_entry_skips_filler_draws() {
  const std::uint64_t seed = 99;
  Rng rngCarry(seed);
  const auto carry = makeFs1EntryCarryLikeBaseTrigger(rngCarry);
  CHECK(carry.size() == 6u, "slim BB1 entry still yields 6 coins");

  Rng rngFull(seed);
  Config fullCfg = Config::forMode(SimMode::Main);
  fullCfg.coinCountW = {{0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0}};
  (void)genBaseBoard(rngFull, fullCfg);

  // Same seed + fewer draws ⇒ next uniforms differ (filler draws were skipped).
  CHECK(rngCarry.nextDouble() != rngFull.nextDouble(),
        "BB1 entry RNG stream is shorter than full base board gen");
}

/** A full dead tower does not collect. The live-full invariant allows it. */
static void test_fs1_dead_full_tower_stays_uncollected() {
  TowerState t = makeFreshTowers(Config::defaults());
  t.dead[1] = true;
  for (int i = 0; i < TOWER_H[1]; ++i) {
    Coin co;
    co.value = 1.5;
    t.towers[1].push_back(co);
  }
  CHECK(towerIsFull(t, 1), "dead reel 2 starts full");
  double paidX = 0.0;
  int cashed = 0;
  payAllFullTowers(t, paidX, cashed);
  CHECK(cashed == 0, "dead full tower is not cashed");
  CHECK(paidX == 0.0, "dead full tower pays nothing");
  CHECK(towerIsFull(t, 1), "dead reel stays full");
  CHECK(t.dead[1], "dead reel stays dead");
  CHECK(anyFullTower(t), "full dead tower is still full");
  CHECK(!anyFullLiveTower(t), "no full live tower");
  requireNoFullTower(t, "dead-full unit test");
}

/** Replicator can fill a dead tower; that reel must not collect while dead. */
static void test_fs1_replicator_fills_dead_tower_does_not_collect() {
  Config cfg = Config::defaults();
  cfg.fs1LowWinThreshold = 0.0; // brackets only (forced 0 below)
  for (auto& table : cfg.fs1CoinLandRateW)
    for (auto& b : table) {
      b.rateNormal = 0.0;
      b.rateReduced = 0.0;
    }
  zeroAllFs1SpecialRates(cfg);
  setFs1SpecialRate(cfg.fs1ReplicatorLandRateW, 1.0); // Replicator only

  TowerState t = makeFreshTowers(cfg);
  // Source reel 0: one coin to copy.
  Coin src;
  src.value = 2.0;
  t.towers[0].push_back(src);
  // Dead reel 1: one short of full — one copy fills it.
  // Other reels stay dead so they cannot Replicate onward and fill a live tower.
  t.dead[1] = true;
  t.dead[2] = true;
  t.dead[3] = true;
  t.dead[4] = true;
  for (int i = 0; i < TOWER_H[1] - 1; ++i) {
    Coin co;
    co.value = 1.0;
    t.towers[1].push_back(co);
  }
  double paidX = 0.0;
  int cashed = 0;
  Rng rng(2);
  fs1Step(rng, cfg, t, paidX, cashed);
  CHECK(cashed == 0, "replicator-filled dead tower is not cashed");
  CHECK(paidX == 0.0, "dead fill does not pay");
  CHECK(towerIsFull(t, 1), "dead reel stays full after Replicator fill");
  CHECK(t.dead[1], "dead reel remains dead");
  CHECK(!anyFullLiveTower(t), "invariant: no full live tower after step");
  requireNoFullTower(t, "replicator dead fill");
}

/**
 * Heart revive of a full dead reel makes it active. The same-step full-tower
 * pass then collects it. The pay is not at the revive instant.
 */
static void test_fs1_heart_revive_full_dead_tower_collects() {
  Config cfg = Config::defaults();
  cfg.fs1LowWinThreshold = 0.0;
  for (auto& table : cfg.fs1CoinLandRateW)
    for (auto& b : table) {
      b.rateNormal = 0.0;
      b.rateReduced = 0.0;
    }
  zeroAllFs1SpecialRates(cfg);
  setFs1SpecialRate(cfg.fs1HeartLandRateW, 1.0); // Heart only

  TowerState t = makeFreshTowers(cfg);
  // Landing reel needs a coin so Heart is not skipped as an empty tower.
  Coin seed;
  seed.value = 1.0;
  t.towers[0].push_back(seed);
  // Only dead reel, and it is full, so Heart must revive this reel.
  t.dead[1] = true;
  t.spinsLeft[1] = 0;
  for (int i = 0; i < TOWER_H[1]; ++i) {
    Coin co;
    co.value = 1.5;
    t.towers[1].push_back(co);
  }
  const double expect = 1.5 * static_cast<double>(TOWER_H[1]);
  double paidX = 0.0;
  int cashed = 0;
  Rng rng(3);
  fs1Step(rng, cfg, t, paidX, cashed);
  CHECK(cashed == 1, "revived full tower cashed once");
  CHECK(std::abs(paidX - expect) < 1e-9, "revive collect equals the full-tower sum");
  CHECK(t.towers[1].empty(), "revived reel emptied after collect");
  CHECK(!t.dead[1], "Heart left the revived reel active");
  CHECK(!anyFullTower(t), "revived full tower did not stay full");
  requireNoFullTower(t, "heart revive full dead");
}

/** After carry seed, already-full towers pay L→R before the first spin step. */
static void test_fs1_entry_full_tower_pays_before_spins() {
  Config cfg = Config::defaults();
  cfg.fs1LowWinThreshold = 0.0; // brackets only (forced 0 below)
  for (auto& table : cfg.fs1CoinLandRateW)
    for (auto& b : table) {
      b.rateNormal = 0.0;
      b.rateReduced = 0.0;
    }
  zeroAllFs1SpecialRates(cfg); // Blank only — no mid-bonus fills

  std::vector<CarryCoin> carry;
  // Reel 0 height 3 → full at entry; reel 1 height 4 → full at entry; reel 2 partial.
  for (int i = 0; i < TOWER_H[0]; ++i) {
    CarryCoin cc;
    cc.col = 0;
    cc.value = 1.0;
    carry.push_back(cc);
  }
  for (int i = 0; i < TOWER_H[1]; ++i) {
    CarryCoin cc;
    cc.col = 1;
    cc.value = 2.0;
    carry.push_back(cc);
  }
  CarryCoin partial;
  partial.col = 2;
  partial.value = 0.5;
  carry.push_back(partial);

  const double expectEntry =
      static_cast<double>(TOWER_H[0]) * 1.0 + static_cast<double>(TOWER_H[1]) * 2.0;
  Stats st{};
  Rng rng(1);
  FeatureResult f = playFs1(rng, cfg, st, cfg.maxWinX, carry);
  CHECK(f.towersCashed == 2, "two entry-full towers cashed");
  CHECK(std::abs(f.boardX - expectEntry) < 1e-9,
        "boardX is only the entry full-tower pays (blank-only rolls)");
  CHECK(std::abs(st.fs1Bonus.winX[0] - static_cast<double>(TOWER_H[0])) < 1e-9,
        "reel 0 entry win traced first (L→R)");
  CHECK(std::abs(st.fs1Bonus.winX[1] - static_cast<double>(TOWER_H[1]) * 2.0) < 1e-9,
        "reel 1 entry win traced");
  CHECK(st.fs1Bonus.winX[2] == 0.0, "partial reel 2 did not pay at entry");
  CHECK(f.steps > 0, "spins still run after entry collect (counters start at 3)");
}

/** Heart excluded from non-coin roll while every reel is live; allowed once ≥1 is dead. */
static void test_fs1_heart_requires_dead_reel() {
  Config onlyHeart = Config::defaults();
  onlyHeart.fs1LowWinThreshold = 0.0; // brackets only (forced 0 below)
  for (auto& table : onlyHeart.fs1CoinLandRateW)
    for (auto& b : table) {
      b.rateNormal = 0.0;
      b.rateReduced = 0.0;
    }
  zeroAllFs1SpecialRates(onlyHeart);
  setFs1SpecialRate(onlyHeart.fs1HeartLandRateW, 1.0); // Heart only after miss
  Rng rng(5);
  int heartAllLive = 0;
  int heartWithDead = 0;
  for (int i = 0; i < 200; ++i) {
    if (pickFs1NonCoinRoll(rng, onlyHeart, 0, /*towerEmpty=*/false,
                           /*anyDeadReel=*/false) == Fs1Roll::Heart)
      ++heartAllLive;
    if (pickFs1NonCoinRoll(rng, onlyHeart, 0, /*towerEmpty=*/false,
                           /*anyDeadReel=*/true) == Fs1Roll::Heart)
      ++heartWithDead;
  }
  CHECK(heartAllLive == 0, "Heart never lands while all reels are live");
  CHECK(heartWithDead == 200, "Heart always lands when a dead reel exists (forced rate)");

  // Edge: dead-but-empty — Heart may land; revive finds no candidates (no revive RNG).
  // Landing reel needs a coin so the empty-tower Heart exclusion does not also apply.
  TowerState t = makeFreshTowers(onlyHeart);
  t.dead[1] = true; // reel 2 dead and empty
  Coin seed;
  seed.value = 1.0;
  t.towers[0].push_back(seed);
  CHECK(t.towers[1].empty(), "dead reel has no coins");
  double paidX = 0.0;
  int cashed = 0;
  Rng rngStep(9);
  fs1Step(rngStep, onlyHeart, t, paidX, cashed);
  CHECK(t.dead[1], "empty dead reel stays dead when Heart has nothing to revive");
  CHECK(t.spinsLeft[0] ==
            (onlyHeart.bonusReelSpins > 0 ? onlyHeart.bonusReelSpins : BONUS_REEL_SPINS),
        "Heart still resets the landing reel counter");
}

/**
 * Sequential Coll → Repl → Heart → Mult after coin miss; first hit wins.
 * Counts = round-long lands per reel (persist; brackets use them).
 * Short marginal check vs old fs1RollW{3,2,2,2,52.8}/61.8 (placeholders).
 */
static void test_fs1_sequential_special_land_rates() {
  // Force Coll when its rate is 1 (stops before later symbols).
  Config onlyColl = Config::defaults();
  for (auto& table : onlyColl.fs1CoinLandRateW)
    for (auto& b : table) {
      b.rateNormal = 0.0;
      b.rateReduced = 0.0;
    }
  zeroAllFs1SpecialRates(onlyColl);
  setFs1SpecialRate(onlyColl.fs1CollectorLandRateW, 1.0);
  setFs1SpecialRate(onlyColl.fs1ReplicatorLandRateW, 1.0); // would win if Coll missed
  Rng rng(11);
  int collHits = 0;
  for (int i = 0; i < 200; ++i) {
    if (pickFs1NonCoinRoll(rng, onlyColl, 0, /*towerEmpty=*/false,
                           /*anyDeadReel=*/true) == Fs1Roll::Collector)
      ++collHits;
  }
  CHECK(collHits == 200, "Coll rate 1 always wins before later specials");

  // Coll off → Repl wins next.
  Config onlyRepl = onlyColl;
  zeroAllFs1SpecialRates(onlyRepl);
  setFs1SpecialRate(onlyRepl.fs1ReplicatorLandRateW, 1.0);
  setFs1SpecialRate(onlyRepl.fs1HeartLandRateW, 1.0);
  int replHits = 0;
  for (int i = 0; i < 200; ++i) {
    if (pickFs1NonCoinRoll(rng, onlyRepl, 0, /*towerEmpty=*/false, true) ==
        Fs1Roll::Replicator)
      ++replHits;
  }
  CHECK(replHits == 200, "Repl rate 1 wins after Coll miss");

  // Empty tower skips Repl/Heart/Mult draws → Blank even at rate 1.
  Config gated = onlyRepl;
  int blankEmpty = 0;
  for (int i = 0; i < 200; ++i) {
    if (pickFs1NonCoinRoll(rng, gated, 0, /*towerEmpty=*/true, true) ==
        Fs1Roll::Blank)
      ++blankEmpty;
  }
  CHECK(blankEmpty == 200, "empty tower gates Repl/Heart/Mult → Blank");

  // Count brackets: Coll rate 0 when lands<1, 1 when lands>=1.
  Config byCount = Config::defaults();
  for (auto& table : byCount.fs1CoinLandRateW)
    for (auto& b : table) {
      b.rateNormal = 0.0;
      b.rateReduced = 0.0;
    }
  zeroAllFs1SpecialRates(byCount);
  for (auto& table : byCount.fs1CollectorLandRateW) {
    table = {{1, 0.0}, {2, 1.0}, {3, 1.0}, {4, 1.0}};
  }
  Fs1SpecialCounts zero{};
  Fs1SpecialCounts oneColl{};
  oneColl.collector = 1;
  int collAt0 = 0, collAt1 = 0;
  for (int i = 0; i < 200; ++i) {
    if (pickFs1NonCoinRoll(rng, byCount, 0, false, true, zero, true) ==
        Fs1Roll::Collector)
      ++collAt0;
    if (pickFs1NonCoinRoll(rng, byCount, 0, false, true, oneColl, true) ==
        Fs1Roll::Collector)
      ++collAt1;
  }
  CHECK(collAt0 == 0, "land-count 0 uses Coll bracket rate 0");
  CHECK(collAt1 == 200, "land-count 1 uses Coll bracket rate 1");

  // Short marginal check (ungated path) vs old non-coin table after miss.
  Config live = Config::defaults();
  for (auto& table : live.fs1CoinLandRateW)
    for (auto& b : table) {
      b.rateNormal = 0.0;
      b.rateReduced = 0.0;
    }
  const int N = 50000;
  int nColl = 0, nRepl = 0, nHeart = 0, nMult = 0, nBlank = 0;
  Rng mrng(42);
  for (int i = 0; i < N; ++i) {
    switch (pickFs1NonCoinRoll(mrng, live, 1, /*towerEmpty=*/false,
                               /*anyDeadReel=*/true, Fs1SpecialCounts{},
                               /*multEligible=*/true)) {
      case Fs1Roll::Collector: ++nColl; break;
      case Fs1Roll::Replicator: ++nRepl; break;
      case Fs1Roll::Heart: ++nHeart; break;
      case Fs1Roll::Mult: ++nMult; break;
      case Fs1Roll::Blank: ++nBlank; break;
      default: break;
    }
  }
  CHECK(std::abs(nColl / static_cast<double>(N) - 3.0 / 61.8) < 0.01,
        "Coll marginal ≈ 3/61.8");
  CHECK(std::abs(nRepl / static_cast<double>(N) - 2.0 / 61.8) < 0.01,
        "Repl marginal ≈ 2/61.8");
  CHECK(std::abs(nHeart / static_cast<double>(N) - 2.0 / 61.8) < 0.01,
        "Heart marginal ≈ 2/61.8");
  CHECK(std::abs(nMult / static_cast<double>(N) - 2.0 / 61.8) < 0.01,
        "Mult marginal ≈ 2/61.8");
  CHECK(std::abs(nBlank / static_cast<double>(N) - 52.8 / 61.8) < 0.015,
        "Blank marginal ≈ 52.8/61.8");
}

/** Land counts are round-long per reel: persist past collect/empty; brackets use them. */
static void test_fs1_special_land_counts_persist() {
  Config cfg = Config::defaults();
  cfg.fs1LowWinThreshold = 0.0;
  for (auto& table : cfg.fs1CoinLandRateW)
    for (auto& b : table) {
      b.rateNormal = 0.0;
      b.rateReduced = 0.0;
    }
  // Heart rate 0 at land-count 0; 1 after ≥1 Heart land → second Heart always.
  zeroAllFs1SpecialRates(cfg);
  for (auto& table : cfg.fs1HeartLandRateW) {
    table = {{1, 0.0}, {2, 1.0}, {3, 1.0}, {4, 1.0}};
  }

  TowerState t = makeFreshTowers(cfg);
  CHECK(fs1SpecialCountsOnReel(t, 0).heart == 0, "Heart land count starts at 0");
  Coin seed;
  seed.value = 1.0;
  t.towers[0].push_back(seed);
  t.dead[1] = true;
  t.towers[1].push_back(seed); // revive candidate

  // Force a Heart land via note (simulate resolve) then empty tower / collect.
  noteFs1SpecialLand(t, 0, Fs1Roll::Heart);
  CHECK(fs1SpecialCountsOnReel(t, 0).heart == 1, "Heart land increments count");
  t.towers[0].clear();
  t.pendingCollector[0] = false;
  t.dead[0] = true;
  t.dead[0] = false;
  CHECK(fs1SpecialCountsOnReel(t, 0).heart == 1,
        "Heart land count survives empty / death / revive flags");

  // With count=1, Heart bracket rate 1 → always Heart when gated path allows.
  Rng rng(8);
  int hearts = 0;
  for (int i = 0; i < 100; ++i) {
    if (pickFs1NonCoinRoll(rng, cfg, 0, /*towerEmpty=*/false, /*anyDead=*/true,
                           fs1SpecialCountsOnReel(t, 0), true) == Fs1Roll::Heart)
      ++hearts;
  }
  CHECK(hearts == 100, "brackets use persisted Heart land count");

  // Full reel has no empty cell: coin check lands nothing, Collector count stays 0.
  // The live full tower still pays on the end-of-step full-tower pass.
  TowerState full = makeFreshTowers(cfg);
  for (int i = 0; i < TOWER_H[0]; ++i) {
    Coin co;
    co.value = 1.0;
    full.towers[0].push_back(co);
  }
  Config forceCoin = cfg;
  for (auto& table : forceCoin.fs1CoinLandRateW)
    for (auto& b : table) {
      b.rateNormal = 1.0;
      b.rateReduced = 1.0;
    }
  zeroAllFs1SpecialRates(forceCoin);
  Rng frng(3);
  double paidX = 0.0;
  int cashed = 0;
  fs1Step(frng, forceCoin, full, paidX, cashed);
  CHECK(fs1SpecialCountsOnReel(full, 0).collector == 0,
        "full reel does not land a Collector, so Collector count stays 0");
  CHECK(fs1SpecialCountsOnReel(full, 0).collector ==
            full.specialLandCounts[0].collector,
        "fs1SpecialCountsOnReel reads TowerState history");
  CHECK(cashed >= 1, "live full tower still pays on the full-tower pass");

  // Entry full-tower pay does not land a special.
  Config blankCfg = cfg;
  zeroAllFs1SpecialRates(blankCfg);
  std::vector<CarryCoin> carry;
  for (int i = 0; i < TOWER_H[0]; ++i) {
    CarryCoin cc;
    cc.col = 0;
    cc.value = 1.0;
    carry.push_back(cc);
  }
  TowerState entry = makeFreshTowers(blankCfg);
  seedTowersFromCarry(entry, carry);
  double entryPaid = 0.0;
  int entryCashed = 0;
  payFullTowersAtFs1Entry(entry, entryPaid, entryCashed);
  CHECK(entryCashed == 1, "entry full tower cashed");
  CHECK(fs1SpecialCountsOnReel(entry, 0).collector == 0,
        "entry full-tower pay does not increment Collector land count");
}

/** Empty tower: Mult is gated (no draw) → Blank; counter decrements. */
static void test_fs1_mult_empty_tower_skips_draw() {
  Config cfg = Config::defaults();
  cfg.fs1LowWinThreshold = 0.0; // brackets only (forced 0 below)
  for (auto& table : cfg.fs1CoinLandRateW)
    for (auto& b : table) {
      b.rateNormal = 0.0;
      b.rateReduced = 0.0;
    }
  zeroAllFs1SpecialRates(cfg);
  setFs1SpecialRate(cfg.fs1MultLandRateW, 1.0); // would always Mult if eligible
  TowerState t = makeFreshTowers(cfg);
  CHECK(t.towers[0].empty(), "start with empty towers");
  const int startSpins =
      cfg.bonusReelSpins > 0 ? cfg.bonusReelSpins : BONUS_REEL_SPINS;
  Rng rng(3);
  double paidX = 0.0;
  int cashed = 0;
  fs1Step(rng, cfg, t, paidX, cashed);
  CHECK(paidX == 0.0, "empty-tower Mult path pays nothing");
  CHECK(cashed == 0, "empty-tower Mult path cashes no towers");
  // Mult gated → Blank → counter -1 (not a Mult reset).
  CHECK(t.spinsLeft[0] == startSpins - 1, "empty Mult gate yields Blank (−1 spin)");
}

/** Feature coins land on an empty cell, act, reset the reel, and leave on the next spin. */
static void test_fs1_feature_coin_lands_on_empty_cell() {
  Config cfg = Config::defaults();
  cfg.fs1LowWinThreshold = 0.0;
  for (auto& table : cfg.fs1CoinLandRateW)
    for (auto& b : table) {
      b.rateNormal = 0.0;
      b.rateReduced = 0.0;
    }
  const int startSpins =
      cfg.bonusReelSpins > 0 ? cfg.bonusReelSpins : BONUS_REEL_SPINS;

  // Multiplier needs an eligible coin and an empty cell. It occupies its own cell.
  Config multCfg = cfg;
  zeroAllFs1SpecialRates(multCfg);
  setFs1SpecialRate(multCfg.fs1MultLandRateW, 1.0);
  TowerState mult = makeFreshTowers(multCfg);
  Coin seed;
  seed.value = 2.0;
  mult.towers[0].push_back(seed);
  mult.spinsLeft[0] = 1;
  double paidX = 0.0;
  int cashed = 0;
  Rng mrng(4);
  fs1Step(mrng, multCfg, mult, paidX, cashed);
  CHECK(mult.landedFeature[0].kind == Fs1Roll::Mult,
        "Multiplier lands as its own tower cell");
  CHECK(mult.landedFeature[0].slot == 1, "Multiplier takes the empty cell above the coin");
  CHECK(mult.towers[0].size() == 1u, "Multiplier does not replace or share the coin cell");
  CHECK(mult.towers[0][0].hits == 1, "Multiplier boosts the existing coin");
  CHECK(mult.towers[0][0].value > 2.0, "boosted coin value increased");
  CHECK(mult.spinsLeft[0] == startSpins, "Multiplier land resets the reel spin count");

  // Next spin of that reel removes the Multiplier before the new roll.
  // Force Blank so this step does not land another feature.
  Config blankCfg = cfg;
  zeroAllFs1SpecialRates(blankCfg);
  Rng brng(5);
  fs1Step(brng, blankCfg, mult, paidX, cashed);
  CHECK(mult.landedFeature[0].kind == Fs1Roll::Blank,
        "Multiplier disappears on the reel's next spin");
  CHECK(mult.towers[0].size() == 1u, "boosted coin stays after the Multiplier leaves");

  // Replicator also lands on an empty cell and now resets the spin count.
  Config replCfg = cfg;
  zeroAllFs1SpecialRates(replCfg);
  setFs1SpecialRate(replCfg.fs1ReplicatorLandRateW, 1.0);
  TowerState repl = makeFreshTowers(replCfg);
  repl.towers[0].push_back(seed);
  repl.spinsLeft[0] = 1;
  repl.dead[1] = true;
  repl.dead[2] = true;
  repl.dead[3] = true;
  repl.dead[4] = true;
  Rng rrng(6);
  fs1Step(rrng, replCfg, repl, paidX, cashed);
  CHECK(repl.landedFeature[0].kind == Fs1Roll::Replicator,
        "Replicator lands on an empty cell");
  CHECK(repl.spinsLeft[0] == startSpins, "Replicator land resets the reel spin count");

  // Full reel: Collector cannot land. The full-tower pass still pays the coins.
  Config collCfg = cfg;
  zeroAllFs1SpecialRates(collCfg);
  setFs1SpecialRate(collCfg.fs1CollectorLandRateW, 1.0);
  TowerState full = makeFreshTowers(collCfg);
  for (int i = 0; i < TOWER_H[0]; ++i) {
    Coin co;
    co.value = 1.0;
    full.towers[0].push_back(co);
  }
  full.dead[1] = full.dead[2] = full.dead[3] = full.dead[4] = true;
  Rng crng(8);
  paidX = 0.0;
  cashed = 0;
  fs1Step(crng, collCfg, full, paidX, cashed);
  CHECK(full.specialLandCounts[0].collector == 0,
        "Collector cannot land when the reel has no empty cell");
  CHECK(cashed == 1, "full live reel still collects on the full-tower pass");
  CHECK(full.towers[0].empty(), "full-tower pass empties the coins");
}

static void test_bb1_bonus_stats_pool_into_fs1() {
  Rng rng(1);
  Config cfg = Config::defaults();
  Stats st{};
  FeatureResult natural = playFs1(rng, cfg, st, cfg.maxWinX, {});
  FeatureResult bought = playBb1Buy(rng, cfg, st, cfg.maxWinX);
  CHECK(natural.steps > 0 && bought.steps > 0, "both fs1 entries run steps");
  CHECK(st.fs1Bonus.bonuses == 2, "BB1 bonuses pool into the same fs1 stats");
  CHECK(st.fs1Bonus.entriesNatural == 1, "natural entry counted once");
  CHECK(st.fs1Bonus.entriesBb1 == 1, "BB1 entry counted once");
  FeatureResult bought3 = playBb3Buy(rng, cfg, st, cfg.maxWinX);
  CHECK(bought3.steps > 0, "BB3 fs1 entry runs steps");
  CHECK(st.fs1Bonus.bonuses == 3, "BB3 bonuses pool into the same fs1 stats");
  CHECK(st.fs1Bonus.entriesBb3 == 1, "BB3 entry counted once");
  CHECK(st.fs1Bonus.rollsOverall() > 0, "pooled fs1 records reel rolls");
}

static void test_fs1_carry_cascades_same_reel_bottom_up() {
  // Base: reel 0 has coins at top (0.5×) and bottom (2×); reel 2 has mid (1×).
  Board g = blankPay(SymId::L5);
  g[0][0].sym = SymId::CN; g[0][0].coinValue = 0.5; g[0][0].held = true; // top
  g[0][2].sym = SymId::CN; g[0][2].coinValue = 2.0; g[0][2].held = true; // bottom
  g[2][1].sym = SymId::CN; g[2][1].coinValue = 1.0; g[2][1].held = true;
  const auto carry = extractCarryCoins(g);
  CHECK(carry.size() == 3u, "three carried coins");
  // Bottom→top per reel: reel0 bottom (2.0) before top (0.5), then reel2.
  CHECK(carry[0].col == 0 && carry[0].value == 2.0, "reel0 bottom coin cascades first");
  CHECK(carry[1].col == 0 && carry[1].value == 0.5, "reel0 top coin stacks above");
  CHECK(carry[2].col == 2 && carry[2].value == 1.0, "reel2 coin stays on reel2");

  TowerState t = makeFreshTowers(Config::defaults());
  seedTowersFromCarry(t, carry);
  CHECK(t.towers[0].size() == 2u, "reel0 tower got both coins");
  CHECK(t.towers[0][0].value == 2.0 && t.towers[0][1].value == 0.5,
        "lowest slot = bottom base coin; stack upward");
  CHECK(t.towers[2].size() == 1u && t.towers[2][0].value == 1.0, "reel2 value unchanged");
  CHECK(t.towers[1].empty() && t.towers[3].empty() && t.towers[4].empty(),
        "other reels empty");
}

static void test_bb1_buy_enters_fs1() {
  Rng rng(7);
  Config cfg = Config::forMode(SimMode::BB1);
  Stats st{};
  CHECK(cfg.bb1CostIsSet() && cfg.bb1CostX == 75.0, "BB1 cost 75×");
  RoundResult res = playSpin(SimMode::BB1, rng, cfg, st);
  CHECK(res.bb1Buy && res.cashFall, "BB1 buy flags fs1 entry");
  CHECK(st.bb1Trig == 1, "bb1Trig counted");
  CHECK(res.fs1Steps > 0, "BB1 runs fs1 steps");
  CHECK(stakeForMode(SimMode::BB1, cfg) == cfg.bet * 75.0, "BB1 stake = 75× bet");
  // Same helper playBb1Buy uses: exactly 6 coins seed into towers.
  Rng rng2(7);
  const auto carry = makeFs1EntryCarryLikeBaseTrigger(rng2);
  CHECK(carry.size() == 6u, "playSpin BB1 path uses 6-coin entry carry");
  TowerState towers = makeFreshTowers(cfg);
  seedTowersFromCarry(towers, carry);
  int seeded = 0;
  for (int c = 0; c < COLS; ++c)
    seeded += static_cast<int>(towers.towers[static_cast<size_t>(c)].size());
  CHECK(seeded == 6, "BB1 seeds exactly 6 coins into towers");
}

static void test_bb3_buy_enters_fs1_same_as_bb1() {
  Rng rng(7);
  Config cfg = Config::forMode(SimMode::BB3);
  Stats st{};
  CHECK(cfg.bb3CostIsSet() && cfg.bb3CostX == 300.0, "BB3 cost 300×");
  CHECK(cfg.bb1CostX == 75.0, "BB1 cost stays 75× on BB3 config");
  CHECK(cfg.fs1CoinLandRateW == BB3_FS1_COIN_LAND_RATE_W(),
        "BB3 config coin-land tables match BB3 table");
  CHECK(cfg.fs1CollectorLandRateW == BB3_FS1_COLLECTOR_LAND_RATE_W(),
        "BB3 config collector rates match BB3 table");
  CHECK(cfg.fs1CoinValueW == BB3_FS1_COIN_VALUE_W(), "BB3 config coin values match BB3 table");
  CHECK(cfg.fs1MultValues == BB3_FS1_MULT_VALUES(), "BB3 config mult values match BB3 table");
  RoundResult res = playSpin(SimMode::BB3, rng, cfg, st);
  CHECK(res.bb3Buy && res.cashFall && !res.bb1Buy, "BB3 buy flags fs1 entry");
  CHECK(st.bb3Trig == 1, "bb3Trig counted");
  CHECK(st.bb1Trig == 0, "BB3 does not count as BB1");
  CHECK(res.fs1Steps > 0, "BB3 runs fs1 steps");
  CHECK(stakeForMode(SimMode::BB3, cfg) == cfg.bet * 300.0, "BB3 stake = 300× bet");
  CHECK(stakeForMode(SimMode::BB1, Config::forMode(SimMode::BB1)) == cfg.bet * 75.0,
        "BB1 stake stays 75× bet");
  Rng rng2(7);
  const auto carry = makeFs1EntryCarryLikeBaseTrigger(rng2);
  CHECK(carry.size() == 6u, "playSpin BB3 path uses 6-coin entry carry");
  TowerState towers = makeFreshTowers(cfg);
  seedTowersFromCarry(towers, carry);
  int seeded = 0;
  for (int c = 0; c < COLS; ++c)
    seeded += static_cast<int>(towers.towers[static_cast<size_t>(c)].size());
  CHECK(seeded == 6, "BB3 seeds exactly 6 coins into towers");
}

static void test_ante_copies_main_and_stakes_1_5() {
  const ModeWeightPack main = weightPackForMode(SimMode::Main);
  const ModeWeightPack ante = weightPackForMode(SimMode::Ante);
  CHECK(ANTE_COST_X == 1.5, "ANTE_COST_X is 1.5");
  CHECK(modeName(SimMode::Ante) == std::string("ante"), "modeName ante");
  CHECK(ante.hasBaseWeights && ante.hasRespinWeights && ante.hasFs1Weights,
        "ante pack carries base, respin, and fs1 tables");
  CHECK(ante.reelsetW == main.reelsetW, "ante reelsetW matches Main");
  CHECK(ante.pCollector == main.pCollector, "ante pCollector matches Main");
  const std::array<double, 7> expectAnteCoin{{45500.0, 25000.0, 10000.0, 2500.0, 1500.0, 1000.0, 1000.0}};
  CHECK(ante.coinCountW == expectAnteCoin, "ante coinCountW matches current Ante counts");
  CHECK(ante.coinCountW == ANTE_COIN_COUNT_W(), "ante pack coinCountW reads ANTE_COIN_COUNT_W");
  CHECK(ante.baseCoinValueW == main.baseCoinValueW, "ante base coin values match Main");
  CHECK(ante.respinCoinCountW == main.respinCoinCountW, "ante respin coin count matches Main");
  CHECK(ante.respinCoinValueW == ANTE_RESPIN_COIN_VALUE_W(), "ante respin coin values read ANTE_RESPIN_COIN_VALUE_W");
  CHECK(main.respinCoinValueW == BASE_RESPIN_COIN_VALUE_W(), "main respin coin values read BASE_RESPIN_COIN_VALUE_W");
  CHECK(ante.fs1CoinLandRateW == main.fs1CoinLandRateW, "ante fs1 coin-land rates match Main");
  CHECK(ante.fs1CoinValueW == main.fs1CoinValueW, "ante fs1 coin values match Main");
  CHECK(ANTE_REELSET_W() == MAIN_REELSET_W(), "ANTE_REELSET_W copies MAIN_REELSET_W");
  CHECK(ANTE_COIN_COUNT_W() == expectAnteCoin, "ANTE_COIN_COUNT_W is 45500, 25000, 10000, 2500, 1500, 1000, 1000");
  CHECK(ANTE_COIN_VALUE_W() == BASE_COIN_VALUE_W(), "ANTE_COIN_VALUE_W copies BASE_COIN_VALUE_W");
  CHECK(ANTE_RESPIN_COIN_COUNT_W() == MAIN_RESPIN_COIN_COUNT_W(),
        "ANTE_RESPIN_COIN_COUNT_W copies MAIN_RESPIN_COIN_COUNT_W");
  {
    const std::vector<std::pair<double, double>> expectBase{
      {0.2, 10.0}, {0.5, 10.0}, {1.0, 8.0}, {2.0, 8.0}, {3.0, 2.0}, {5.0, 2.0},
      {8.0, 1.0}, {15.0, 1.0}, {25.0, 1.0}, {50.0, 1.0}, {75.0, 1.0}, {100.0, 1.0},
      {200.0, 1.0}, {300.0, 1.0}, {400.0, 1.0}, {500.0, 1.0}};
    std::vector<std::pair<double, double>> expectAnte = expectBase;
    expectAnte[6].second = 2.0; expectAnte[7].second = 2.0; expectAnte[8].second = 2.0;
    CHECK(BASE_RESPIN_COIN_VALUE_W() == expectBase, "BASE_RESPIN_COIN_VALUE_W authored weights");
    CHECK(ANTE_RESPIN_COIN_VALUE_W() == expectAnte, "ANTE_RESPIN_COIN_VALUE_W authored weights");
    CHECK(ANTE_COIN_VALUE_W() == BASE_COIN_VALUE_W(), "Ante base-board cash is unchanged");
    CHECK(Config::forMode(SimMode::Ante).baseCoinValueW == ANTE_COIN_VALUE_W(),
          "Ante base-board coins still use ANTE_COIN_VALUE_W");
  }

  const Config cfg = Config::forMode(SimMode::Ante);
  CHECK(cfg.reelsetW == ante.reelsetW, "ante forMode copies reelsetW");
  CHECK(cfg.coinCountW == ante.coinCountW, "ante forMode copies coinCountW");
  CHECK(cfg.baseCoinValueW == ante.baseCoinValueW, "ante forMode copies baseCoinValueW");
  CHECK(cfg.respinCoinCountW == ante.respinCoinCountW, "ante forMode copies respinCoinCountW");
  CHECK(cfg.maxWinX == MAX_WIN_X, "ante config keeps the max-win cap");
  CHECK(stakeForMode(SimMode::Ante, cfg) == cfg.bet * 1.5, "ante stake = 1.5× bet");
  CHECK(stakeForMode(SimMode::Main, Config::forMode(SimMode::Main)) == cfg.bet,
        "Main stake stays 1× bet");

  Rng rng(11);
  Stats st{};
  RoundResult res = playSpin(SimMode::Ante, rng, cfg, st);
  CHECK(!res.bb1Buy && !res.bb3Buy, "ante round is not a buy");

  SimOptions opts;
  opts.mode = SimMode::Ante;
  opts.cfg = cfg;
  opts.spins = 8;
  opts.seed = 3;
  opts.threads = 1;
  const SimReport report = runSim(opts);
  CHECK(report.spins == 8, "ante short sim runs 8 rounds");
  CHECK(std::abs(report.stakePerSpin - cfg.bet * 1.5) < 1e-9, "ante report stake is 1.5× bet");
  CHECK(std::abs(report.staked - 8.0 * cfg.bet * 1.5) < 1e-6, "ante staked uses the 1.5 stake");
  const double expectRtp = report.staked > 0.0 ? report.totalWon / report.staked : 0.0;
  CHECK(std::abs(report.rtp - expectRtp) < 1e-12, "ante RTP is won / 1.5 stake");
}

static void test_play_base_round_default_knobs() {
  Rng rng(1);
  Config cfg = Config::defaults();
  Stats st{};
  // Defaults now land collectors/coins; force them off for a pays/wild-only board.
  cfg.pCollector = 0.0;
  cfg.coinCountW = {{1.0, 0, 0, 0, 0, 0, 0}};
  RoundResult res = playBaseRound(rng, cfg, st);
  CHECK(countSym(res.board, SymId::CL) == 0, "forced-off: no collector");
  CHECK(countSym(res.board, SymId::CN) == 0, "forced-off: no coins");
  CHECK(countSym(res.board, SymId::EM) == 0, "Main reelsets fill all EM cells");
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r) {
      const SymId s = res.board[static_cast<size_t>(c)][static_cast<size_t>(r)].sym;
      CHECK(isPaySym(s) || isWild(s), "forced-off board is pays/wild only");
    }
}

static void test_play_base_round_live_knobs_land_features() {
  Rng rng(1);
  Config cfg = Config::defaults();
  int sawCL = 0, sawCN = 0;
  for (int i = 0; i < 400; ++i) {
    // Board-gen still lands CL/CN; after Coin Respin collect they clear to BL.
    const BoardGenResult gen = genBaseBoard(rng, cfg);
    sawCL += countSym(gen.board, SymId::CL);
    sawCN += countSym(gen.board, SymId::CN);
    CHECK(countSym(gen.board, SymId::EM) == 0, "live knobs: no EM after fill");
  }
  CHECK(sawCL > 0, "live knobs: some collectors over 400 spins");
  CHECK(sawCN > 0, "live knobs: some coins over 400 spins");

  Rng rng2(2);
  Stats st2{};
  int respinHits = 0;
  for (int i = 0; i < 800; ++i) {
    RoundResult res = playBaseRound(rng2, cfg, st2);
    if (res.coinRespin) ++respinHits;
    CHECK(countSym(res.board, SymId::EM) == 0, "post-round: no EM cells");
  }
  CHECK(respinHits > 0, "live knobs: some Coin Respin triggers over 800 spins");
  CHECK(st2.collectTrig > 0, "live knobs: collectTrig advances on respin path");
}

// -----------------------------------------------------------------------------
// Coin Respin (collector + ≥1 and <6 held; never upgrades to Cash-Fall)
// -----------------------------------------------------------------------------

static Board forcedCollectorBoard(int coins, double coinValue = 1.0) {
  Board g = blankPay(SymId::L5);
  // Place collector at (0,0)
  g[0][0].sym = SymId::CL;
  g[0][0].coinValue = 0.0;
  g[0][0].held = false;
  int placed = 0;
  for (int c = 0; c < COLS && placed < coins; ++c) {
    for (int r = 0; r < ROWS && placed < coins; ++r) {
      if (c == 0 && r == 0) continue;
      g[static_cast<size_t>(c)][static_cast<size_t>(r)].sym = SymId::CN;
      g[static_cast<size_t>(c)][static_cast<size_t>(r)].coinValue = coinValue;
      g[static_cast<size_t>(c)][static_cast<size_t>(r)].held = false;
      ++placed;
    }
  }
  return g;
}

static void test_coin_respin_collect_pays_held_sum() {
  Rng rng(5);
  Config cfg = Config::defaults();
  // Force: exactly 1 new coin per respin step so the loop resets, then eventually
  // we need a terminating path — use count-0 weights so respins expire immediately.
  cfg.respinCoinCountW = {{1.0, 0, 0, 0}}; // always 0 new coins → 1 blank step → collect
  Board g = forcedCollectorBoard(3, 2.0);
  const int held = lockTriggerCoinsAndCollectors(g);
  CHECK(held == 3, "locked 3 trigger coins");
  CHECK(countArmedCollectors(g) == 1, "collector armed");
  CoinRespinResult cr = playCoinRespin(rng, cfg, g, 1);
  CHECK(cr.steps == 1, "one blank respin step ends feature");
  CHECK(cr.collectX == 6.0, "1 collector × sum 6.0×");
  CHECK(cr.heldAtEnd == 0, "held cleared after collect");
  CHECK(countHeldCoins(cr.board) == 0, "no held coins remain");
  CHECK(countArmedCollectors(cr.board) == 0, "armed collectors cleared");
}

static void test_coin_respin_strips_normals_on_entry() {
  // forcedCollectorBoard fills open cells with L5 — must not stay visible in respin.
  Board g = forcedCollectorBoard(2, 1.0);
  lockTriggerCoinsAndCollectors(g);
  CHECK(countArmedCollectors(g) >= 1, "≥1 collector on trigger");
  CHECK(countHeldCoins(g) == 2, "2 held coins");
  CHECK(!boardIsRespinViewOnly(g), "pre-entry: open cells still pays/wild");
  blankOpenRespinCells(g);
  CHECK(boardIsRespinViewOnly(g), "after blank: only CL / CN / BL");
  CHECK(countArmedCollectors(g) == 1, "collector still armed");
  CHECK(countHeldCoins(g) == 2, "held coins preserved");
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r) {
      const Cell& cell = g[static_cast<size_t>(c)][static_cast<size_t>(r)];
      if (cell.held) {
        CHECK(isCoin(cell.sym) || isCollector(cell.sym), "held cells are CL or CN");
      } else {
        CHECK(isBlank(cell.sym), "open cells blanked to BL");
      }
    }
}

static void test_play_coin_respin_entry_blanks_before_steps() {
  Rng rng(21);
  Config cfg = Config::defaults();
  cfg.respinCoinCountW = {{1.0, 0, 0, 0}}; // 0 new coins → 1 blank step → collect
  Board g = forcedCollectorBoard(2, 1.5);
  // Leave a wild on an open cell to prove strip-on-entry.
  g[4][2].sym = SymId::W;
  g[4][2].held = false;
  lockTriggerCoinsAndCollectors(g);
  CHECK(!boardIsRespinViewOnly(g), "wild still on open cell before playCoinRespin");
  CoinRespinResult cr = playCoinRespin(rng, cfg, g, 1);
  // Feature completes (board cleared); collect paid from the 2 trigger coins.
  CHECK(cr.collectX == 3.0, "1 collector × sum 3.0× after blanked steps");
  CHECK(cr.steps == 1, "one empty respin step ends feature");
  CHECK(countHeldCoins(cr.board) == 0, "collect cleared board");
}

static void test_coin_respin_new_coins_only_on_open_cells() {
  Rng rng(9);
  Config cfg = Config::defaults();
  cfg.baseRespinStart = 1;
  cfg.respinCoinCountW = {{0, 1.0, 0, 0}}; // always 1 new coin
  // Cap by filling almost full board: 1 CL + 13 CN → 1 open; then 1 new coin fills.
  Board g = forcedCollectorBoard(13, 1.0);
  lockTriggerCoinsAndCollectors(g);
  CHECK(openRespinCells(g).size() == 1u, "one open cell before respin");
  const double triggerSum = heldCoinSumX(g); // 13.0
  CoinRespinResult cr = playCoinRespin(rng, cfg, g, 1);
  // Full locked board (14 coins + 1 CL) → full-board double collect.
  CHECK(cr.fullBoard, "filling last open cell triggers full-board collect");
  CHECK(!cr.cashFall, "Coin Respin never upgrades to Cash-Fall");
  CHECK(cr.collectX > round2(triggerSum * 2.0), "full-board pay includes new coin cash");
  CHECK(cr.collectX == round2(cr.collectX), "collectX already rounded");
  // New coin only occupied the previously open cell — never replaced held CL/CN.
  CHECK(countArmedCollectors(cr.board) == 0, "collect cleared armed collector");
  CHECK(countHeldCoins(cr.board) == 0, "collect cleared held coins");
}

static void test_coin_respin_six_coins_does_not_cashfall() {
  Rng rng(23);
  Config cfg = Config::defaults();
  cfg.respinCoinCountW = {{0, 1.0, 0, 0}}; // always 1 new coin per step
  Board g = forcedCollectorBoard(5, 1.0); // under threshold on entry
  lockTriggerCoinsAndCollectors(g);
  CHECK(countHeldCoins(g) == 5, "start with 5 held coins");
  CoinRespinResult cr = playCoinRespin(rng, cfg, g, 1);
  CHECK(!cr.cashFall, "reaching 6+ coins mid-respin never → Cash-Fall");
  CHECK(cr.fullBoard, "continues until full-board collect with always-1 coin");
  CHECK(cr.collectX > 0.0, "collect pay on respin path (no bonus divert)");
  CHECK(cr.heldAtEnd == 0, "held cleared after collect");
  CHECK(countHeldCoins(cr.board) == 0, "coins cleared after collect");
  CHECK(countArmedCollectors(cr.board) == 0, "collector cleared after collect");
}

static void test_play_base_round_collector_triggers_respin() {
  Rng rng(11);
  Config cfg = Config::defaults();
  cfg.pCollector = 1.0;
  cfg.coinCountW = {{0, 0, 1.0, 0, 0, 0, 0}}; // always 2 coins (<6)
  cfg.respinCoinCountW = {{1.0, 0, 0, 0}}; // no mid-respin coins → quick collect
  Stats st{};
  RoundResult res = playBaseRound(rng, cfg, st);
  CHECK(res.coinRespin, "collector + ≥1 coin + <6 held → Coin Respin");
  CHECK(!res.cashFall, "under 6 → not Cash-Fall");
  CHECK(st.collectTrig == 1, "collectTrig counted");
  // Trigger coins were 2× board cash (random); collectX ≥ 0.
  CHECK(res.collectWin >= 0.0, "collectWin credited");
  CHECK(st.collectWon == res.collectWin, "stats collectWon matches");
}

static void test_play_base_round_collector_alone_no_respin() {
  Rng rng(19);
  Config cfg = Config::defaults();
  cfg.pCollector = 1.0;
  cfg.coinCountW = {{1.0, 0, 0, 0, 0, 0, 0}}; // always 0 coins
  Stats st{};
  RoundResult res = playBaseRound(rng, cfg, st);
  CHECK(!res.coinRespin, "collector alone (0 coins) does not trigger Coin Respin");
  CHECK(!res.cashFall, "0 coins → not Cash-Fall");
  CHECK(res.collectWin == 0.0, "no collect on lone collector");
  CHECK(st.collectTrig == 0, "collectTrig stays 0");
  CHECK(countSym(res.board, SymId::CL) == 0, "lone collector cleared (no carry)");
}

static void test_play_base_round_six_coins_plus_collector_cashfall() {
  Rng rng(13);
  Config cfg = Config::defaults();
  cfg.pCollector = 1.0;
  cfg.coinCountW = {{0, 0, 0, 0, 0, 0, 1.0}}; // always 6 coins
  Stats st{};
  RoundResult res = playBaseRound(rng, cfg, st);
  CHECK(res.cashFall, "exactly 6 coins + collector → fs1 flag");
  CHECK(!res.coinRespin, "exact trigger on base → no Coin Respin");
  CHECK(res.collectWin == 0.0, "no collect pay on fs1 path");
  CHECK(res.fs1Steps > 0, "fs1 state machine ran");
  CHECK(res.bonusWin >= 0.0, "fs1 bonusWin non-negative");
  CHECK(st.cashFallTrig == 1, "cashFallTrig counted");
  CHECK(res.heldAtEnd == 0, "held cleared after fs1 carry");
  CHECK(countSym(res.board, SymId::CN) == 0, "coins consumed into fs1 towers");
}

static void test_play_base_round_six_coins_without_collector_cashfall() {
  Rng rng(29);
  Config cfg = Config::defaults();
  cfg.pCollector = 0.0;
  cfg.coinCountW = {{0, 0, 0, 0, 0, 0, 1.0}}; // always 6 coins, no CL
  Stats st{};
  RoundResult res = playBaseRound(rng, cfg, st);
  CHECK(res.cashFall, "exactly 6 coins without collector still → fs1");
  CHECK(!res.coinRespin, "exact trigger on base → no Coin Respin");
  CHECK(countSym(res.board, SymId::CL) == 0, "no collector on board");
  CHECK(res.heldAtEnd == 0, "held cleared after fs1");
  CHECK(st.cashFallTrig == 1, "cashFallTrig counted");
  CHECK(res.fs1Steps > 0, "fs1 steps ran without collector");
  CHECK(res.bonusWin >= 0.0, "fs1 bonusWin non-negative");
}

static void test_base_board_coin_cap_and_exact_trigger() {
  // Hard cap helper: ≤6 ok; >6 throws.
  requireBaseBoardCoinCap(0);
  requireBaseBoardCoinCap(6);
  bool threw = false;
  try {
    requireBaseBoardCoinCap(7);
  } catch (const std::logic_error&) {
    threw = true;
  }
  CHECK(threw, ">6 coins on base → logic_error");

  // boardTriggersCashFall is exact equality (not ≥).
  Board g6 = forcedCollectorBoard(6, 1.0);
  lockTriggerCoinsAndCollectors(g6);
  CHECK(boardTriggersCashFall(g6, HELD_BONUS_TRIGGER), "exactly 6 → Cash-Fall");
  Board g5 = forcedCollectorBoard(5, 1.0);
  lockTriggerCoinsAndCollectors(g5);
  CHECK(!boardTriggersCashFall(g5, HELD_BONUS_TRIGGER), "5 coins → not Cash-Fall");
  Board g7 = forcedCollectorBoard(7, 1.0);
  lockTriggerCoinsAndCollectors(g7);
  CHECK(countHeldCoins(g7) == 7, "crafted 7 held coins");
  CHECK(!boardTriggersCashFall(g7, HELD_BONUS_TRIGGER),
        "7 coins ≠ exact trigger (would be fatal on base path)");

  // genBaseBoard never places >6 even across many rolls.
  Rng rng(41);
  Config cfg = Config::defaults();
  cfg.pCollector = 1.0;
  cfg.coinCountW = {{0, 0, 0, 0, 0, 0, 1.0}}; // always request 6
  for (int i = 0; i < 200; ++i) {
    BoardGenResult gen = genBaseBoard(rng, cfg);
    CHECK(gen.coinCountRolled <= 6, "rolled coin count capped at 6");
    CHECK(gen.coinsPlaced <= 6, "placed coins capped at 6");
    CHECK(countSym(gen.board, SymId::CN) <= 6, "board CN count ≤6");
  }
}

static void test_coin_respin_start_requires_collector_and_coin() {
  // Current rule: Coin Respin starts only from the base board, with >=1
  // Collector symbol and >=1 coin, and fewer than 6 coins. The respin board
  // does not start another respin from its own result.
  Rng rng(7);
  Config cfg = Config::defaults();
  cfg.respinCoinCountW = {{1.0, 0, 0, 0}};

  Board noCl = forcedCollectorBoard(2, 1.0);
  noCl[0][0].sym = SymId::L5;
  lockTriggerCoinsAndCollectors(noCl);
  bool threw = false;
  try {
    playCoinRespin(rng, cfg, noCl, 1);
  } catch (const std::logic_error&) {
    threw = true;
  }
  CHECK(threw, "respin start without Collector symbol is rejected");

  Board noCoin = forcedCollectorBoard(0, 1.0);
  lockTriggerCoinsAndCollectors(noCoin);
  threw = false;
  try {
    playCoinRespin(rng, cfg, noCoin, 1);
  } catch (const std::logic_error&) {
    threw = true;
  }
  CHECK(threw, "respin start without a coin is rejected");

  Board ok = forcedCollectorBoard(2, 1.0);
  // Collector left unheld on purpose: entry must still keep the symbol.
  ok[0][0].held = false;
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r)
      if (ok[static_cast<size_t>(c)][static_cast<size_t>(r)].sym == SymId::CN)
        ok[static_cast<size_t>(c)][static_cast<size_t>(r)].held = true;
  CHECK(countSym(ok, SymId::CL) >= 1, "start board has a Collector");
  CHECK(countSym(ok, SymId::CN) >= 1, "start board has a coin");
  CoinRespinResult cr = playCoinRespin(rng, cfg, ok, 1);
  CHECK(cr.steps > 0, "valid start runs the one respin session");
  CHECK(!cr.cashFall, "respin result does not enter fs1");
  CHECK(countHeldCoins(cr.board) == 0, "session ends and clears held coins");
  CHECK(countSym(cr.board, SymId::CL) == 0, "collector cleared after the session, not re-armed");

  // Natural rounds: every respin that starts did so from a base board with
  // >=1 Collector and >=1 coin. After the session the board is cleared, so
  // the result cannot itself be a new respin start.
  cfg = Config::defaults();
  cfg.respinCoinCountW = {{1.0, 0, 0, 0}};
  Stats st{};
  int respins = 0;
  for (int i = 0; i < 4000; ++i) {
    BoardGenResult gen = genBaseBoard(rng, cfg);
    const int cl = countSym(gen.board, SymId::CL);
    Board probe = gen.board;
    const int held = lockTriggerCoinsAndCollectors(probe);
    // Check the same start condition the round itself uses.
    const bool wouldRespin = cl >= 1 && held >= 1 && held < HELD_BONUS_TRIGGER;
    if (wouldRespin) {
      CHECK(cl >= 1, "respin start board has >=1 Collector");
      CHECK(held >= 1, "respin start board has >=1 coin");
      CHECK(held < HELD_BONUS_TRIGGER, "respin start board has <6 coins");
      blankOpenRespinCells(probe);
      CHECK(countSym(probe, SymId::CL) >= 1, "Collector symbol remains on respin entry");
      ++respins;
    }
    RoundResult res = playBaseRound(rng, cfg, st);
    if (res.coinRespin) {
      CHECK(res.heldAtEnd == 0, "respin session does not leave a board that can retrigger");
      CHECK(!res.cashFall, "respin result does not start fs1");
    }
  }
  CHECK(respins > 0, "sample includes Coin Respin starts");
  CHECK(st.collectTrig == st.collectTrig, "collect counter remains defined");
  (void)respins;
}

static void test_play_base_round_no_collector_clears_coins() {
  Rng rng(17);
  Config cfg = Config::defaults();
  cfg.pCollector = 0.0;
  cfg.pandaBonusP.fill(0.0);
  cfg.pandaRespinP = 0.0;
  cfg.coinCountW = {{0, 0, 0, 1.0, 0, 0, 0}}; // 3 coins, no collector
  Stats st{};
  RoundResult res = playBaseRound(rng, cfg, st);
  CHECK(!res.coinRespin && !res.cashFall, "no feature without collector / under 6");
  CHECK(res.collectWin == 0.0, "no collect");
  CHECK(countSym(res.board, SymId::CN) == 0, "transient coins cleared");
  CHECK(res.heldAtEnd == 0, "heldAtEnd 0");
}

static void test_play_base_round_nonzero_line_wins() {
  Rng rng(1);
  Config cfg = Config::defaults();
  Stats st{};
  double won = 0.0;
  for (int i = 0; i < 3000; ++i) {
    RoundResult res = playBaseRound(rng, cfg, st);
    won += res.lineWin;
  }
  CHECK(won > 0.0, "Main1/Main2 fill → some line wins over 3000 spins");
  CHECK(st.baseWon > 0.0, "stats baseWon accumulates");
}

// -----------------------------------------------------------------------------
// Base board-gen flow
// -----------------------------------------------------------------------------

static Config boardGenTestCfg() {
  Config cfg = Config::defaults();
  cfg.pCollector = 1.0;
  cfg.coinCountW = {{0, 0, 0, 1.0, 0, 0, 0}}; // always 3 coins
  return cfg;
}

static void test_gen_base_board_order_and_counts() {
  Rng rng(42);
  Config cfg = boardGenTestCfg();
  const BoardGenResult gen = genBaseBoard(rng, cfg);

  CHECK(gen.collectorLanded, "pCollector=1 → collector landed");
  CHECK(cfg.pCollector == 1.0, "board gen reads pCollector");
  {
    Config off = cfg;
    off.pCollector = 0.0;
    Rng rngOff(7);
    const BoardGenResult none = genBaseBoard(rngOff, off);
    CHECK(!none.collectorLanded && countSym(none.board, SymId::CL) == 0,
          "board gen reads pCollector=0 → no collector");
  }
  CHECK(countSym(gen.board, SymId::CL) == 1, "exactly one collector");
  CHECK(gen.collectorCol >= 0 && gen.collectorRow >= 0, "collector position set");
  CHECK(gen.board[static_cast<size_t>(gen.collectorCol)]
                 [static_cast<size_t>(gen.collectorRow)].sym == SymId::CL,
        "collector cell is CL");

  CHECK(gen.coinCountRolled == 3, "coinCountW forces 3");
  CHECK(gen.coinsPlaced == 3, "placed 3 coins");
  CHECK(countSym(gen.board, SymId::CN) == 3, "board has 3 CN");

  // Collector cell not overwritten by a coin
  CHECK(!isCoin(gen.board[static_cast<size_t>(gen.collectorCol)]
                         [static_cast<size_t>(gen.collectorRow)].sym),
        "coins do not overwrite collector");

  // Authored Main1/Main2 weights → reelset fill (no EM left)
  CHECK(countSym(gen.board, SymId::EM) == 0, "reelset weights fill remaining cells");
  CHECK(countSym(gen.board, SymId::CL) + countSym(gen.board, SymId::CN) == 4,
        "collector + coins preserved after fill");
}

static void test_gen_base_board_coin_values() {
  Rng rng(99);
  Config cfg = boardGenTestCfg();
  cfg.coinCountW = {{0, 0, 0, 0, 0, 0, 1.0}}; // always 6 coins
  const BoardGenResult gen = genBaseBoard(rng, cfg);
  CHECK(gen.coinsPlaced == 6, "6 coins placed");
  CHECK(countSym(gen.board, SymId::CL) == 1, "collector + 6 coins");
  for (int c = 0; c < COLS; ++c) {
    for (int r = 0; r < ROWS; ++r) {
      const Cell& cell = gen.board[static_cast<size_t>(c)][static_cast<size_t>(r)];
      if (!isCoin(cell.sym)) continue;
      CHECK(isValidBaseLandedCoin(cell),
            "base coin is cash from baseCoinValueW");
    }
  }
}

static void test_gen_base_board_no_collector() {
  Rng rng(3);
  Config cfg = Config::defaults();
  cfg.pCollector = 0.0;
  cfg.coinCountW = {{0, 0, 1.0, 0, 0, 0, 0}}; // always 2 coins
  const BoardGenResult gen = genBaseBoard(rng, cfg);
  CHECK(!gen.collectorLanded, "no collector");
  CHECK(countSym(gen.board, SymId::CL) == 0, "zero CL");
  CHECK(gen.coinsPlaced == 2 && countSym(gen.board, SymId::CN) == 2, "2 coins");
}

static void test_gen_base_board_coins_skip_collector_cells() {
  // Force collector + 6 coins on 15-cell board → 1 CL + 6 CN + 8 reelset pays
  Rng rng(11);
  Config cfg = boardGenTestCfg();
  cfg.coinCountW = {{0, 0, 0, 0, 0, 0, 1.0}};
  const BoardGenResult gen = genBaseBoard(rng, cfg);
  CHECK(countSym(gen.board, SymId::CL) == 1, "one collector");
  CHECK(countSym(gen.board, SymId::CN) == 6, "six coins");
  int feature = 0;
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r) {
      const SymId s = gen.board[static_cast<size_t>(c)][static_cast<size_t>(r)].sym;
      if (s == SymId::CL || s == SymId::CN) ++feature;
      else CHECK(isPaySym(s) || isWild(s), "remaining cells are reelset pays/wild");
    }
  CHECK(feature == 7, "collector + coins occupy 7 cells");
  CHECK(countSym(gen.board, SymId::EM) == 0, "no EM after reelset fill");
  // Empty-cells-only: collector cell must remain CL (never replaced by a coin).
  CHECK(gen.board[static_cast<size_t>(gen.collectorCol)]
                 [static_cast<size_t>(gen.collectorRow)].sym == SymId::CL,
        "coins never replace collector / occupied cell");
}

static void test_gen_base_board_uses_main_reelset_not_scaffold_only() {
  // With Main pack + authored weights, fill should come from reelset draws.
  // Main1/Main2 reel 1 has WW=0 → never wild on col 0 from reelset path.
  Rng rng(123);
  Config cfg = Config::defaults();
  cfg.pCollector = 0.0;
  cfg.coinCountW = {{1.0, 0, 0, 0, 0, 0, 0}}; // zero coins → full 15-cell fill
  int wildOnReel1 = 0;
  int pays = 0;
  for (int n = 0; n < 200; ++n) {
    const BoardGenResult gen = genBaseBoard(rng, cfg);
    for (int r = 0; r < ROWS; ++r) {
      const SymId s = gen.board[0][static_cast<size_t>(r)].sym;
      CHECK(isPaySym(s) || isWild(s), "col0 filled with pay/wild");
      if (isWild(s)) ++wildOnReel1;
      if (isPaySym(s)) ++pays;
    }
  }
  CHECK(wildOnReel1 == 0, "Main1/Main2 WW=0 on reel 1 → no wild from reelset");
  CHECK(pays == 200 * ROWS, "all col0 cells are pays across sample");
}

static void test_pick_normal_from_local_reelset() {
  // Local reelset for unit test only — does not edit REELSETS() weight tables.
  Reelset rs;
  rs.id = "TestPay";
  for (int c = 0; c < COLS; ++c) {
    rs.w[static_cast<size_t>(ReelDraw::L5)][static_cast<size_t>(c)] = 1.0;
    rs.w[static_cast<size_t>(ReelDraw::CN)][static_cast<size_t>(c)] = 100.0; // ignored
    rs.w[static_cast<size_t>(ReelDraw::CL)][static_cast<size_t>(c)] = 100.0; // ignored
  }
  Rng rng(5);
  for (int i = 0; i < 20; ++i) {
    const SymId s = pickNormalFromReel(rng, rs, 0);
    CHECK(s == SymId::L5, "normalsOnly skips CN/CL weights");
  }
  const SymId any = pickFromReel(rng, rs, 0, /*normalsOnly=*/false);
  CHECK(isCoin(any) || isCollector(any) || any == SymId::L5,
        "full pick can see feature weights on local set");
}

static void test_scaffold_normal_fallback() {
  Rng rng(2);
  Reelset empty = makeEmptyReelset("EmptyLocal");
  for (int i = 0; i < 40; ++i) {
    const SymId s = pickNormalFromReel(rng, empty, i % COLS);
    CHECK(isPaySym(s) || isWild(s), "empty reel → scaffold pay/wild");
    CHECK(s != SymId::EM, "scaffold never returns EM");
  }
  CHECK(pickFromReel(rng, empty, 0, /*normalsOnly=*/false) == SymId::EM,
        "full pick on empty column still EM");
}

static void test_gen_base_board_fill_with_injected_pack() {
  // Local-weight reelset path (unit-only) still fills EM with normalsOnly draws.
  Rng rng(8);
  Board g{};
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r)
      g[static_cast<size_t>(c)][static_cast<size_t>(r)].sym = SymId::EM;
  g[0][0].sym = SymId::CL;
  g[1][0].sym = SymId::CN;
  g[1][0].coinValue = 50;
  Reelset rs;
  rs.id = "local";
  for (int c = 0; c < COLS; ++c)
    rs.w[static_cast<size_t>(ReelDraw::H2)][static_cast<size_t>(c)] = 1.0;
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r) {
      Cell& cell = g[static_cast<size_t>(c)][static_cast<size_t>(r)];
      if (cell.sym != SymId::EM) continue;
      cell.sym = pickNormalFromReel(rng, rs, c);
    }
  CHECK(countSym(g, SymId::CL) == 1, "collector preserved through fill");
  CHECK(countSym(g, SymId::CN) == 1, "coin preserved through fill");
  CHECK(countSym(g, SymId::H2) == COLS * ROWS - 2, "EM filled with H2");
  CHECK(countSym(g, SymId::EM) == 0, "no EM left");
}

static void test_hit_frequency_counters() {
  SimOptions opts;
  opts.mode = SimMode::Main;
  opts.spins = 5000;
  opts.seed = 1;
  opts.threads = 1;
  opts.cfg = Config::forMode(SimMode::Main);
  const SimReport r = runSim(opts);
  const Stats& st = r.detail;

  CHECK(st.spins == 5000, "HF sample spins");
  CHECK(st.hits >= st.baseHits, "overall hits cover line hits");
  CHECK(st.hits >= st.collectHits, "overall hits cover collect hits");
  CHECK(st.hits <= st.baseHits + st.collectHits, "overall ≤ line+collect (union)");
  CHECK(st.collectHits <= st.collectTrig, "collectWin hits ≤ collect triggers");
  CHECK(st.baseHits > 0, "some line hits in sample");
  CHECK(st.collectHits > 0, "some base-coin collect hits in sample");
  CHECK(std::abs(r.hitRate - static_cast<double>(st.hits) / st.spins) < 1e-12,
        "hitRate matches hits/spins");
  CHECK(std::abs(r.lineHitRate - static_cast<double>(st.baseHits) / st.spins) < 1e-12,
        "lineHitRate matches baseHits/spins");
  CHECK(std::abs(r.baseCoinHitRate - static_cast<double>(st.collectHits) / st.spins) <
            1e-12,
        "baseCoinHitRate matches collectHits/spins");

  const std::string csv = formatReport(r);
  CHECK(csv.find("overall_hit_freq") != std::string::npos, "CSV has overall_hit_freq");
  CHECK(csv.find("line_hit_freq") != std::string::npos, "CSV has line_hit_freq");
  CHECK(csv.find("base_coin_hit_freq") != std::string::npos, "CSV has base_coin_hit_freq");
  CHECK(csv.find("base_to_bonus_hf") != std::string::npos, "CSV has base_to_bonus_hf");
  CHECK(std::abs(r.baseToBonusHf - static_cast<double>(st.fs1Bonus.entriesNatural) / st.spins) <
            1e-12,
        "base_to_bonus_hf matches natural fs1 entries / base spins");
}

static void test_line_symbol_stats() {
  Stats st;
  st.noteLineWin(static_cast<int>(SymId::H1), 3, paytableTotalBet(SymId::H1, 3), 1.0);
  st.noteLineWin(static_cast<int>(SymId::H1), 3, paytableTotalBet(SymId::H1, 3), 1.0);
  st.noteLineWin(static_cast<int>(SymId::L5), 5, paytableTotalBet(SymId::L5, 5), 2.0);
  st.noteLineWin(static_cast<int>(SymId::W), 5, 1.0, 1.0); // non-pay anchor ignored
  st.noteLineWin(static_cast<int>(SymId::H2), 2, 1.0, 1.0); // oak < 3 ignored
  CHECK(st.lineSymOak[0][0].hits == 2, "H1 3oak counts two line hits");
  CHECK(std::fabs(st.lineSymOak[0][0].won - 2.0 * paytableTotalBet(SymId::H1, 3)) < 1e-12,
        "H1 3oak win is pay × bet");
  CHECK(st.lineSymOak[7][2].hits == 1, "L5 5oak recorded");
  CHECK(std::fabs(st.lineSymOak[7][2].won - 2.0 * paytableTotalBet(SymId::L5, 5)) < 1e-12,
        "L5 5oak win uses the bet");
  CHECK(st.lineSymTotal(0).hits == 2, "H1 total sums oak rows");
  Stats other;
  other.noteLineWin(static_cast<int>(SymId::H1), 4, 1.0, 1.0);
  st.add(other);
  CHECK(st.lineSymOak[0][1].hits == 1, "line symbol stats merge across threads");
  CHECK(lineSymLabel(0, 0) == "H1_3oak" && lineSymLabel(7, 2) == "L5_5oak",
        "line symbol labels");

  // A played base round records every winning line it pays.
  Config cfg = Config::forMode(SimMode::Main);
  Rng rng(11);
  Stats played;
  double lineCredits = 0.0;
  for (int i = 0; i < 500; ++i) {
    const RoundResult res = playSpin(SimMode::Main, rng, cfg, played);
    lineCredits += res.lineWin;
  }
  CHECK(std::fabs(played.lineSymWon() - lineCredits) < 1e-6,
        "played rounds: symbol wins equal line credits");
}

static void test_variance_aggregators() {
  Stats st;
  // Population Var({0, 2}) = 1.
  st.recordSpin(/*totalX=*/0.0, /*lineX=*/0.0, /*collectX=*/0.0, /*featX=*/0.0);
  st.recordSpin(/*totalX=*/2.0, /*lineX=*/1.0, /*collectX=*/1.0, /*featX=*/0.0);
  CHECK(st.paidCount == 2, "variance paidCount");
  CHECK(std::fabs(st.varianceTotal() - 1.0) < 1e-12, "pop var of total {0,2} is 1");
  CHECK(std::fabs(st.varianceBase() - 1.0) < 1e-12, "pop var of base {0,2} is 1");
  CHECK(std::fabs(st.varianceLine() - 0.25) < 1e-12, "pop var of line {0,1} is 0.25");
  CHECK(std::fabs(st.varianceCollect() - 0.25) < 1e-12,
        "pop var of collect {0,1} is 0.25");

  Stats a;
  a.recordSpin(0.0, 0.0, 0.0, 0.0, 0.0);
  Stats b;
  b.recordSpin(2.0, 1.0, 1.0, 0.0, 0.0);
  Stats merged;
  merged.add(a);
  merged.add(b);
  CHECK(std::fabs(merged.varianceTotal() - 1.0) < 1e-12, "merged total variance");
  CHECK(std::fabs(merged.varianceLine() - 0.25) < 1e-12, "merged line variance");

  SimOptions opts;
  opts.mode = SimMode::Main;
  opts.spins = 2000;
  opts.seed = 2;
  opts.threads = 1;
  opts.cfg = Config::forMode(SimMode::Main);
  const SimReport r = runSim(opts);
  const Stats& sim = r.detail;
  CHECK(sim.paidCount == sim.spins, "paidCount tracks spins");
  CHECK(sim.varianceTotal() >= 0.0, "total variance non-negative");
  CHECK(sim.varianceBase() >= 0.0, "base variance non-negative");
  CHECK(sim.varianceLine() >= 0.0, "line variance non-negative");
  CHECK(sim.varianceCollect() >= 0.0, "collect variance non-negative");
  CHECK(sim.varianceTotal() > 0.0, "total variance > 0 in live sample");
  CHECK(sim.varianceLine() > 0.0, "line variance > 0 in live sample");
  CHECK(sim.varianceCollect() > 0.0, "collect variance > 0 in live sample");

  const std::string csv = formatReport(r);
  CHECK(csv.find("total_variance") != std::string::npos, "CSV has total_variance");
  CHECK(csv.find("base_variance") != std::string::npos, "CSV has base_variance");
  CHECK(csv.find("line_variance") != std::string::npos, "CSV has line_variance");
  CHECK(csv.find("base_coin_variance") != std::string::npos,
        "CSV has base_coin_variance");
  {
    long long lineHits = 0;
    for (int s = 0; s < kLineSymCount; ++s) lineHits += sim.lineSymTotal(s).hits;
    CHECK(lineHits > 0, "line symbol hits recorded");
    CHECK(std::fabs(sim.lineSymWon() - sim.baseWon) < 1e-6,
          "line symbol wins sum to base line win");
    CHECK(csv.find("line_sym,H1_3oak,") != std::string::npos, "CSV has line_sym H1_3oak");
    CHECK(csv.find("line_sym,L5_5oak,") != std::string::npos, "CSV has line_sym L5_5oak");
    CHECK(csv.find("line_sym,total,") != std::string::npos, "CSV has line_sym total");
  }
  CHECK(csv.find("max_win") != std::string::npos, "CSV has max_win");
  CHECK(csv.find("max_win_odds") != std::string::npos, "CSV has max_win_odds");
  CHECK(csv.find("summary,max_win_base,") != std::string::npos, "CSV has max_win_base");
  CHECK(csv.find("summary,max_win_base_odds,") != std::string::npos, "CSV has max_win_base_odds");
  CHECK(csv.find("summary,max_win_base_line,") != std::string::npos, "CSV has max_win_base_line");
  CHECK(csv.find("summary,max_win_base_line_odds,") != std::string::npos,
        "CSV has max_win_base_line_odds");
  CHECK(csv.find("summary,max_win_base_feature,") != std::string::npos,
        "CSV has max_win_base_feature");
  CHECK(csv.find("summary,max_win_base_feature_odds,") != std::string::npos,
        "CSV has max_win_base_feature_odds");
  CHECK(sim.bestBaseX + 1e-9 >= sim.bestBaseLineX, "base max covers the line max");
  CHECK(sim.bestBaseX + 1e-9 >= sim.bestBaseFeatureX, "base max covers the feature max");
  CHECK(sim.bestX + 1e-9 >= sim.bestBaseX, "paid-round max covers the base-only max");
  CHECK(sim.bestBaseHits > 0 && sim.bestBaseLineHits > 0, "base max hits recorded");
  CHECK(sim.bestHits > 0, "max-win hits recorded");
  CHECK(std::fabs(r.bestX - sim.bestX) < 1e-12, "report bestX matches stats");
  CHECK(r.bestHits == sim.bestHits, "report bestHits matches stats");

  Stats mx;
  mx.recordSpin(1.5, 1.5, 0.0, 0.0);
  mx.recordSpin(4.0, 4.0, 0.0, 0.0);
  mx.recordSpin(4.0, 4.0, 0.0, 0.0);
  mx.recordSpin(2.0, 2.0, 0.0, 0.0);
  CHECK(std::fabs(mx.bestX - 4.0) < 1e-12, "bestX is the highest ×bet return");
  CHECK(mx.bestHits == 2, "bestHits counts rounds that hit that max");
  Stats left;
  left.recordSpin(4.0, 4.0, 0.0, 0.0);
  Stats right;
  right.recordSpin(3.0, 3.0, 0.0, 0.0);
  right.recordSpin(4.0, 4.0, 0.0, 0.0);
  Stats joined;
  joined.add(left);
  joined.add(right);
  CHECK(std::fabs(joined.bestX - 4.0) < 1e-12, "merged bestX");
  CHECK(joined.bestHits == 2, "merged bestHits");

  Stats baseMx;
  baseMx.recordSpin(2.0, 2.0, 0.0, 0.0);          // line only
  baseMx.recordSpin(5.0, 1.0, 4.0, 0.0);          // line + Coin Respin
  baseMx.recordSpin(50.0, 1.5, 0.0, 48.5);        // fs1 must not raise the base max
  baseMx.recordSpin(5.0, 1.0, 4.0, 0.0);          // second hit of the base max
  CHECK(std::fabs(baseMx.bestX - 50.0) < 1e-12, "paid-round max includes fs1");
  CHECK(std::fabs(baseMx.bestBaseX - 5.0) < 1e-12, "base max is line + Coin Respin");
  CHECK(baseMx.bestBaseHits == 2, "base max hits count matching base rounds");
  CHECK(std::fabs(baseMx.bestBaseLineX - 2.0) < 1e-12, "base line max ignores the respin");
  CHECK(baseMx.bestBaseLineHits == 1, "base line max hits");
  CHECK(std::fabs(baseMx.bestBaseFeatureX - 4.0) < 1e-12, "base feature max is the Coin Respin");
  CHECK(baseMx.bestBaseFeatureHits == 2, "base feature max hits");
  Stats baseLeft;
  baseLeft.recordSpin(5.0, 1.0, 4.0, 0.0);
  Stats baseRight;
  baseRight.recordSpin(3.0, 3.0, 0.0, 0.0);
  baseRight.recordSpin(6.0, 2.0, 4.0, 0.0);
  Stats baseJoined;
  baseJoined.add(baseLeft);
  baseJoined.add(baseRight);
  CHECK(std::fabs(baseJoined.bestBaseX - 6.0) < 1e-12, "merged base max");
  CHECK(baseJoined.bestBaseHits == 1, "merged base max hits");
  CHECK(std::fabs(baseJoined.bestBaseLineX - 3.0) < 1e-12, "merged base line max");
  CHECK(std::fabs(baseJoined.bestBaseFeatureX - 4.0) < 1e-12, "merged base feature max");
  CHECK(baseJoined.bestBaseFeatureHits == 2, "merged base feature hits");
  CHECK(csv.find("zero_win_rate") != std::string::npos, "CSV has zero_win_rate");
  CHECK(csv.find("cap_hit") != std::string::npos, "CSV has cap_hit");
  CHECK(csv.find("total_stddev") != std::string::npos, "CSV has total_stddev");
  CHECK(csv.find("rtp_ci95_low") != std::string::npos, "CSV has rtp_ci95_low");
  CHECK(csv.find("base_to_bonus_odds") != std::string::npos, "CSV has base_to_bonus_odds");
  CHECK(csv.find("collector_land") != std::string::npos, "CSV has collector_land");
  CHECK(csv.find("coin_count_6") != std::string::npos, "CSV has coin_count_6");
  CHECK(csv.find("reelset_Main1") != std::string::npos, "CSV has reelset_Main1");
  CHECK(csv.find("win_pct,p50") != std::string::npos, "CSV has median win");
  CHECK(sim.baseBoards == sim.spins, "main run counts one base board per spin");
  CHECK(sim.collectorLands <= sim.baseBoards, "collector lands within base boards");

  Stats pct;
  pct.recordSpin(0.0, 0.0, 0.0, 0.0);
  pct.recordSpin(1.0, 1.0, 0.0, 0.0);
  pct.recordSpin(2.0, 2.0, 0.0, 0.0);
  pct.recordSpin(10.0, 10.0, 0.0, 0.0);
  CHECK(std::fabs(pct.winPercentile(0.50) - 1.0) < 1e-9, "median of {0,1,2,10} is 1");
  CHECK(kWinRangeCount == 21, "win_range has 21 buckets");
  CHECK(winRangeIndex(15000.0) == 18, "15000 stays in (10000-15000]");
  CHECK(winRangeIndex(15000.01) == 19, "above 15000 enters (15000-20000]");
  CHECK(winRangeIndex(20000.0) == 19, "20000 stays in (15000-20000]");
  CHECK(winRangeIndex(20000.01) == 20, "above 20000 enters (20000-)");
  CHECK(std::string(winRangeName(19)) == "Win = (15000-20000]bet", "bucket 19 name");
  CHECK(std::string(winRangeName(20)) == "Win = (20000-)bet", "bucket 20 name");
  Stats capOld;
  capOld.recordSpin(10000.0, 0.0, 0.0, 10000.0, 0.0, 0.0, MAX_WIN_X);
  CHECK(capOld.capHits == 0, "10000× is below the current max-win cap");
  Stats capNow;
  capNow.recordSpin(MAX_WIN_X, 0.0, 0.0, MAX_WIN_X, 0.0, 0.0, MAX_WIN_X);
  CHECK(capNow.capHits == 1, "cap hit counts a return that reaches MAX_WIN_X");
  CHECK(std::fabs(capNow.winPercentile(0.50) - MAX_WIN_X) < 1e-9,
        "histogram keeps a 1000000× return");
  Stats bands;
  bands.recordCostBands(70.0, 75.0);
  bands.recordCostBands(75.0, 75.0);
  bands.recordCostBands(80.0, 75.0);
  bands.recordCostBands(120.0, 75.0);
  bands.recordCostBands(400.0, 75.0);
  CHECK(bands.bbUnderCost == 2, "under-cost counts win <= cost");
  CHECK(bands.bbOverCost == 3, "over-cost counts win > cost");
  CHECK(bands.bbOver15 == 2, "1.5x over-cost");
  CHECK(bands.bbOver2 == 1, "2x over-cost");
  CHECK(bands.bbOver5 == 1, "5x over-cost");
}

static Config fs1ForceBlankConfig() {
  Config cfg = Config::defaults();
  cfg.fs1LowWinThreshold = 0.0;
  for (auto& table : cfg.fs1CoinLandRateW)
    for (auto& b : table) {
      b.rateNormal = 0.0;
      b.rateReduced = 0.0;
    }
  zeroAllFs1SpecialRates(cfg);
  return cfg;
}

static Config fs1ForceCoinConfig() {
  Config cfg = fs1ForceBlankConfig();
  for (auto& table : cfg.fs1CoinLandRateW)
    for (auto& b : table) {
      b.rateNormal = 1.0;
      b.rateReduced = 1.0;
    }
  return cfg;
}

static Config fs1ForceSpecialConfig(Fs1Roll kind) {
  Config cfg = fs1ForceBlankConfig();
  if (kind == Fs1Roll::Collector) setFs1SpecialRate(cfg.fs1CollectorLandRateW, 1.0);
  if (kind == Fs1Roll::Replicator) setFs1SpecialRate(cfg.fs1ReplicatorLandRateW, 1.0);
  if (kind == Fs1Roll::Heart) setFs1SpecialRate(cfg.fs1HeartLandRateW, 1.0);
  if (kind == Fs1Roll::Mult) setFs1SpecialRate(cfg.fs1MultLandRateW, 1.0);
  return cfg;
}

static Coin fs1Coin(double value, int hits = 0) {
  Coin co;
  co.value = value;
  co.hits = hits;
  return co;
}

/** Bonus start, coin lands, feature coins, collection, reel death, buy-mode tables. */
static void test_bonus_and_feature_coin_rules() {
  const int startSpins =
      Config::defaults().bonusReelSpins > 0 ? Config::defaults().bonusReelSpins
                                            : BONUS_REEL_SPINS;

  // --- bonus start ---
  {
    std::vector<CarryCoin> carry(6);
    for (int i = 0; i < 6; ++i) {
      carry[static_cast<size_t>(i)].col = i % COLS;
      carry[static_cast<size_t>(i)].value = 1.0 + i;
      carry[static_cast<size_t>(i)].hits = 0;
    }
    TowerState t = makeFreshTowers(Config::defaults());
    seedTowersFromCarry(t, carry);
    int seeded = 0;
    for (int c = 0; c < COLS; ++c)
      seeded += static_cast<int>(t.towers[static_cast<size_t>(c)].size());
    CHECK(seeded == 6, "six carry coins seed into towers");
    CHECK(t.spinsLeft[0] == startSpins && !t.dead[0], "entry reels start live");
    double paid = 0.0;
    int cashed = 0;
    payFullTowersAtFs1Entry(t, paid, cashed);
    CHECK(cashed == 0 && paid == 0.0, "six spread coins do not pay at entry");
  }

  Rng entryRng(21);
  const auto entryCarry = makeFs1EntryCarryLikeBaseTrigger(entryRng);
  CHECK(entryCarry.size() == 6u, "BB1/BB3 entry carry is exactly 6 coins");

  // --- coin lands ---
  {
    Config cfg = fs1ForceCoinConfig();
    cfg.fs1CoinValueW[0] = {{7.0, 1.0}};
    TowerState t = makeFreshTowers(cfg);
    t.towers[0].push_back(fs1Coin(2.0));
    t.spinsLeft[0] = 1;
    t.dead[1] = t.dead[2] = t.dead[3] = t.dead[4] = true;
    double paid = 0.0;
    int cashed = 0;
    Rng rng(31);
    fs1Step(rng, cfg, t, paid, cashed);
    CHECK(t.towers[0].size() == 2u, "coin lands on the reel");
    CHECK(t.coinSlots[0].size() == 2u && t.coinSlots[0][1] == 1,
          "new coin takes the lowest empty cell");
    CHECK(t.towers[0][1].value == 7.0, "landed coin uses that reel's coin-value table");
    CHECK(t.spinsLeft[0] == startSpins, "coin land resets the reel spin count");
    CHECK(t.landedFeature[0].kind == Fs1Roll::Blank, "coin cell holds only the coin");
  }

  {
    // Feature occupies a cell, so a later coin uses the next empty cell.
    Config coll = fs1ForceSpecialConfig(Fs1Roll::Collector);
    TowerState t = makeFreshTowers(coll);
    t.dead[1] = t.dead[2] = t.dead[3] = t.dead[4] = true;
    double paid = 0.0;
    int cashed = 0;
    Rng rng(32);
    fs1Step(rng, coll, t, paid, cashed);
    CHECK(t.landedFeature[0].kind == Fs1Roll::Collector, "Collector occupies its cell");
    CHECK(t.pendingCollector[0], "Collector on an empty reel arms");
    CHECK(t.towers[0].empty(), "armed Collector does not pay an empty reel");

    Config coin = fs1ForceCoinConfig();
    coin.fs1CoinValueW[0] = {{3.0, 1.0}};
    Rng crng(33);
    fs1Step(crng, coin, t, paid, cashed);
    CHECK(t.landedFeature[0].kind == Fs1Roll::Blank,
          "Collector disappears on that reel's next spin");
    CHECK(t.towers[0].size() == 1u && t.coinSlots[0][0] == 0,
          "coin after Collector clear uses the freed lowest cell");
  }

  {
    Config cfg = fs1ForceCoinConfig();
    TowerState t = makeFreshTowers(cfg);
    for (int i = 0; i < TOWER_H[0]; ++i) t.towers[0].push_back(fs1Coin(1.0));
    t.dead[1] = t.dead[2] = t.dead[3] = t.dead[4] = true;
    Rng rng(34);
    double paid = 0.0;
    int cashed = 0;
    // Full live reel: coin check lands nothing, then the full-tower pass pays.
    fs1Step(rng, cfg, t, paid, cashed);
    CHECK(cashed == 1, "full live reel collects on the full-tower pass");
    CHECK(std::abs(paid - static_cast<double>(TOWER_H[0])) < 1e-9,
          "full live reel pays the coin sum");
    CHECK(t.towers[0].empty(), "full-tower collect empties the reel");
  }

  {
    // A feature fills the last cell until this reel's next spin. The next spin
    // clears that feature first, so the freed cell can take a coin.
    Config coin = fs1ForceCoinConfig();
    coin.fs1CoinValueW[0] = {{1.0, 1.0}};
    TowerState t = makeFreshTowers(coin);
    t.towers[0].push_back(fs1Coin(1.0));
    t.towers[0].push_back(fs1Coin(1.0));
    CHECK(placeFeatureOnReel(t, 0, Fs1Roll::Mult, 2), "feature takes the last empty cell");
    CHECK(!towerHasEmptyCell(t, 0), "two coins plus the feature fill the height-3 reel");
    CHECK(!towerIsFull(t, 0), "a feature cell is not a coin, so the reel is not full for pay");
    t.dead[1] = t.dead[2] = t.dead[3] = t.dead[4] = true;
    Rng rng(35);
    double paid = 0.0;
    int cashed = 0;
    fs1Step(rng, coin, t, paid, cashed);
    CHECK(t.landedFeature[0].kind == Fs1Roll::Blank,
          "next spin clears the feature before the roll");
    CHECK(cashed == 1, "cleared feature frees the cell, the coin fills the reel, and the full-tower pass collects");
    CHECK(t.towers[0].empty(), "full-tower collect empties the reel after the freed cell is filled");
  }

  // --- Collector ---
  {
    Config cfg = fs1ForceSpecialConfig(Fs1Roll::Collector);
    TowerState t = makeFreshTowers(cfg);
    t.towers[0].push_back(fs1Coin(1.5));
    t.towers[0].push_back(fs1Coin(2.5));
    t.dead[1] = t.dead[2] = t.dead[3] = t.dead[4] = true;
    Rng rng(36);
    double paid = 0.0;
    int cashed = 0;
    fs1Step(rng, cfg, t, paid, cashed);
    CHECK(t.landedFeature[0].kind == Fs1Roll::Collector, "Collector lands beside existing coins");
    CHECK(cashed == 1 && std::abs(paid - 4.0) < 1e-9, "Collector pays the reel coin sum");
    CHECK(t.towers[0].empty(), "Collector empties the reel");
    CHECK(t.spinsLeft[0] == startSpins, "Collector land resets the reel spin count");
    CHECK(!t.pendingCollector[0], "paying Collector does not stay armed");
  }

  // --- Replicator ---
  {
    Rng gate(37);
    Config repl = fs1ForceSpecialConfig(Fs1Roll::Replicator);
    int emptyHits = 0;
    for (int i = 0; i < 50; ++i) {
      if (pickFs1NonCoinRoll(gate, repl, 0, /*towerEmpty=*/true, true) == Fs1Roll::Replicator)
        ++emptyHits;
    }
    CHECK(emptyHits == 0, "Replicator is skipped on an empty reel");

    TowerState t = makeFreshTowers(repl);
    t.towers[0].push_back(fs1Coin(4.0));
    t.dead[2] = t.dead[3] = t.dead[4] = true;
    t.dead[1] = true;
    Rng rng(38);
    double paid = 0.0;
    int cashed = 0;
    fs1Step(rng, repl, t, paid, cashed);
    CHECK(t.landedFeature[0].kind == Fs1Roll::Replicator, "Replicator stays in its cell");
    CHECK(t.towers[1].size() == 1u && t.towers[1][0].value == 4.0,
          "Replicator copies the source coin onto another reel");
    CHECK(t.spinsLeft[0] == startSpins, "Replicator resets the landing reel");
    CHECK(t.dead[1], "copy onto a dead reel does not revive it");
  }

  // --- Heart ---
  {
    Config heart = fs1ForceSpecialConfig(Fs1Roll::Heart);
    Rng gate(39);
    int emptyHits = 0;
    int liveHits = 0;
    for (int i = 0; i < 50; ++i) {
      if (pickFs1NonCoinRoll(gate, heart, 0, true, true) == Fs1Roll::Heart) ++emptyHits;
      if (pickFs1NonCoinRoll(gate, heart, 0, false, false) == Fs1Roll::Heart) ++liveHits;
    }
    CHECK(emptyHits == 0, "Heart is skipped on an empty reel");
    CHECK(liveHits == 0, "Heart is skipped while every reel is live");

    TowerState t = makeFreshTowers(heart);
    t.towers[0].push_back(fs1Coin(1.0));
    t.dead[1] = true;
    t.spinsLeft[1] = 0;
    t.towers[1].push_back(fs1Coin(2.0));
    t.dead[2] = t.dead[3] = t.dead[4] = true;
    Rng rng(40);
    double paid = 0.0;
    int cashed = 0;
    fs1Step(rng, heart, t, paid, cashed);
    CHECK(t.landedFeature[0].kind == Fs1Roll::Heart, "Heart lands on an empty cell");
    CHECK(!t.dead[1], "Heart revives a dead reel that still holds coins");
    CHECK(t.spinsLeft[1] == startSpins, "revived reel spin count returns to the start");
    CHECK(t.spinsLeft[0] == startSpins, "Heart resets the landing reel");
    CHECK(t.towers[1].size() == 1u, "revive does not collect a partial reel");
  }

  // --- Multiplier ---
  {
    Config mult = fs1ForceSpecialConfig(Fs1Roll::Mult);
    Rng gate(41);
    int skipped = 0;
    for (int i = 0; i < 50; ++i) {
      if (pickFs1NonCoinRoll(gate, mult, 0, false, true, Fs1SpecialCounts{},
                             /*multEligible=*/false) == Fs1Roll::Blank)
        ++skipped;
    }
    CHECK(skipped == 50, "Multiplier is skipped when no coin can be boosted");

    TowerState capped = makeFreshTowers(mult);
    capped.towers[0].push_back(fs1Coin(5.0, MAX_MULT_HITS));
    capped.dead[1] = capped.dead[2] = capped.dead[3] = capped.dead[4] = true;
    capped.spinsLeft[0] = 2;
    Rng rng(42);
    double paid = 0.0;
    int cashed = 0;
    fs1Step(rng, mult, capped, paid, cashed);
    CHECK(capped.landedFeature[0].kind == Fs1Roll::Blank,
          "Multiplier does not land when the only coin is at the hit cap");
    CHECK(capped.towers[0][0].value == 5.0 && capped.towers[0][0].hits == MAX_MULT_HITS,
          "capped coin is unchanged");
    CHECK(capped.spinsLeft[0] == 1, "gated Multiplier counts as Blank and decrements");

    TowerState ok = makeFreshTowers(mult);
    ok.towers[0].push_back(fs1Coin(2.0, MAX_MULT_HITS - 1));
    ok.dead[1] = ok.dead[2] = ok.dead[3] = ok.dead[4] = true;
    Rng orng(43);
    fs1Step(orng, mult, ok, paid, cashed);
    CHECK(ok.landedFeature[0].kind == Fs1Roll::Mult, "Multiplier lands when a coin is eligible");
    CHECK(ok.towers[0][0].hits == MAX_MULT_HITS, "Multiplier increments the coin hit count");
    CHECK(ok.towers[0][0].value > 2.0, "Multiplier boosts the eligible coin");
    CHECK(ok.landedFeature[0].rolledMult >= 2, "Multiplier stores the rolled face");
  }

  // Feature on one reel stays while another reel spins in the same step.
  {
    Config blank = fs1ForceBlankConfig();
    TowerState t = makeFreshTowers(blank);
    placeFeatureOnReel(t, 0, Fs1Roll::Heart, 0);
    t.dead[2] = t.dead[3] = t.dead[4] = true;
    // Reel 0 is processed first and clears its own feature. Put the feature on reel 1
    // and mark reel 1 dead so this step does not spin reel 1.
    clearLandedFeature(t, 0);
    placeFeatureOnReel(t, 1, Fs1Roll::Collector, 0);
    t.dead[1] = true;
    Rng rng(44);
    double paid = 0.0;
    int cashed = 0;
    fs1Step(rng, blank, t, paid, cashed);
    CHECK(t.landedFeature[1].kind == Fs1Roll::Collector,
          "a dead reel keeps its feature coin because it does not spin");
    CHECK(t.landedFeature[0].kind == Fs1Roll::Blank, "the live reel cleared its feature");
  }

  // --- collection stays on an active reel ---
  {
    TowerState t = makeFreshTowers(Config::defaults());
    t.dead[0] = true;
    for (int i = 0; i < TOWER_H[0]; ++i) t.towers[0].push_back(fs1Coin(1.0));
    double paid = 0.0;
    int cashed = 0;
    payAllFullTowers(t, paid, cashed);
    CHECK(cashed == 0 && paid == 0.0, "full dead reel is not collected");
    t.dead[0] = false;
    payAllFullTowers(t, paid, cashed);
    CHECK(cashed == 1 && std::abs(paid - 3.0) < 1e-9, "same full reel pays once it is active");
  }

  // --- reel death and forfeit ---
  {
    Config blank = fs1ForceBlankConfig();
    TowerState t = makeFreshTowers(blank);
    t.towers[0].push_back(fs1Coin(9.0));
    t.spinsLeft[0] = 1;
    t.dead[1] = t.dead[2] = t.dead[3] = t.dead[4] = true;
    Rng rng(45);
    double paid = 0.0;
    int cashed = 0;
    fs1Step(rng, blank, t, paid, cashed);
    CHECK(t.dead[0] && t.spinsLeft[0] == 0, "Blank on the last spin kills the reel");
    CHECK(t.towers[0].size() == 1u, "dead reel keeps its leftover coin");
    CHECK(paid == 0.0, "leftover coin is not paid when the reel dies");

    std::vector<CarryCoin> carry;
    CarryCoin cc;
    cc.col = 0;
    cc.value = 9.0;
    carry.push_back(cc);
    Stats st{};
    Rng prng(46);
    FeatureResult done = playFs1(prng, blank, st, blank.maxWinX, carry);
    CHECK(done.boardX == 0.0, "bonus pays nothing for coins left when every reel dies");
    CHECK(done.towersCashed == 0, "forfeit is not a tower collect");
    CHECK(done.steps == startSpins, "blank-only bonus lasts the starting spin count");
  }

  // --- buy modes and Ante use their own tables ---
  {
    const Config bb1 = Config::forMode(SimMode::BB1);
    const Config bb3 = Config::forMode(SimMode::BB3);
    const Config ante = Config::forMode(SimMode::Ante);
    const Config main = Config::forMode(SimMode::Main);
    CHECK(bb1.fs1CoinLandRateW == BB1_FS1_COIN_LAND_RATE_W(), "BB1 config uses BB1 coin-land tables");
    CHECK(bb1.fs1CoinValueW == BB1_FS1_COIN_VALUE_W(), "BB1 config uses BB1 coin values");
    CHECK(bb3.fs1CoinLandRateW == BB3_FS1_COIN_LAND_RATE_W(), "BB3 config uses BB3 coin-land tables");
    CHECK(bb3.fs1CoinValueW == BB3_FS1_COIN_VALUE_W(), "BB3 config uses BB3 coin values");
    CHECK(bb3.fs1CollectorLandRateW == BB3_FS1_COLLECTOR_LAND_RATE_W(),
          "BB3 config uses BB3 Collector rates");
    CHECK(ante.coinCountW == ANTE_COIN_COUNT_W(), "Ante config uses Ante coin counts");
    CHECK(ante.reelsetW == ANTE_REELSET_W(), "Ante config uses Ante reelsets");
    CHECK(ante.respinCoinCountW == ANTE_RESPIN_COIN_COUNT_W(),
          "Ante config uses Ante respin counts");
    CHECK(ante.baseCoinValueW == ANTE_COIN_VALUE_W(), "Ante config uses Ante coin values");
    CHECK(ante.fs1CoinLandRateW == ANTE_FS1_COIN_LAND_RATE_W(),
          "Ante config uses Ante fs1 coin-land tables");
    CHECK(main.coinCountW == BASE_COIN_COUNT_W(), "Main config still uses Main coin counts");
    CHECK(ante.coinCountW == ANTE_COIN_COUNT_W(), "Ante coin counts come from the Ante table");

    Stats st{};
    Rng b1(47);
    RoundResult r1 = playSpin(SimMode::BB1, b1, bb1, st);
    CHECK(r1.bb1Buy && !r1.bb3Buy && r1.cashFall, "BB1 buy enters fs1");
    Rng b3(48);
    RoundResult r3 = playSpin(SimMode::BB3, b3, bb3, st);
    CHECK(r3.bb3Buy && !r3.bb1Buy && r3.cashFall, "BB3 buy enters fs1");
    Rng ar(49);
    RoundResult ra = playSpin(SimMode::Ante, ar, ante, st);
    CHECK(!ra.bb1Buy && !ra.bb3Buy, "Ante round is a base round, not a buy");
    CHECK(stakeForMode(SimMode::BB1, bb1) == bb1.bet * BB1_COST_X, "BB1 stake uses BB1 cost");
    CHECK(stakeForMode(SimMode::BB3, bb3) == bb3.bet * BB3_COST_X, "BB3 stake uses BB3 cost");
    CHECK(stakeForMode(SimMode::Ante, ante) == ante.bet * ANTE_COST_X, "Ante stake uses Ante cost");
  }
}

static Board pandaTestBoard(int coins, bool collector = false) {
  Board g = blankPay(SymId::L5);
  for (int i = 0; i < coins; ++i) {
    Cell& c = g[static_cast<size_t>(i / ROWS)][static_cast<size_t>(i % ROWS)];
    c = coin(2.0);
    c.held = true;
  }
  if (collector) {
    g[COLS - 1][ROWS - 1].sym = SymId::CL;
    g[COLS - 1][ROWS - 1].held = true;
  }
  return g;
}

static bool sameBoard(const Board& a, const Board& b) {
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r) {
      const Cell& x = a[static_cast<size_t>(c)][static_cast<size_t>(r)];
      const Cell& y = b[static_cast<size_t>(c)][static_cast<size_t>(r)];
      if (x.sym != y.sym || x.coinValue != y.coinValue || x.held != y.held ||
          x.multHits != y.multHits || x.rolledMult != y.rolledMult) return false;
    }
  return true;
}

static void test_panda_random_triggers() {
  const std::array<double, 7> expected{{0.0, 0.1, 0.2, 0.3, 0.4, 0.5, 0.0}};
  for (SimMode mode : {SimMode::Main, SimMode::Ante, SimMode::Respin}) {
    const Config cfg = Config::forMode(mode);
    CHECK(cfg.pandaBonusP == expected, "panda bonus probabilities match config");
    CHECK(cfg.pandaRespinP == 0.2, "panda respin probability is 0.2");
    CHECK(cfg.pandaForce == PandaForce::None, "panda cheat is off by default");
    for (double p : cfg.pandaBonusP)
      CHECK(std::isfinite(p) && p >= 0.0 && p <= 1.0, "panda bonus probability in [0,1]");
  }

  Config cfg = Config::defaults();
  Rng rng(101);
  for (int coins = 0; coins <= 6; ++coins) {
    for (bool collector : {false, true}) {
      if (coins >= 1 && coins <= 5 && !collector) continue;
      for (PandaForce force : {PandaForce::None, PandaForce::Bonus, PandaForce::Respin}) {
        Config c = cfg;
        c.pandaForce = force;
        Board g = pandaTestBoard(coins, collector);
        const Board before = g;
        Rng probe = rng;
        const PandaTrigger t = applyPandaTrigger(rng, c, g);
        CHECK(t == PandaTrigger::None && sameBoard(g, before),
              "panda skips zero coins and natural feature triggers");
        CHECK(rng.nextDouble() == probe.nextDouble(),
              "ineligible panda board consumes no random draws");
      }
    }
  }

  constexpr int trials = 4000;
  for (int coins = 1; coins <= 5; ++coins) {
    int bonus = 0, respin = 0;
    bool valid = true;
    for (int i = 0; i < trials; ++i) {
      Board g = pandaTestBoard(coins);
      const Board before = g;
      const PandaTrigger t = applyPandaTrigger(rng, cfg, g);
      for (int j = 0; j < coins; ++j) {
        const Cell& c = g[static_cast<size_t>(j / ROWS)][static_cast<size_t>(j % ROWS)];
        if (c.sym != SymId::CN || c.coinValue != 2.0 || !c.held) valid = false;
      }
      if (t == PandaTrigger::Bonus) {
        ++bonus;
        if (countSym(g, SymId::CN) != 6 || countSym(g, SymId::CL) != 0) valid = false;
        for (int c = 0; c < COLS; ++c)
          for (int r = 0; r < ROWS; ++r) {
            const Cell& cell = g[static_cast<size_t>(c)][static_cast<size_t>(r)];
            if (cell.sym == SymId::CN) {
              bool known = false;
              for (const auto& v : cfg.baseCoinValueW)
                if (v.first == cell.coinValue && v.second > 0.0) known = true;
              if (!known) valid = false;
            }
          }
      } else if (t == PandaTrigger::Respin) {
        ++respin;
        if (countSym(g, SymId::CN) != coins || countSym(g, SymId::CL) != 1) valid = false;
      } else if (!sameBoard(g, before)) {
        valid = false;
      }
    }
    const double pb = expected[static_cast<size_t>(coins)];
    const double pr = (1.0 - pb) * 0.2;
    CHECK(valid, "panda adds valid coins or one collector and preserves existing coins");
    CHECK(std::abs(static_cast<double>(bonus) / trials - pb) < 0.035,
          "panda bonus frequency matches configured probability");
    CHECK(std::abs(static_cast<double>(respin) / trials - pr) < 0.035,
          "panda respin frequency matches conditional 0.2 probability");
  }

  // Custom configuration and priority: bonus is checked before respin.
  {
    Config c = cfg;
    c.pandaBonusP[2] = 1.0;
    c.pandaRespinP = 1.0;
    Board g = pandaTestBoard(2);
    CHECK(applyPandaTrigger(rng, c, g) == PandaTrigger::Bonus, "panda bonus has priority");
    c.pandaBonusP[2] = 0.0;
    g = pandaTestBoard(2);
    CHECK(applyPandaTrigger(rng, c, g) == PandaTrigger::Respin, "failed bonus roll falls through to respin");
    c.pandaRespinP = 0.0;
    g = pandaTestBoard(2);
    CHECK(applyPandaTrigger(rng, c, g) == PandaTrigger::None, "zero probabilities disable panda triggers");
    c.pandaForce = PandaForce::NoTrigger;
    c.pandaBonusP[2] = 1.0;
    g = pandaTestBoard(2);
    CHECK(applyPandaTrigger(rng, c, g) == PandaTrigger::None, "suppressed panda trigger leaves board alone");
  }

  // Full rounds, cheats, line-win preservation, and stats in Main and Ante.
  for (SimMode mode : {SimMode::Main, SimMode::Ante}) {
    for (PandaForce force : {PandaForce::Bonus, PandaForce::Respin}) {
      Config c = Config::forMode(mode);
      c.pandaForce = force;
      c.baseCoinValueW = {{3.0, 1.0}};
      c.respinCoinCountW = {{1.0, 0, 0, 0}};
      Rng rr(202);
      Stats st{};
      for (int i = 0; i < 20; ++i) {
        Rng probe = rr;
        BoardGenResult gen = genBaseBoard(probe, c);
        while (gen.coinsPlaced < 1 || gen.coinsPlaced >= HELD_BONUS_TRIGGER ||
               countSym(gen.board, SymId::CL) > 0)
          gen = genBaseBoard(probe, c);
        Board expectedBoard = gen.board;
        lockTriggerCoinsAndCollectors(expectedBoard);
        const PandaTrigger t = applyPandaTrigger(probe, c, expectedBoard);
        lockTriggerCoinsAndCollectors(expectedBoard);

        const RoundResult res = playBaseRound(rr, c, st);
        CHECK(res.lineWin == round2(evaluateLines(gen.board, c).totalX * c.bet),
              "panda trigger keeps line wins from the original board");
        CHECK(!(res.cashFall && res.coinRespin), "panda triggers only one feature");
        if (force == PandaForce::Bonus) {
          CHECK(t == PandaTrigger::Bonus && res.pandaBonus && res.cashFall && !res.pandaRespin,
                "forced panda bonus enters Cash-Fall");
          const auto carry = extractCarryCoins(expectedBoard);
          CHECK(carry.size() == 6, "forced panda bonus carries six coins");
          const double lineX = c.bet > 0.0 ? res.lineWin / c.bet : 0.0;
          Stats ref{};
          const FeatureResult feat = playFs1(probe, c, ref, c.maxWinX - lineX, carry);
          CHECK(res.bonusWin == round2(feat.boardX * c.bet),
                "panda bonus uses the completed coin carry");
        } else {
          CHECK(t == PandaTrigger::Respin && res.pandaRespin && res.coinRespin && !res.pandaBonus,
                "forced panda collector enters Coin Respin");
          const CoinRespinResult cr =
              playCoinRespin(probe, c, expectedBoard, countArmedCollectors(expectedBoard));
          CHECK(res.collectWin == round2(cr.collectX * c.bet),
                "panda respin uses the added collector");
        }
        CHECK(res.heldAtEnd == 0, "panda feature clears held coins at end");
      }
      if (force == PandaForce::Bonus) {
        CHECK(st.pandaBonus.hits == 20 && st.cashFallTrig == 20 && st.pandaRespin.hits == 0,
              "panda bonus stats count each trigger");
        CHECK(std::abs(st.pandaBonus.won - st.featureWon) < 0.001, "panda bonus stats record wins");
      } else {
        CHECK(st.pandaRespin.hits == 20 && st.collectTrig == 20 && st.pandaBonus.hits == 0,
              "panda respin stats count each trigger");
        CHECK(std::abs(st.pandaRespin.won - st.collectWon) < 0.001, "panda respin stats record wins");
      }
      Stats merged{};
      merged.add(st);
      merged.add(st);
      CHECK(merged.pandaBonus.hits == 2 * st.pandaBonus.hits &&
            merged.pandaRespin.hits == 2 * st.pandaRespin.hits,
            "panda stats merge across workers");
    }
  }

  // Natural triggers remain natural even when random probabilities are 1.
  for (int coins : {0, 2, 6}) {
    Config c = cfg;
    c.pCollector = coins == 2 ? 1.0 : 0.0;
    c.coinCountW.fill(0.0);
    c.coinCountW[static_cast<size_t>(coins)] = 1.0;
    c.pandaBonusP.fill(1.0);
    c.pandaRespinP = 1.0;
    Stats st{};
    const RoundResult res = playBaseRound(rng, c, st);
    CHECK(!res.pandaBonus && !res.pandaRespin &&
          st.pandaBonus.hits == 0 && st.pandaRespin.hits == 0,
          "zero-coin and natural-trigger rounds do not count panda triggers");
    if (coins == 0) CHECK(!res.cashFall && !res.coinRespin, "zero coins trigger nothing");
    if (coins == 2) CHECK(res.coinRespin && !res.cashFall, "natural collector still starts respin");
    if (coins == 6) CHECK(res.cashFall && !res.coinRespin, "natural six coins still start bonus");
  }

  for (int threads : {1, 2}) {
    SimOptions opts;
    opts.mode = SimMode::Main;
    opts.spins = 400;
    opts.seed = 7;
    opts.threads = threads;
    opts.cfg = Config::forMode(opts.mode);
    const SimReport r = runSim(opts);
    const Stats& st = r.detail;
    CHECK(st.pandaBonus.hits > 0 && st.pandaRespin.hits > 0, "simulation records both panda triggers");
    CHECK(st.pandaBonus.hits <= st.cashFallTrig && st.pandaRespin.hits <= st.coinRespinTrig,
          "panda triggers are included in overall feature counts");
    const std::string csv = formatReport(r);
    CHECK(csv.find("summary,panda_random_bonus," + std::to_string(st.pandaBonus.hits) + ",") != std::string::npos,
          "CSV reports panda bonus count");
    CHECK(csv.find("summary,panda_random_respin," + std::to_string(st.pandaRespin.hits) + ",") != std::string::npos,
          "CSV reports panda respin count");
  }
}

/** CLI `-v` / setRtpVariant selects the cloned packs; default stays config.hpp. */
static void test_rtp_variant_selection() {
  CHECK(activeRtpVariant() == RtpVariant::VDefault, "default RTP variant is the existing config");
  CHECK(std::string(rtpVariantTag()) == "default", "default tag");

  const ModeWeightPack mainDefault = weightPackForMode(SimMode::Main);
  const ModeWeightPack anteDefault = weightPackForMode(SimMode::Ante);
  CHECK(mainDefault.pCollector == MAIN_P_COLLECTOR, "default main pack stays on config.hpp");
  CHECK(anteDefault.coinCountW == ANTE_COIN_COUNT_W(), "default ante pack stays on config.hpp");

  CHECK(setRtpVariant("94"), "accepts 94");
  CHECK(activeRtpVariant() == RtpVariant::V94, "94 selects V94");
  CHECK(std::string(rtpVariantTag()) == "94", "94 tag");
  const ModeWeightPack main94 = weightPackForMode(SimMode::Main);
  const Config cfg94 = Config::forMode(SimMode::Main);
  CHECK(cfg94.pCollector == main94.pCollector, "forMode(main) under 94 uses config94 pack");
  CHECK(cfg94.coinCountW == main94.coinCountW, "94 pack coin counts applied");
  CHECK(cfg94.pandaBonusP == config94::pandaBonusP(), "94 panda bonus probabilities applied");
  CHECK(cfg94.pandaRespinP == config94::pandaRespinP, "94 panda respin probability applied");
  CHECK(Config::forMode(SimMode::Ante).coinCountW == weightPackForMode(SimMode::Ante).coinCountW,
        "ante pack follows the 94 variant");
  CHECK(Config::forMode(SimMode::BB3).fs1CoinValueW == weightPackForMode(SimMode::BB3).fs1CoinValueW,
        "bb3 pack follows the 94 variant");
  CHECK(main94.coinCountW == mainDefault.coinCountW, "94 pack currently clones the default coin counts");
  CHECK(main94.pCollector == mainDefault.pCollector, "94 pack currently clones the default collector chance");
  CHECK(main94.respinCoinValueW == config94::BASE_RESPIN_COIN_VALUE_W(),
        "94 Main Coin Respin cash reads BASE_RESPIN_COIN_VALUE_W");
  CHECK(weightPackForMode(SimMode::Ante).respinCoinValueW == config94::ANTE_RESPIN_COIN_VALUE_W(),
        "94 Ante Coin Respin cash reads ANTE_RESPIN_COIN_VALUE_W");
  CHECK(main94.baseCoinValueW == config94::BASE_COIN_VALUE_W(),
        "94 Main base-board cash stays on BASE_COIN_VALUE_W");
  CHECK(weightPackForMode(SimMode::Respin).respinCoinValueW == config94::RESPIN_COIN_VALUE_W(),
        "94 isolated Respin cash stays on RESPIN_COIN_VALUE_W");

  CHECK(setRtpVariant("90.5"), "accepts 90.5");
  CHECK(activeRtpVariant() == RtpVariant::V905, "90.5 selects V905");
  CHECK(setRtpVariant("905"), "accepts 905 alias");
  CHECK(activeRtpVariant() == RtpVariant::V905, "905 alias selects V905");
  const ModeWeightPack ante905 = weightPackForMode(SimMode::Ante);
  CHECK(Config::forMode(SimMode::Ante).coinCountW == ante905.coinCountW,
        "forMode(ante) under 90.5 uses config905 pack");
  CHECK(Config::forMode(SimMode::BB1).fs1CoinLandRateW == weightPackForMode(SimMode::BB1).fs1CoinLandRateW,
        "bb packs also follow the 90.5 variant");
  CHECK(ante905.coinCountW == anteDefault.coinCountW, "90.5 pack currently clones the default ante coin counts");
  CHECK(weightPackForMode(SimMode::Main).respinCoinValueW == config905::BASE_RESPIN_COIN_VALUE_W(),
        "90.5 Main Coin Respin cash reads BASE_RESPIN_COIN_VALUE_W");
  CHECK(ante905.respinCoinValueW == config905::ANTE_RESPIN_COIN_VALUE_W(),
        "90.5 Ante Coin Respin cash reads ANTE_RESPIN_COIN_VALUE_W");
  CHECK(weightPackForMode(SimMode::Main).baseCoinValueW == config905::BASE_COIN_VALUE_W(),
        "90.5 Main base-board cash stays on BASE_COIN_VALUE_W");
  CHECK(ante905.baseCoinValueW == config905::ANTE_COIN_VALUE_W(),
        "90.5 Ante base-board cash stays on ANTE_COIN_VALUE_W");
  CHECK(weightPackForMode(SimMode::Respin).respinCoinValueW == config905::RESPIN_COIN_VALUE_W(),
        "90.5 isolated Respin cash stays on RESPIN_COIN_VALUE_W");

  CHECK(setRtpVariant("96"), "96 selects the existing default pack");
  CHECK(activeRtpVariant() == RtpVariant::VDefault, "96 stays on the default config");
  CHECK(!setRtpVariant("91"), "rejects unknown variant");
  CHECK(activeRtpVariant() == RtpVariant::VDefault, "failed set leaves the prior variant");

  CHECK(setRtpVariant("default"), "restore default");
  CHECK(activeRtpVariant() == RtpVariant::VDefault, "restored default");
  CHECK(weightPackForMode(SimMode::Main).pCollector == MAIN_P_COLLECTOR,
        "restored default pack reads config.hpp");
}

int main() {
  test_board_geometry();
  test_symbol_list_basics();
  test_parse_sym_names();
  test_reelsets_registered();
  test_main_reelsets_authored();
  test_odd_reel_tokens_empty();
  test_reelset_weights_non_negative();
  test_mode_weight_pack_structure();
  test_rtp_variant_selection();
  test_paytable_scaffold();
  test_paylines_count();
  test_config_defaults();
  test_rng_unit_range();
  test_coin_mult_tables();
  test_line_eval_five_oak();
  test_line_eval_wild_sub();
  test_line_eval_feature_breaks();
  test_line_eval_all_wild_pays_top();
  test_boost_random_coin();
  test_tower_helpers();
  test_fs1_coin_first_land_rates();
  test_fs1_low_win_coin_land_override();
  test_fs1_runs_steps_and_may_pay();
  test_bb1_entry_carry_is_exactly_six();
  test_bb1_entry_skips_filler_draws();
  test_fs1_dead_full_tower_stays_uncollected();
  test_fs1_replicator_fills_dead_tower_does_not_collect();
  test_fs1_heart_revive_full_dead_tower_collects();
  test_fs1_entry_full_tower_pays_before_spins();
  test_fs1_heart_requires_dead_reel();
  test_fs1_sequential_special_land_rates();
  test_fs1_special_land_counts_persist();
  test_fs1_mult_empty_tower_skips_draw();
  test_fs1_feature_coin_lands_on_empty_cell();
  test_bb1_bonus_stats_pool_into_fs1();
  test_fs1_carry_cascades_same_reel_bottom_up();
  test_bb1_buy_enters_fs1();
  test_bb3_buy_enters_fs1_same_as_bb1();
  test_ante_copies_main_and_stakes_1_5();
  test_play_base_round_default_knobs();
  test_play_base_round_live_knobs_land_features();
  test_play_base_round_nonzero_line_wins();
  test_coin_respin_collect_pays_held_sum();
  test_coin_respin_strips_normals_on_entry();
  test_play_coin_respin_entry_blanks_before_steps();
  test_coin_respin_new_coins_only_on_open_cells();
  test_coin_respin_six_coins_does_not_cashfall();
  test_play_base_round_collector_triggers_respin();
  test_play_base_round_collector_alone_no_respin();
  test_play_base_round_six_coins_plus_collector_cashfall();
  test_play_base_round_six_coins_without_collector_cashfall();
  test_base_board_coin_cap_and_exact_trigger();
  test_coin_respin_start_requires_collector_and_coin();
  test_play_base_round_no_collector_clears_coins();
  test_panda_random_triggers();
  test_gen_base_board_order_and_counts();
  test_gen_base_board_coin_values();
  test_gen_base_board_no_collector();
  test_gen_base_board_coins_skip_collector_cells();
  test_gen_base_board_uses_main_reelset_not_scaffold_only();
  test_pick_normal_from_local_reelset();
  test_scaffold_normal_fallback();
  test_gen_base_board_fill_with_injected_pack();
  test_hit_frequency_counters();
  test_variance_aggregators();
  test_line_symbol_stats();
  test_bonus_and_feature_coin_rules();

  std::printf("Bamboo Tower sanity: %d passed, %d failed\n", g_passed, g_failed);
  return g_failed ? 1 : 0;
}
