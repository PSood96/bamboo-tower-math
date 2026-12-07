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
  CHECK(m1.w[static_cast<size_t>(ReelDraw::WW)][1] == 14.0, "Main1 WW col1");
  CHECK(m1.w[static_cast<size_t>(ReelDraw::H1)][0] == 50.0, "Main1 H1 paste");
  CHECK(m1.w[static_cast<size_t>(ReelDraw::H3)][0] == 50.0, "Main1 H3 paste (H4 omitted)");
  CHECK(m1.w[static_cast<size_t>(ReelDraw::H3)][1] == 20.0, "Main1 H3 col1");
  CHECK(m1.w[static_cast<size_t>(ReelDraw::L5)][1] == 10.0, "Main1 L5 paste");

  CHECK(m2.w[static_cast<size_t>(ReelDraw::WW)][0] == 0.0, "Main2 no WW on reel 1");
  CHECK(m2.w[static_cast<size_t>(ReelDraw::WW)][2] == 14.0, "Main2 WW col2");
  CHECK(m2.w[static_cast<size_t>(ReelDraw::H2)][0] == 50.0, "Main2 H2 paste");
  CHECK(m2.w[static_cast<size_t>(ReelDraw::H3)][0] == 20.0, "Main2 H3 paste (H4 omitted)");
  CHECK(m2.w[static_cast<size_t>(ReelDraw::H3)][1] == 50.0, "Main2 H3 col1");
  CHECK(m2.w[static_cast<size_t>(ReelDraw::L5)][0] == 10.0, "Main2 L5 paste");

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

  for (SimMode m : {SimMode::Main, SimMode::Respin, SimMode::CashFall}) {
    const ModeWeightPack pack = weightPackForMode(m);
    if (m == SimMode::Respin || m == SimMode::CashFall)
      CHECK(pack.reelsetW.empty(), "respin/cashfall reelsetW empty until authored");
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
  CHECK(paytableTotalBet(SymId::L5, 3) == 0.5, "L5/10 3oak");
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
  CHECK(cfg.baseRespinStart == 3, "base respin start 3");
  CHECK(cfg.bonusReelSpins == 3, "bonus reel spins 3");
  CHECK(cfg.pCollectorLand == 0.2, "default pCollectorLand 0.2");
  const auto expectW = defaultCoinCountW();
  for (int i = 0; i < 7; ++i)
    CHECK(cfg.coinCountW[static_cast<size_t>(i)] == expectW[static_cast<size_t>(i)],
          "default coinCountW matches authored weights");
  CHECK(cfg.coinCountW[0] == expectW[0] && cfg.coinCountW[6] == expectW[6],
        "coinCountW endpoints match defaultCoinCountW()");
  CHECK(BOARD_COIN_VALUE_W().size() == 14, "board coin value table size 14");
  const auto expectRW = defaultRespinCoinCountW();
  for (int i = 0; i < 4; ++i)
    CHECK(cfg.respinCoinCountW[static_cast<size_t>(i)] == expectRW[static_cast<size_t>(i)],
          "default respinCoinCountW matches authored weights");
  CHECK(cfg.respinCoinCountW[0] == expectRW[0] && cfg.respinCoinCountW[3] == expectRW[3],
        "respinCoinCountW endpoints match defaultRespinCoinCountW()");
  CHECK(RESPIN_COIN_VALUE_W().size() == 14, "respin coin value table size 14");
  CHECK(RESPIN_COIN_VALUE_W()[0].first == 0.2 && RESPIN_COIN_VALUE_W()[0].second == 5000.0,
        "respin coin 0.2 odds 5000");
  CHECK(modeName(SimMode::Main) == std::string("main"), "modeName main");
  CHECK(modeName(SimMode::Respin) == std::string("respin"), "modeName respin");
  CHECK(modeName(SimMode::CashFall) == std::string("cashfall"), "modeName cashfall");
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
  for (const auto& it : BOARD_COIN_VALUE_W())
    if (it.first == v) return true;
  return false;
}

static bool isRespinCoinCashValue(double v) {
  for (const auto& it : RESPIN_COIN_VALUE_W())
    if (it.first == v) return true;
  return false;
}

static void test_coin_mult_tables() {
  CHECK(COIN_VALUES().size() == 12, "proto coin value table size");
  CHECK(MULT_VALUES().size() == 10, "mult value table size");
  CHECK(BOARD_COIN_VALUE_W().size() == 14, "board coin value table size");
  CHECK(RESPIN_COIN_VALUE_W().size() == 14, "respin coin value table size");
  Rng rng(7);
  const double cv = pickCoinValue(rng);
  bool found = false;
  for (double v : COIN_VALUES())
    if (v == cv) found = true;
  CHECK(found, "pickCoinValue returns a table entry");
  const int mv = pickMultValue(rng);
  found = false;
  for (int v : MULT_VALUES())
    if (v == mv) found = true;
  CHECK(found, "pickMultValue returns a table entry");
  for (int i = 0; i < 200; ++i) {
    const double cash = pickBoardCoinCashValue(rng);
    CHECK(isBoardCoinCashValue(cash), "board coin cash is a table value");
  }
  for (int i = 0; i < 200; ++i) {
    const double cash = pickRespinCoinCashValue(rng);
    CHECK(isRespinCoinCashValue(cash), "respin coin cash is a table value");
  }
  // Relative mass: count 0 weight 50 / sum 110 — not forced to 0.
  int counts[7] = {};
  for (int i = 0; i < 11000; ++i) {
    const int c = pickCoinCount(rng, defaultCoinCountW());
    CHECK(c >= 0 && c <= 6, "coin count in 0..6");
    counts[c]++;
  }
  CHECK(counts[0] > counts[1] && counts[1] > counts[6],
        "coinCountW skews toward lower counts");
  int rcounts[4] = {};
  for (int i = 0; i < 11000; ++i) {
    const int c = pickRespinCoinCount(rng, defaultRespinCoinCountW());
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

static void test_cashfall_stub_zero() {
  Rng rng(1);
  Config cfg = Config::defaults();
  Stats st{};
  FeatureResult f = playCashFall(rng, cfg, st, cfg.maxWinX);
  CHECK(f.boardX == 0.0 && f.steps == 0, "Cash-Fall stub returns zero");
}

static void test_play_base_round_default_knobs() {
  Rng rng(1);
  Config cfg = Config::defaults();
  Stats st{};
  // Defaults now land collectors/coins; force them off for a pays/wild-only board.
  cfg.pCollectorLand = 0.0;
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
  cfg.respinCoinCountW = {{1.0, 0, 0, 0}}; // always 0 new coins → 3 empty steps → collect
  Board g = forcedCollectorBoard(3, 2.0);
  const int held = lockTriggerCoinsAndCollectors(g);
  CHECK(held == 3, "locked 3 trigger coins");
  CHECK(countArmedCollectors(g) == 1, "collector armed");
  CoinRespinResult cr = playCoinRespin(rng, cfg, g, 1);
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
  cfg.respinCoinCountW = {{1.0, 0, 0, 0}}; // 0 new coins → 3 blank steps → collect
  Board g = forcedCollectorBoard(2, 1.5);
  // Leave a wild on an open cell to prove strip-on-entry.
  g[4][2].sym = SymId::W;
  g[4][2].held = false;
  lockTriggerCoinsAndCollectors(g);
  CHECK(!boardIsRespinViewOnly(g), "wild still on open cell before playCoinRespin");
  CoinRespinResult cr = playCoinRespin(rng, cfg, g, 1);
  // Feature completes (board cleared); collect paid from the 2 trigger coins.
  CHECK(cr.collectX == 3.0, "1 collector × sum 3.0× after blanked steps");
  CHECK(cr.steps == 3, "three empty respin steps");
  CHECK(countHeldCoins(cr.board) == 0, "collect cleared board");
}

static void test_coin_respin_new_coins_only_on_open_cells() {
  Rng rng(9);
  Config cfg = Config::defaults();
  cfg.baseRespinStart = 3;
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
  cfg.pCollectorLand = 1.0;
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
  cfg.pCollectorLand = 1.0;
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
  cfg.pCollectorLand = 1.0;
  cfg.coinCountW = {{0, 0, 0, 0, 0, 0, 1.0}}; // always 6 coins
  Stats st{};
  RoundResult res = playBaseRound(rng, cfg, st);
  CHECK(res.cashFall, "exactly 6 coins + collector → Cash-Fall flag");
  CHECK(!res.coinRespin, "exact trigger on base → no Coin Respin");
  CHECK(res.collectWin == 0.0, "no collect pay on Cash-Fall path");
  CHECK(res.bonusWin == 0.0, "Cash-Fall still stubbed (0 credit)");
  CHECK(st.cashFallTrig == 1, "cashFallTrig counted");
  CHECK(countSym(res.board, SymId::CL) == 1, "collector kept if present");
  CHECK(countSym(res.board, SymId::CN) == 6, "six coins remain for carry");
  CHECK(res.heldAtEnd == 6, "heldAtEnd reports 6 coins");
}

static void test_play_base_round_six_coins_without_collector_cashfall() {
  Rng rng(29);
  Config cfg = Config::defaults();
  cfg.pCollectorLand = 0.0;
  cfg.coinCountW = {{0, 0, 0, 0, 0, 0, 1.0}}; // always 6 coins, no CL
  Stats st{};
  RoundResult res = playBaseRound(rng, cfg, st);
  CHECK(res.cashFall, "exactly 6 coins without collector still → Cash-Fall");
  CHECK(!res.coinRespin, "exact trigger on base → no Coin Respin");
  CHECK(countSym(res.board, SymId::CN) == 6, "coins remain for Cash-Fall carry");
  CHECK(countSym(res.board, SymId::CL) == 0, "no collector on board");
  CHECK(res.heldAtEnd == 6, "heldAtEnd 6");
  CHECK(st.cashFallTrig == 1, "cashFallTrig counted");
  CHECK(res.bonusWin == 0.0, "Cash-Fall still stubbed (0 credit)");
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
  cfg.pCollectorLand = 1.0;
  cfg.coinCountW = {{0, 0, 0, 0, 0, 0, 1.0}}; // always request 6
  for (int i = 0; i < 200; ++i) {
    BoardGenResult gen = genBaseBoard(rng, cfg);
    CHECK(gen.coinCountRolled <= 6, "rolled coin count capped at 6");
    CHECK(gen.coinsPlaced <= 6, "placed coins capped at 6");
    CHECK(countSym(gen.board, SymId::CN) <= 6, "board CN count ≤6");
  }
}

static void test_play_base_round_no_collector_clears_coins() {
  Rng rng(17);
  Config cfg = Config::defaults();
  cfg.pCollectorLand = 0.0;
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
  cfg.pCollectorLand = 1.0;
  cfg.coinCountW = {{0, 0, 0, 1.0, 0, 0, 0}}; // always 3 coins
  return cfg;
}

static void test_gen_base_board_order_and_counts() {
  Rng rng(42);
  Config cfg = boardGenTestCfg();
  const BoardGenResult gen = genBaseBoard(rng, cfg);

  CHECK(gen.collectorLanded, "pCollectorLand=1 → collector landed");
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
      CHECK(isBoardCoinCashValue(cell.coinValue),
            "coin cash value from BOARD_COIN_VALUE_W");
    }
  }
}

static void test_gen_base_board_no_collector() {
  Rng rng(3);
  Config cfg = Config::defaults();
  cfg.pCollectorLand = 0.0;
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
  cfg.pCollectorLand = 0.0;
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
  a.recordSpin(0.0, 0.0, 0.0, 0.0);
  Stats b;
  b.recordSpin(2.0, 1.0, 1.0, 0.0);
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
  test_cashfall_stub_zero();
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
