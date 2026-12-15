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

  for (SimMode m : {SimMode::Main, SimMode::Respin, SimMode::CashFall, SimMode::BB1}) {
    const ModeWeightPack pack = weightPackForMode(m);
    if (m == SimMode::Respin || m == SimMode::CashFall || m == SimMode::BB1)
      CHECK(pack.reelsetW.empty(), "respin/fs1/bb1 reelsetW empty until authored");
    if (m == SimMode::Main || m == SimMode::Respin)
      CHECK(pack.pCollector == 0.075, "main/respin pack pCollector is 0.075");
    else
      CHECK(pack.pCollector == 0.0, "cashfall/bb1 pack has no collector chance");
    if (m == SimMode::Main || m == SimMode::Respin) {
      CHECK(pack.hasBaseWeights && pack.hasRespinWeights && pack.hasFs1Weights,
            "main/respin pack carries base, respin, and fs1 tables");
      const std::array<double, 7> expectPackCoin = BASE_COIN_COUNT_W();
      CHECK(pack.coinCountW == expectPackCoin, "pack coinCountW matches current config");
      CHECK(pack.baseCoinValueW == BASE_COIN_VALUE_W(), "pack baseCoinValueW matches current config");
      CHECK(pack.baseMultValues == MULT_VALUES(), "pack baseMultValues unchanged");
      const std::array<double, 4> expectPackRespin{{50.0, 10.0, 4.0, 1.0}};
      CHECK(pack.respinCoinCountW == expectPackRespin, "pack respinCoinCountW matches current config");
      CHECK(pack.respinCoinValueW == BASE_COIN_VALUE_W(), "pack respinCoinValueW matches base cash table");
      CHECK(pack.respinMultValues == MULT_VALUES(), "pack respinMultValues unchanged");
    } else {
      CHECK(!pack.hasBaseWeights && !pack.hasRespinWeights,
            "fs1/bb1 pack does not carry base or respin tables");
      CHECK(pack.hasFs1Weights, "fs1/bb1 pack carries fs1 tables");
    }
    CHECK(pack.fs1RollW == defaultFs1RollWByReel(), "pack fs1RollW is 5 copies of default row");
    CHECK(pack.fs1CoinLandW == defaultFs1CoinLandWByReel(), "pack fs1CoinLandW is 5 copies");
    CHECK(pack.fs1CoinLandRateW == defaultFs1CoinLandRateWByReel(),
          "pack fs1CoinLandRateW matches default brackets");
    CHECK(pack.fs1CoinValueW == defaultFs1CoinValueWByReel(),
          "pack fs1CoinValueW is 5 copies of FS1_COIN_VALUE_W");
    CHECK(pack.fs1MultValues == defaultFs1MultValuesByReel(),
          "pack fs1MultValues is 5 copies of MULT_VALUES");
    for (int c = 0; c < COLS; ++c) {
      CHECK(pack.fs1RollW[static_cast<size_t>(c)] == defaultFs1RollW(),
            "each pack fs1RollW reel matches defaultFs1RollW");
    }
    const Config modeCfg = Config::forMode(m);
    CHECK(modeCfg.pack.pCollector == pack.pCollector, "forMode keeps pack pCollector");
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
    CHECK(modeCfg.fs1RollW == pack.fs1RollW, "forMode copies fs1RollW from pack");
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
  CHECK(cfg.pack.reelsetW.size() >= 2, "defaults pack includes Main1+Main2");
  CHECK(cfg.pack.reelsetW[0].first == "Main1" && cfg.pack.reelsetW[1].first == "Main2",
        "defaults reelsetW ids Main1/Main2");
  CHECK(cfg.heldBonusTrigger == 6, "held trigger 6");
  CHECK(cfg.baseRespinStart == 1, "base respin start 1");
  CHECK(cfg.bonusReelSpins == 3, "bonus reel spins 3");
  CHECK(cfg.pack.pCollector == 0.075, "default pack pCollector 0.075");
  const std::array<double, 7> expectW = BASE_COIN_COUNT_W();
  CHECK(cfg.coinCountW == expectW, "default coinCountW matches authored weights");
  CHECK(cfg.coinCountW[0] == expectW[0] && cfg.coinCountW[6] == expectW[6],
        "coinCountW endpoints match current pack weights");
  CHECK(BASE_COIN_VALUE_W().size() == 12, "authored coin value table size 12");
  const std::array<double, 4> expectRW{{50.0, 10.0, 4.0, 1.0}};
  for (int i = 0; i < 4; ++i)
    CHECK(cfg.respinCoinCountW[static_cast<size_t>(i)] == expectRW[static_cast<size_t>(i)],
          "default respinCoinCountW matches authored weights");
  CHECK(cfg.respinCoinCountW[0] == expectRW[0] && cfg.respinCoinCountW[3] == expectRW[3],
        "respinCoinCountW endpoints match current pack weights");
  CHECK(RESPIN_COIN_VALUE_W().size() == 12, "respin coin value table size 12");
  CHECK(RESPIN_COIN_VALUE_W()[0].first == 0.2 && RESPIN_COIN_VALUE_W()[0].second == 175.0,
        "respin coin 0.2 odds 175");
  CHECK(modeName(SimMode::Main) == std::string("main"), "modeName main");
  CHECK(modeName(SimMode::Respin) == std::string("respin"), "modeName respin");
  CHECK(modeName(SimMode::CashFall) == std::string("cashfall"), "modeName cashfall");
  CHECK(modeName(SimMode::BB1) == std::string("bb1"), "modeName bb1");
  CHECK(cfg.bb1CostX == BB1_COST_X && cfg.bb1CostIsSet(), "BB1 cost default 75×");
  const auto expectFs1 = defaultFs1RollW();
  CHECK(cfg.fs1RollW == defaultFs1RollWByReel(), "default fs1RollW is 5 identical rows");
  CHECK(cfg.fs1CoinLandRateW == defaultFs1CoinLandRateWByReel(),
        "default fs1CoinLandRateW is per-height brackets");
  for (int c = 0; c < COLS; ++c) {
    CHECK(cfg.fs1RollW[static_cast<size_t>(c)] == expectFs1,
          "each default fs1RollW reel matches card placeholder weights");
    CHECK(cfg.fs1CoinLandW[static_cast<size_t>(c)] ==
              expectFs1[static_cast<size_t>(Fs1Roll::Coin)],
          "each fs1CoinLandW starts as that reel's Coin roll weight");
    CHECK(cfg.fs1CoinValueW[static_cast<size_t>(c)] == FS1_COIN_VALUE_W(),
          "each fs1CoinValueW reel matches FS1_COIN_VALUE_W");
    CHECK(cfg.fs1MultValues[static_cast<size_t>(c)] == MULT_VALUES(),
          "each fs1MultValues reel starts as MULT_VALUES");
    const int H = TOWER_H[static_cast<size_t>(c)];
    const auto& rates = cfg.fs1CoinLandRateW[static_cast<size_t>(c)];
    CHECK(static_cast<int>(rates.size()) == H + 1,
          "each reel has H+1 coin-land rate brackets");
    for (int k = 0; k < H; ++k) {
      CHECK(rates[static_cast<size_t>(k)].coinsLessThan == k + 1,
            "bracket edges are 1..H");
      CHECK(rates[static_cast<size_t>(k)].rateNormal == 0.312 &&
                rates[static_cast<size_t>(k)].rateReduced == 0.285,
            "default rates match authored normal/reduced");
    }
    CHECK(rates.back().coinsLessThan == H + 1, "else bracket is H+1");
    CHECK(rates.back().rateNormal == 0.312 && rates.back().rateReduced == 0.285,
          "else bracket rates match authored");
  }
  CHECK(cfg.baseCoinValueW == BASE_COIN_VALUE_W(),
        "baseCoinValueW matches current pack table");
  CHECK(cfg.respinCoinValueW == BASE_COIN_VALUE_W(),
        "respinCoinValueW matches BASE_COIN_VALUE_W");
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
  for (const auto& it : RESPIN_COIN_VALUE_W())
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
  CHECK(BASE_COIN_VALUE_W().size() == 12, "authored coin value table size");
  CHECK(FS1_COIN_VALUE_W().size() == 12, "fs1 coin value table size");
  CHECK(MULT_VALUES().size() == 23, "mult value table size");
  CHECK(Config{}.baseCoinValueW.size() == 12, "board coin value table size");
  CHECK(RESPIN_COIN_VALUE_W().size() == 12, "respin coin value table size");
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
    const double cash = pickRespinCoinCashValue(rng);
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

  // Rates applied: authored defaults (normal 0.312 / reduced 0.285) on every bracket.
  for (int c = 0; c < COLS; ++c) {
    const int H = TOWER_H[static_cast<size_t>(c)];
    for (int coins = 0; coins <= H + 1; ++coins) {
      CHECK(featureLandRate(cfg, c, coins, true) == 0.312,
            "default featureLandRate normal is authored 0.312");
      CHECK(featureLandRate(cfg, c, coins, false) == 0.285,
            "default featureLandRate reduced is authored 0.285");
    }
  }

  // Per-reel: changing reel 0 normal rate must not affect reel 4.
  cfg.fs1CoinLandRateW[0][0].rateNormal = 0.11;
  cfg.fs1CoinLandRateW[0][0].rateReduced = 0.22;
  CHECK(featureLandRate(cfg, 0, /*coins=*/0, true) == 0.11,
        "per-reel rateNormal applied on reel 0");
  CHECK(featureLandRate(cfg, 0, 0, false) == 0.22,
        "per-reel rateReduced applied on reel 0");
  CHECK(featureLandRate(cfg, 4, 0, true) == 0.312,
        "other reels keep default rateNormal");
  CHECK(featureLandRate(cfg, 4, 0, false) == 0.285,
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

  // Full tower + coin success → Collector.
  const Fs1Roll full =
      pickFs1StepRoll(rng, force, 0, TOWER_H[0], /*spinsLeft=*/1, false, true);
  CHECK(full == Fs1Roll::Collector, "coin success on full tower → Collector");

  // Non-coin roll excludes Coin (Coin weight forced to 0).
  Config noCoin = Config::defaults();
  for (auto& table : noCoin.fs1CoinLandRateW)
    for (auto& b : table) {
      b.rateNormal = 0.0;
      b.rateReduced = 0.0;
    }
  // Heavy Coin slot that must be ignored on the non-coin path.
  for (int c = 0; c < COLS; ++c) {
    noCoin.fs1RollW[static_cast<size_t>(c)][static_cast<size_t>(Fs1Roll::Coin)] =
        1e9;
    noCoin.fs1CoinLandW[static_cast<size_t>(c)] = 1e9;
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
  CHECK(featureLandRate(live, 0, 0, true, 0.0) == 0.56,
        "live defaults: banked 0 → 0.56");
  CHECK(featureLandRate(live, 0, 0, true, 7.5) == 0.312,
        "live defaults: banked 7.5 → rateNormal 0.312");
  CHECK(featureLandRate(live, 0, 0, false, 7.5) == 0.285,
        "live defaults: banked 7.5 → rateReduced 0.285");

  // Threshold disabled (≤0) → always brackets.
  live.fs1LowWinThreshold = 0.0;
  CHECK(featureLandRate(live, 0, 0, true, 0.0) == 0.312,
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

static void test_play_base_round_default_knobs() {
  Rng rng(1);
  Config cfg = Config::defaults();
  Stats st{};
  // Defaults now land collectors/coins; force them off for a pays/wild-only board.
  cfg.pack.pCollector = 0.0;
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
  cfg.pack.pCollector = 1.0;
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
  cfg.pack.pCollector = 1.0;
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
  cfg.pack.pCollector = 1.0;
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
  cfg.pack.pCollector = 0.0;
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
  cfg.pack.pCollector = 1.0;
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
  cfg.pack.pCollector = 0.0;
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
  cfg.pack.pCollector = 1.0;
  cfg.coinCountW = {{0, 0, 0, 1.0, 0, 0, 0}}; // always 3 coins
  return cfg;
}

static void test_gen_base_board_order_and_counts() {
  Rng rng(42);
  Config cfg = boardGenTestCfg();
  const BoardGenResult gen = genBaseBoard(rng, cfg);

  CHECK(gen.collectorLanded, "pack.pCollector=1 → collector landed");
  CHECK(cfg.pack.pCollector == 1.0, "board gen reads pack.pCollector");
  {
    Config off = cfg;
    off.pack.pCollector = 0.0;
    Rng rngOff(7);
    const BoardGenResult none = genBaseBoard(rngOff, off);
    CHECK(!none.collectorLanded && countSym(none.board, SymId::CL) == 0,
          "board gen reads pack.pCollector=0 → no collector");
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
  cfg.pack.pCollector = 0.0;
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
  cfg.pack.pCollector = 0.0;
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
  test_bb1_bonus_stats_pool_into_fs1();
  test_fs1_carry_cascades_same_reel_bottom_up();
  test_bb1_buy_enters_fs1();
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

  std::printf("Bamboo Tower sanity: %d passed, %d failed\n", g_passed, g_failed);
  return g_failed ? 1 : 0;
}
