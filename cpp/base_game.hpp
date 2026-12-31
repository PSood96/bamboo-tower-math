#pragma once

/**
 * Bamboo Tower base game — board gen + line eval + Coin Respin wiring.
 *
 * Base board-gen order (user-specified):
 *   1. Empty board
 *   2. Roll collector land (cfg.pCollector — not a reel weight table)
 *   3. If yes, place one collector on a random empty cell
 *   4. Roll coin count 0..6 (Config::coinCountW)
 *   5. Place that many coins on empty cells only; cash from baseCoinValueW
 *   6. Fill remaining EM cells with normal symbols (pays + wild) from reelsets
 *
 * Coins never overwrite an already-present symbol (empty cells only after
 * collector placement). Hard cap: base board never has >6 coins (gen clamps
 * to 0..6; >6 is a fatal logic error). After line eval (award lines first):
 * exactly 6 held coins → fs1 / Cash-Fall (collector optional; kept on entry;
 * those same coins cascade into same-reel tower bottoms, values unchanged).
 * Else if collector + ≥1 and <6 → Coin Respin (never upgrades to fs1).
 * Else, with 1..5 coins, roll panda random Cash-Fall, then panda random Coin Respin.
 * If neither triggers, clear transient coins / lone CL.
 */

#include "bonus_game.hpp"
#include "config.hpp"
#include "rng.hpp"
#include "stats.hpp"
#include "types.hpp"

#include <stdexcept>
#include <utility>
#include <vector>

namespace bambootower {

struct LineEvalResult {
  double totalX = 0.0; // × total bet
  std::vector<LineWin> wins;
};

struct BoardGenResult {
  Board board{};
  bool collectorLanded = false;
  int collectorCol = -1;
  int collectorRow = -1;
  int coinCountRolled = 0;  // requested before clamp to free cells
  int coinsPlaced = 0;
  std::string reelsetId;
};

/**
 * Evaluate 30 fixed paylines on a base board (proto evaluateLines).
 * Pays are × total bet. All-wild run pays as top symbol H1 (FIRE7).
 */
inline LineEvalResult evaluateLines(const Board& board, const Config& cfg) {
  LineEvalResult out;
  const auto& lines = PAYLINES();
  for (size_t li = 0; li < lines.size(); ++li) {
    const auto& rowPerReel = lines[li];
    SymId symbols[COLS];
    for (int c = 0; c < COLS; ++c) {
      const int r = rowPerReel[static_cast<size_t>(c)];
      symbols[c] = board[static_cast<size_t>(c)][static_cast<size_t>(r)].sym;
    }

    SymId anchor = SymId::EM;
    for (int c = 0; c < COLS; ++c) {
      if (!isWild(symbols[c])) {
        anchor = symbols[c];
        break;
      }
    }
    if (anchor == SymId::EM) anchor = SymId::H1; // all wild → top pay
    if (!isPaySym(anchor)) continue;             // feature anchor → no line

    int runLen = 0;
    for (int c = 0; c < COLS; ++c) {
      if (symbols[c] == anchor || isWild(symbols[c])) ++runLen;
      else break;
    }
    if (runLen < 3) continue;

    const double payX = paytableTotalBet(anchor, runLen);
    if (payX <= 0.0) continue;

    LineWin w;
    w.payline = static_cast<int>(li) + 1;
    w.symbol = anchor;
    w.oak = runLen;
    w.payX = payX;
    out.wins.push_back(w);
    out.totalX = round2(out.totalX + payX);
  }
  (void)cfg;
  return out;
}

inline Board blankBoard(SymId fill = SymId::EM) {
  Board g{};
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r)
      g[static_cast<size_t>(c)][static_cast<size_t>(r)].sym = fill;
  return g;
}

/** Count cells with a given symbol. */
inline int countSym(const Board& g, SymId id) {
  int n = 0;
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r)
      if (g[static_cast<size_t>(c)][static_cast<size_t>(r)].sym == id) ++n;
  return n;
}

/**
 * Base board hard cap: never more than HELD_BONUS_TRIGGER (6) coins.
 * Call after gen and before base feature branch. Coin Respin may exceed 6.
 */
inline void requireBaseBoardCoinCap(int coinCount) {
  if (coinCount > HELD_BONUS_TRIGGER) {
    throw std::logic_error(
        "bamboo-tower: base board has more than 6 coins (hard cap)");
  }
}

/** Empty (EM) cell coordinates — collector/coin placement targets. */
inline std::vector<std::pair<int, int>> emptyCells(const Board& g) {
  std::vector<std::pair<int, int>> out;
  out.reserve(static_cast<size_t>(COLS * ROWS));
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r)
      if (g[static_cast<size_t>(c)][static_cast<size_t>(r)].sym == SymId::EM)
        out.emplace_back(c, r);
  return out;
}

/**
 * Fill remaining EM cells with pays + wild only.
 * Uses reelset column weights when present (Main1/Main2); otherwise
 * scaffold pool (`pickScaffoldNormal`) for empty columns only.
 * Skips held cells.
 */
inline std::string fillRemainingNormals(Board& g, Rng& rng, const Config& cfg) {
  const Reelset& rs = pickReelset(rng, cfg);
  for (int c = 0; c < COLS; ++c) {
    for (int r = 0; r < ROWS; ++r) {
      Cell& cell = g[static_cast<size_t>(c)][static_cast<size_t>(r)];
      if (cell.held) continue;
      if (cell.sym != SymId::EM) continue;
      cell.sym = pickNormalFromReel(rng, rs, c);
      cell.coinValue = 0.0;
      cell.multHits = 0;
      cell.rolledMult = 0;
    }
  }
  return rs.id;
}

/**
 * Base board generation — ordered flow.
 * Driven by Config knobs + reelsets; does not edit weight tables.
 */
inline BoardGenResult genBaseBoard(Rng& rng, const Config& cfg) {
  BoardGenResult out;

  // 1. Empty board
  out.board = blankBoard(SymId::EM);

  // 2–3. Collector land?
  out.collectorLanded = rng.chance(cfg.pCollector);
  if (out.collectorLanded) {
    auto free = emptyCells(out.board);
    if (!free.empty()) {
      const auto& pos = free[static_cast<size_t>(rng.nextInt(static_cast<int>(free.size())))];
      out.collectorCol = pos.first;
      out.collectorRow = pos.second;
      Cell& cell = out.board[static_cast<size_t>(pos.first)][static_cast<size_t>(pos.second)];
      cell.sym = SymId::CL;
      cell.coinValue = 0.0;
      cell.multHits = 0;
      cell.rolledMult = 0;
      cell.held = false;
    } else {
      out.collectorLanded = false;
    }
  }

  // 4. Coin count 0..6 (hard cap — never roll/place more than 6)
  out.coinCountRolled = pickCoinCount(rng, cfg.coinCountW);
  if (out.coinCountRolled < 0) out.coinCountRolled = 0;
  if (out.coinCountRolled > HELD_BONUS_TRIGGER)
    out.coinCountRolled = HELD_BONUS_TRIGGER;

  // 5. Place coins on empty cells only (never overwrites collector)
  auto free = emptyCells(out.board);
  int toPlace = out.coinCountRolled;
  if (toPlace > static_cast<int>(free.size())) toPlace = static_cast<int>(free.size());
  rng.shuffle(free);
  for (int i = 0; i < toPlace; ++i) {
    const int c = free[static_cast<size_t>(i)].first;
    const int r = free[static_cast<size_t>(i)].second;
    Cell& cell = out.board[static_cast<size_t>(c)][static_cast<size_t>(r)];
    cell.sym = SymId::CN;
    const BaseCoinToken tok = pickBaseCoinToken(rng, cfg);
    cell.coinValue = tok.value;
    cell.multHits = 0;
    cell.rolledMult = 0;
    cell.held = false;
    ++out.coinsPlaced;
  }
  requireBaseBoardCoinCap(out.coinsPlaced);
  requireBaseBoardCoinCap(countSym(out.board, SymId::CN));

  // 6. Fill remaining with normal symbols (reelset or scaffold fallback)
  out.reelsetId = fillRemainingNormals(out.board, rng, cfg);
  requireBaseBoardCoinCap(countSym(out.board, SymId::CN));

  return out;
}

inline bool boostRandomCoin(Rng& rng, std::vector<Coin*>& coins, int maxHits, int mult) {
  std::vector<Coin*> eligible;
  for (Coin* c : coins)
    if (c && c->hits < maxHits) eligible.push_back(c);
  if (eligible.empty()) return false;
  Coin* pick = rng.pick(eligible);
  pick->value = round2(pick->value * static_cast<double>(mult));
  pick->hits++;
  return true;
}

/**
 * Mark trigger-spin coins + collectors as held/armed (proto lock path).
 * Returns held coin count after locking.
 */
inline int lockTriggerCoinsAndCollectors(Board& g) {
  int heldCoins = 0;
  for (int c = 0; c < COLS; ++c) {
    for (int r = 0; r < ROWS; ++r) {
      Cell& cell = g[static_cast<size_t>(c)][static_cast<size_t>(r)];
      if (isCoin(cell.sym)) {
        cell.held = true;
        ++heldCoins;
      } else if (isCollector(cell.sym)) {
        cell.held = true; // armed — stays locked through Coin Respin
      }
    }
  }
  return heldCoins;
}

/**
 * Same 6-coin carry a natural base→fs1 entry would get.
 *
 * Only the draws fs1 needs: optional Collector (Main pCollector + cell), then
 * exactly 6 coins on empty cells (BASE_COIN_VALUE_W). Count is fixed — no
 * coinCount weighted draw. No reelset id and no EM filler draws (those are
 * unused once only coins are extracted into towers).
 */
inline std::vector<CarryCoin> makeFs1EntryCarryLikeBaseTrigger(Rng& rng) {
  Config entryCfg = Config::forMode(SimMode::Main);
  Board board = blankBoard(SymId::EM);

  // Optional Collector — same as base; occupies a cell so coin placement matches
  // the conditional trigger distribution. Not carried into towers.
  if (rng.chance(entryCfg.pCollector)) {
    auto free = emptyCells(board);
    if (!free.empty()) {
      const auto& pos =
          free[static_cast<size_t>(rng.nextInt(static_cast<int>(free.size())))];
      Cell& cell = board[static_cast<size_t>(pos.first)][static_cast<size_t>(pos.second)];
      cell.sym = SymId::CL;
      cell.coinValue = 0.0;
      cell.multHits = 0;
      cell.rolledMult = 0;
      cell.held = false;
    }
  }

  // Fixed 6 coins — no pickCoinCount draw.
  auto free = emptyCells(board);
  int toPlace = HELD_BONUS_TRIGGER;
  if (toPlace > static_cast<int>(free.size()))
    toPlace = static_cast<int>(free.size());
  rng.shuffle(free);
  for (int i = 0; i < toPlace; ++i) {
    const int c = free[static_cast<size_t>(i)].first;
    const int r = free[static_cast<size_t>(i)].second;
    Cell& cell = board[static_cast<size_t>(c)][static_cast<size_t>(r)];
    cell.sym = SymId::CN;
    cell.coinValue = pickBaseCoinCashValue(rng, entryCfg);
    cell.multHits = 0;
    cell.rolledMult = 0;
    cell.held = false;
  }

  const int heldCoins = lockTriggerCoinsAndCollectors(board);
  requireBaseBoardCoinCap(heldCoins);
  auto carry = extractCarryCoins(board);
  if (static_cast<int>(carry.size()) != HELD_BONUS_TRIGGER) {
    throw std::logic_error(
        "bamboo-tower: BB1/base-entry carry must be exactly 6 coins");
  }
  return carry;
}

/** BB1 buy → fs1 with the same 6-coin carry as a natural base trigger. */
inline FeatureResult playBb1Buy(Rng& rng, const Config& cfg, Stats& st,
                                double capX) {
  const auto carry = makeFs1EntryCarryLikeBaseTrigger(rng);
  return playFs1(rng, cfg, st, capX, carry, Fs1Entry::Bb1);
}

/** BB3 buy → same 6-coin fs1 entry as BB1; uses BB3 pack tables / 300× cost. */
inline FeatureResult playBb3Buy(Rng& rng, const Config& cfg, Stats& st,
                                double capX) {
  const auto carry = makeFs1EntryCarryLikeBaseTrigger(rng);
  return playFs1(rng, cfg, st, capX, carry, Fs1Entry::Bb3);
}

enum class PandaTrigger { None, Bonus, Respin };

/**
 * End of base spin, after line evaluation. Only called outcomes with no natural
 * feature can change. Thrown symbols replace normal symbols, never existing
 * coins or collectors. Placement and coin values follow base board generation.
 */
inline PandaTrigger applyPandaTrigger(Rng& rng, const Config& cfg, Board& g) {
  const int coins = countSym(g, SymId::CN);
  requireBaseBoardCoinCap(coins);
  if (coins < 1 || coins >= HELD_BONUS_TRIGGER) return PandaTrigger::None;
  if (countSym(g, SymId::CL) >= 1) return PandaTrigger::None;
  if (cfg.pandaForce == PandaForce::NoTrigger) return PandaTrigger::None;

  PandaTrigger trigger = PandaTrigger::None;
  if (cfg.pandaForce == PandaForce::Bonus) {
    trigger = PandaTrigger::Bonus;
  } else if (cfg.pandaForce == PandaForce::Respin) {
    trigger = PandaTrigger::Respin;
  } else if (rng.chance(cfg.pandaBonusP[static_cast<size_t>(coins)])) {
    trigger = PandaTrigger::Bonus;
  } else if (rng.chance(cfg.pandaRespinP)) {
    trigger = PandaTrigger::Respin;
  }
  if (trigger == PandaTrigger::None) return trigger;

  std::vector<std::pair<int, int>> free;
  free.reserve(static_cast<size_t>(COLS * ROWS));
  for (int c = 0; c < COLS; ++c)
    for (int r = 0; r < ROWS; ++r) {
      const SymId s = g[static_cast<size_t>(c)][static_cast<size_t>(r)].sym;
      if (!isCoin(s) && !isCollector(s)) free.emplace_back(c, r);
    }

  if (trigger == PandaTrigger::Bonus) {
    const int toPlace = HELD_BONUS_TRIGGER - coins;
    if (toPlace > static_cast<int>(free.size()))
      throw std::logic_error("bamboo-tower: not enough cells for panda coins");
    rng.shuffle(free);
    for (int i = 0; i < toPlace; ++i) {
      const auto& pos = free[static_cast<size_t>(i)];
      Cell& cell = g[static_cast<size_t>(pos.first)][static_cast<size_t>(pos.second)];
      cell = Cell{};
      cell.sym = SymId::CN;
      cell.coinValue = pickBaseCoinToken(rng, cfg).value;
    }
  } else {
    if (free.empty())
      throw std::logic_error("bamboo-tower: no cell for panda collector");
    const auto& pos = free[static_cast<size_t>(rng.nextInt(static_cast<int>(free.size())))];
    Cell& cell = g[static_cast<size_t>(pos.first)][static_cast<size_t>(pos.second)];
    cell = Cell{};
    cell.sym = SymId::CL;
  }
  return trigger;
}

/**
 * One paid base round.
 * Board gen + lines live; Coin Respin live; fs1 state machine live (payout
 * scaffold 0 until math authored). Base-only trigger: exactly 6 held coins;
 * never from Coin Respin. Base board with >6 coins is a fatal error.
 */
inline RoundResult playBaseRound(Rng& rng, const Config& cfg, Stats& st) {
  RoundResult res;
  BoardGenResult gen = genBaseBoard(rng, cfg);
  if (cfg.pandaForce == PandaForce::Bonus || cfg.pandaForce == PandaForce::Respin) {
    // Debug cheat: sample an eligible initial board, as the prototype does.
    int attempts = 1;
    while (gen.coinsPlaced < 1 || gen.coinsPlaced >= HELD_BONUS_TRIGGER ||
           countSym(gen.board, SymId::CL) > 0) {
      if (attempts++ >= 200000)
        throw std::logic_error("bamboo-tower: could not sample an eligible board for panda cheat");
      gen = genBaseBoard(rng, cfg);
    }
  }
  res.board = gen.board;
  st.noteBaseBoard(gen.collectorLanded, gen.coinsPlaced, gen.reelsetId);

  const LineEvalResult lines = evaluateLines(gen.board, cfg);
  res.lineWin = round2(lines.totalX * cfg.bet);
  st.baseWon = round2(st.baseWon + res.lineWin);
  for (const LineWin& w : lines.wins)
    st.noteLineWin(static_cast<int>(w.symbol), w.oak, w.payX, cfg.bet);

  // After lines: hold candidates are coins (+ collectors) on this board.
  int heldCoins = lockTriggerCoinsAndCollectors(res.board);
  requireBaseBoardCoinCap(heldCoins);
  int armed = countArmedCollectors(res.board);
  const int bonusTrigger =
      cfg.heldBonusTrigger > 0 ? cfg.heldBonusTrigger : HELD_BONUS_TRIGGER;

  if (heldCoins != bonusTrigger) {
    const PandaTrigger panda = applyPandaTrigger(rng, cfg, res.board);
    if (panda != PandaTrigger::None) {
      res.pandaBonus = panda == PandaTrigger::Bonus;
      res.pandaRespin = panda == PandaTrigger::Respin;
      heldCoins = lockTriggerCoinsAndCollectors(res.board);
      armed = countArmedCollectors(res.board);
    }
  }

  if (heldCoins == bonusTrigger) {
    // Exactly 6 held coins → fs1 (collector presence irrelevant; kept on entry).
    res.cashFall = true;
    st.cashFallTrig++;
    const std::vector<CarryCoin> carry = extractCarryCoins(res.board);
    const double lineX = cfg.bet > 0.0 ? res.lineWin / cfg.bet : 0.0;
    const double capLeft = cfg.maxWinX - lineX;
    FeatureResult feat = playFs1(rng, cfg, st, capLeft, carry);
    res.featureX = feat.boardX;
    res.fs1Steps = feat.steps;
    res.bonusWin = round2(feat.boardX * cfg.bet);
    st.featureWon = round2(st.featureWon + res.bonusWin);
    if (res.pandaBonus) {
      st.pandaBonus.hits++;
      st.pandaBonus.won = round2(st.pandaBonus.won + res.bonusWin);
    }
    if (feat.winCapReached) {
      res.winCapReached = true;
      st.maxWinCap.hits++;
      st.maxWinCap.won = round2(st.maxWinCap.won + res.bonusWin);
    }
    // Coins consumed into towers (then forfeited under scaffold); clear board.
    clearHeldFeatureCells(res.board);
    res.heldAtEnd = 0;
  } else if (countSym(res.board, SymId::CL) >= 1 && armed >= 1 && heldCoins >= 1 &&
             heldCoins < bonusTrigger) {
    // Coin Respin starts only when the base board itself has ≥1 Collector
    // and ≥1 coin, with fewer than 6 coins. The land flag alone is not enough.
    // Never upgrades to fs1 mid/after respin. Collector alone does not trigger.
    // The respin board does not start another respin from its own result.
    res.coinRespin = true;
    CoinRespinResult cr = playCoinRespin(rng, cfg, res.board, armed);
    res.board = cr.board;
    res.collectWin = round2(cr.collectX * cfg.bet);
    res.heldAtEnd = cr.heldAtEnd;
    st.collectWon = round2(st.collectWon + res.collectWin);
    st.collectTrig++; // armed-collector sweep resolved
    if (res.pandaRespin) {
      st.pandaRespin.hits++;
      st.pandaRespin.won = round2(st.pandaRespin.won + res.collectWin);
    }
  } else {
    // No feature: no collector, or collector with 0 coins (<6) — transient
    // coins / lone collector do not carry.
    clearHeldFeatureCells(res.board);
    res.heldAtEnd = 0;
  }

  res.total = round2(res.lineWin + res.collectWin + res.bonusWin);
  res.totalX = cfg.bet > 0.0 ? round2(res.total / cfg.bet) : 0.0;
  if (res.totalX > cfg.maxWinX) {
    res.totalX = cfg.maxWinX;
    res.total = round2(res.totalX * cfg.bet);
    res.winCapReached = true;
    st.maxWinCap.hits++;
    st.maxWinCap.won = round2(st.maxWinCap.won + res.total);
  }
  return res;
}

} // namespace bambootower
