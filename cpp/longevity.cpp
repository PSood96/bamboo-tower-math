// Longevity sampler for the current Bamboo Tower C++ engine.
// Default pack is the existing config.hpp math (CLI -v 96 / omitted -v).
// Does not change weight tables.

#include "sim.hpp"

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

using namespace bambootower;

struct PlayerResult {
  double endCredit = 0.0;
  int rounds = 0;
};

static void usage(const char* argv0) {
  std::cerr
    << "Usage: " << argv0
    << " [--players N] [--spins N] [--bet X] [--action main|ante|bb1|bb3]\n"
    << "       [--start-mult X] [-v 96|94|90.5] [--seed S] [--out FILE]\n"
    << "  --players     Number of players (default: 10000)\n"
    << "  --spins       Maximum paid rounds per player (default: 50)\n"
    << "  --bet         Base bet (default: 1)\n"
    << "  --action      main (default) | ante | bb1 | bb3\n"
    << "  --start-mult  Starting balance as a multiple of --bet (default: 100)\n"
    << "  -v/--variant  RTP pack: 96 / default (config.hpp) | 94 | 90.5\n"
    << "  --seed        RNG seed (default: 1)\n"
    << "  --out         Per-player dump (default: results/longevity_{action}_{spins}.txt; '-' = none)\n"
    << "\n"
    << "Each player starts with start-mult × bet and repeats the chosen action until\n"
    << "the spin limit or until the balance cannot pay the next action stake.\n"
    << "Main stake = bet, Ante = 1.5 × bet, BB1 = 75 × bet, BB3 = 300 × bet.\n";
}

static bool parseAction(const std::string& s, SimMode& out) {
  if (s == "main") { out = SimMode::Main; return true; }
  if (s == "ante") { out = SimMode::Ante; return true; }
  if (s == "bb1") { out = SimMode::BB1; return true; }
  if (s == "bb3") { out = SimMode::BB3; return true; }
  return false;
}

static long long parseLL(const char* flag, const std::string& s) {
  try {
    size_t used = 0;
    const long long v = std::stoll(s, &used);
    if (used == s.size()) return v;
  } catch (...) {
  }
  std::cerr << "Invalid value for " << flag << ": '" << s << "'\n";
  std::exit(1);
}

static double parseDouble(const char* flag, const std::string& s) {
  try {
    size_t used = 0;
    const double v = std::stod(s, &used);
    if (used == s.size()) return v;
  } catch (...) {
  }
  std::cerr << "Invalid value for " << flag << ": '" << s << "'\n";
  std::exit(1);
}

static void printBucket(const char* label, long long hits, long long players) {
  const double pct = players > 0 ? 100.0 * static_cast<double>(hits) / static_cast<double>(players) : 0.0;
  std::cout << std::fixed << std::setprecision(4)
            << label << '\t' << hits << '\t' << pct << "%\n";
}

int main(int argc, char** argv) {
  long long players = 10000;
  int maxSpins = 50;
  double bet = BET;
  double startMult = 100.0;
  SimMode mode = SimMode::Main;
  std::string variantTag = "96";
  std::uint64_t seed = 1;
  std::string outPath;

  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    auto need = [&](const char* flag) -> std::string {
      if (i + 1 >= argc) {
        std::cerr << "Missing value for " << flag << "\n";
        usage(argv[0]);
        std::exit(1);
      }
      return argv[++i];
    };
    if (a == "--players") players = parseLL("--players", need("--players"));
    else if (a == "--spins") maxSpins = static_cast<int>(parseLL("--spins", need("--spins")));
    else if (a == "--bet") bet = parseDouble("--bet", need("--bet"));
    else if (a == "--start-mult") startMult = parseDouble("--start-mult", need("--start-mult"));
    else if (a == "--action" || a == "--mode") {
      if (!parseAction(need("--action"), mode)) {
        std::cerr << "Unknown action\n";
        usage(argv[0]);
        return 1;
      }
    } else if (a == "-v" || a == "--variant") {
      variantTag = need(a.c_str());
    } else if (a == "--seed") {
      seed = static_cast<std::uint64_t>(parseLL("--seed", need("--seed")));
    } else if (a == "--out") {
      outPath = need("--out");
    } else if (a == "-h" || a == "--help") {
      usage(argv[0]);
      return 0;
    } else {
      std::cerr << "Unknown arg: " << a << "\n";
      usage(argv[0]);
      return 1;
    }
  }

  if (players <= 0 || maxSpins <= 0 || bet <= 0.0 || startMult <= 0.0) {
    std::cerr << "--players, --spins, --bet, and --start-mult must be > 0\n";
    return 1;
  }
  if (!setRtpVariant(variantTag)) {
    std::cerr << "Unknown variant '" << variantTag << "' (use 96, 94, or 90.5)\n";
    return 1;
  }

  Config cfg = Config::forMode(mode);
  cfg.bet = bet;
  const double stake = stakeForMode(mode, cfg);
  const double startCredit = startMult * bet;
  (void)PAYLINES().size();

  std::vector<PlayerResult> rows;
  rows.reserve(static_cast<size_t>(players));

  long long below = 0, equal = 0, above = 0;
  long long above125 = 0, above150 = 0, above175 = 0, above200 = 0;
  long long stoppedEarly = 0;
  long long roundsSum = 0;
  double totalWin = 0.0;
  double totalStake = 0.0;

  for (long long p = 0; p < players; ++p) {
    Rng rng(workerSeed(seed, static_cast<unsigned>(p)));
    Stats st;
    double credit = startCredit;
    int rounds = 0;
    while (rounds < maxSpins && credit + 1e-9 >= stake) {
      credit = round2(credit - stake);
      const RoundResult res = playSpin(mode, rng, cfg, st);
      credit = round2(credit + res.total);
      totalWin += res.total;
      totalStake += stake;
      ++rounds;
    }
    rows.push_back(PlayerResult{credit, rounds});
    roundsSum += rounds;
    if (rounds < maxSpins) ++stoppedEarly;
    if (credit < startCredit) ++below;
    else if (credit > startCredit) ++above;
    else ++equal;
    if (credit > startCredit * 1.25) ++above125;
    if (credit > startCredit * 1.50) ++above150;
    if (credit > startCredit * 1.75) ++above175;
    if (credit > startCredit * 2.00) ++above200;
  }

  if (outPath.empty()) {
    outPath = std::string("results/longevity_") + modeName(mode) + "_"
      + std::to_string(maxSpins) + ".txt";
  }
  if (outPath != "-") {
    namespace fs = std::filesystem;
    const fs::path p(outPath);
    if (p.has_parent_path() && !p.parent_path().empty()) {
      std::error_code ec;
      fs::create_directories(p.parent_path(), ec);
      if (ec) {
        std::cerr << "Failed to create directory " << p.parent_path().string()
                  << ": " << ec.message() << "\n";
        return 1;
      }
    }
    std::ofstream out(outPath);
    if (!out) {
      std::cerr << "Failed to write " << outPath << "\n";
      return 1;
    }
    out << "finalCredit\tnGames\n";
    out << std::fixed << std::setprecision(2);
    for (const auto& row : rows) out << row.endCredit << '\t' << row.rounds << '\n';
  }

  const double avgRounds = static_cast<double>(roundsSum) / static_cast<double>(players);
  const double rtp = totalStake > 0.0 ? 100.0 * totalWin / totalStake : 0.0;

  std::cout << std::fixed << std::setprecision(4);
  std::cout << "variant=" << (activeRtpVariant() == RtpVariant::VDefault ? "96" : rtpVariantTag()) << "\n";
  std::cout << "pack=" << rtpVariantTag() << "\n";
  std::cout << "action=" << modeName(mode) << "\n";
  std::cout << "players=" << players << "\n";
  std::cout << "max_spins=" << maxSpins << "\n";
  std::cout << "bet=" << bet << "\n";
  std::cout << "stake=" << stake << "\n";
  std::cout << "start_credit=" << startCredit << "\n";
  std::cout << "avg_rounds=" << avgRounds << "\n";
  std::cout << "stopped_early\t" << stoppedEarly << '\t'
            << (100.0 * static_cast<double>(stoppedEarly) / static_cast<double>(players)) << "%\n";
  printBucket("below_start", below, players);
  printBucket("equal_start", equal, players);
  printBucket("above_start", above, players);
  printBucket("above_1.25x_start", above125, players);
  printBucket("above_1.5x_start", above150, players);
  printBucket("above_1.75x_start", above175, players);
  printBucket("above_2x_start", above200, players);
  std::cout << "totalWin=" << totalWin << "\n";
  std::cout << "totalStake=" << totalStake << "\n";
  std::cout << "RTP=" << rtp << "%\n";
  if (outPath != "-") std::cout << "wrote " << outPath << "\n";
  return 0;
}
