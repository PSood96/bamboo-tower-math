#include "sim.hpp"

#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

using namespace bambootower;

static void usage(const char* argv0) {
  std::cerr
    << "Usage: " << argv0
    << " [--mode main|ante|respin|cashfall|fs1|bb1|bb3] [-v 94|90.5] [--spins N] [--seed S] [--threads T] [--out FILE]\n"
    << "  --mode     main (default) | ante (base, stake 1.5×) | respin | cashfall|fs1 (force fs1) | bb1 (buy → fs1) | bb3 (buy → fs1)\n"
    << "             Each mode loads its own reelsetW pack; reelset defs shared.\n"
    << "  -v/--variant  RTP pack: default (config.hpp) | 94 (config_94) | 90.5 (config_905)\n"
    << "             Applies to every mode for this run. No -v keeps the existing config.\n"
    << "  --spins    Number of paid rounds (default: 100000)\n"
    << "  --seed     RNG seed (default: 1)\n"
    << "  --threads  Worker threads (default: hardware concurrency; 0 = auto)\n"
    << "  --out      Stats dump (default: results/bamboo_tower_{mode}_stats.txt; 94/90.5 add _v94 / _v90.5; '-' = stdout only)\n"
    << "  --force panda-bonus|panda-respin\n"
    << "             Debug cheat for main/ante/respin: sample 1-5 coins without a Collector\n"
    << "             and force the selected panda trigger.\n"
    << "\n"
    << "Bamboo Tower — Coin Collector · Cash-Fall Towers (fs1).\n"
    << "  Base: 5×3 · 30 lines · held coins · Collector → Coin Respin (live).\n"
    << "  Exactly 6 held coins → fs1 Cash-Fall (base only; CL optional; >6 fatal).\n"
    << "  BB1 buys into fs1 with the same 6-coin carry as a natural trigger (cost default 75×).\n"
    << "  BB3 is the same buy flow as BB1 for now (separate copied tables; cost default 300×).\n"
    << "  Ante plays like Main with its own copied tables (cost default 1.5×).\n"
    << "  Base Main1/Main2 reelsets authored; Respin/Bonus packs empty until asked.\n";
}

static std::string defaultStatsPath(SimMode mode) {
  std::string path = std::string("results/bamboo_tower_") + modeName(mode);
  if (activeRtpVariant() != RtpVariant::VDefault)
    path += std::string("_v") + rtpVariantTag();
  path += "_stats.txt";
  return path;
}

static bool writeStatsFile(const std::string& path, const std::string& body) {
  namespace fs = std::filesystem;
  const fs::path p(path);
  if (p.has_parent_path() && !p.parent_path().empty()) {
    std::error_code ec;
    fs::create_directories(p.parent_path(), ec);
    if (ec) {
      std::cerr << "Failed to create directory " << p.parent_path().string()
                << ": " << ec.message() << "\n";
      return false;
    }
  }
  std::ofstream f(path);
  if (!f) {
    std::cerr << "Failed to write " << path << "\n";
    return false;
  }
  f << body;
  if (!f) {
    std::cerr << "Failed to write " << path << "\n";
    return false;
  }
  return true;
}

[[noreturn]] static void badValue(const char* flag, const std::string& s) {
  std::cerr << "Invalid value for " << flag << ": '" << s << "'\n";
  std::exit(1);
}

static long long parseLL(const char* flag, const std::string& s) {
  try {
    size_t used = 0;
    const long long v = std::stoll(s, &used);
    if (used == s.size()) return v;
  } catch (const std::exception&) {
  }
  badValue(flag, s);
}

static unsigned long long parseULL(const char* flag, const std::string& s) {
  try {
    size_t used = 0;
    const unsigned long long v = std::stoull(s, &used);
    if (used == s.size()) return v;
  } catch (const std::exception&) {
  }
  badValue(flag, s);
}

static bool parseMode(const std::string& s, SimMode& out) {
  if (s == "main") { out = SimMode::Main; return true; }
  if (s == "ante") { out = SimMode::Ante; return true; }
  if (s == "respin") { out = SimMode::Respin; return true; }
  if (s == "cashfall" || s == "fs1" || s == "bonus") {
    out = SimMode::CashFall;
    return true;
  }
  if (s == "bb1" || s == "bb") {
    out = SimMode::BB1;
    return true;
  }
  if (s == "bb3") {
    out = SimMode::BB3;
    return true;
  }
  return false;
}

int main(int argc, char** argv) {
  SimOptions opts;
  std::string outPath;
  std::string variantTag;
  PandaForce pandaForce = PandaForce::None;

  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    auto need = [&](const char* flag) -> std::string {
      if (i + 1 >= argc) {
        std::cerr << "Missing value for " << flag << "\n";
        usage(argv[0]);
        std::exit(1);
      }
      return argv[++i];
    };
    if (a == "--mode") {
      if (!parseMode(need("--mode"), opts.mode)) {
        std::cerr << "Unknown mode\n";
        usage(argv[0]);
        return 1;
      }
    } else if (a == "-v" || a == "--variant") {
      variantTag = need(a.c_str());
    } else if (a == "--spins") {
      opts.spins = parseLL("--spins", need("--spins"));
    } else if (a == "--seed") {
      opts.seed = static_cast<std::uint64_t>(parseULL("--seed", need("--seed")));
    } else if (a == "--threads" || a == "-j") {
      opts.threads = static_cast<int>(parseLL("--threads", need("--threads")));
    } else if (a == "--out") {
      outPath = need("--out");
    } else if (a == "--force") {
      const std::string v = need("--force");
      if (v == "panda-bonus") pandaForce = PandaForce::Bonus;
      else if (v == "panda-respin") pandaForce = PandaForce::Respin;
      else badValue("--force", v);
    } else if (a == "-h" || a == "--help") {
      usage(argv[0]);
      return 0;
    } else {
      std::cerr << "Unknown arg: " << a << "\n";
      usage(argv[0]);
      return 1;
    }
  }

  if (!variantTag.empty() && !setRtpVariant(variantTag)) {
    std::cerr << "Unknown variant '" << variantTag << "' (use 94 or 90.5; omit -v for the default config)\n";
    usage(argv[0]);
    return 1;
  }
  opts.cfg = Config::forMode(opts.mode);
  std::cerr << "variant=" << rtpVariantTag() << "\n";
  if (pandaForce != PandaForce::None) {
    if (opts.mode != SimMode::Main && opts.mode != SimMode::Ante &&
        opts.mode != SimMode::Respin)
      badValue("--force", "requires --mode main, ante, or respin");
    opts.cfg.pandaForce = pandaForce;
  }

  if (opts.spins <= 0) {
    std::cerr << "--spins must be > 0\n";
    return 1;
  }
  if (opts.threads < 0) {
    std::cerr << "--threads must be >= 0 (0 = auto)\n";
    return 1;
  }

  (void)PAYLINES().size();

  SimReport report = runSim(opts);
  const std::string body = formatReport(report);
  std::cout << body;

  if (outPath != "-") {
    if (outPath.empty()) outPath = defaultStatsPath(opts.mode);
    if (!writeStatsFile(outPath, body)) return 1;
    std::cerr << "Wrote stats to " << outPath << "\n";
  }
  return 0;
}
