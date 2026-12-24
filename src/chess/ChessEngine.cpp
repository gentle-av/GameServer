#include "chess/ChessEngine.h"
#include "chess/ChessLevelProvider.h"
#include "chess/UciOutputParser.h"
#include "chess/UciProcessRunner.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <sstream>
#include <unistd.h>

ChessLevelConfig ChessEngine::getLevelConfig(int level) const {
  return ChessLevelProvider::getConfig(level);
}

ChessMoveResult
ChessEngine::computeBestMove(int level, const std::vector<std::string> &moves,
                             const std::string &fen) {
  struct RequestGuard {
    std::atomic<int> &counter;
    explicit RequestGuard(std::atomic<int> &c) : counter(c) {
      counter.fetch_add(1, std::memory_order_relaxed);
    }
    ~RequestGuard() { counter.fetch_sub(1, std::memory_order_relaxed); }
  } guard(activePlayerRequests);
  ChessLevelConfig cfg = ChessLevelProvider::getConfig(level);
  if (access(cfg.binaryPath.c_str(), X_OK) != 0) {
    return {false,
            "",
            "",
            cfg.title,
            cfg.approxElo,
            0,
            "Engine binary not found: " + cfg.binaryPath};
  }
  std::ostringstream posCmd;
  if (!fen.empty()) {
    if (!UciOutputParser::isValidFen(fen)) {
      return {false, "", "", cfg.title, cfg.approxElo, 0, "Invalid FEN string"};
    }
    posCmd << "position fen " << fen;
  } else {
    posCmd << "position startpos";
  }
  if (!moves.empty()) {
    posCmd << " moves";
    for (const auto &m : moves) {
      if (!UciOutputParser::isValidUciMove(m)) {
        return {false,
                "",
                "",
                cfg.title,
                cfg.approxElo,
                0,
                "Invalid UCI move: " + m};
      }
      posCmd << ' ' << m;
    }
  }
  UciSearchOutput out;
  if (cfg.blunderPercent > 0) {
    static thread_local std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> dist(1, 100);
    if (dist(rng) <= cfg.blunderPercent) {
      out = queryWeakMove(cfg, posCmd.str());
    }
  }
  if (out.bestMove.empty()) {
    out = querySingleMove(cfg, posCmd.str());
  }
  if (out.bestMove.empty() || out.bestMove == "(none)") {
    return {false, "", "", cfg.title, cfg.approxElo, 0, "No legal moves"};
  }
  return {true,      out.bestMove,  out.ponderMove,
          cfg.title, cfg.approxElo, out.scoreCp,
          ""};
}

ChessMoveEvalResult
ChessEngine::evaluatePlayerMove(int level,
                                const std::vector<std::string> &movesBefore,
                                const std::string &playerMoveUci) {
  struct RequestGuard {
    std::atomic<int> &counter;
    explicit RequestGuard(std::atomic<int> &c) : counter(c) {
      counter.fetch_add(1, std::memory_order_relaxed);
    }
    ~RequestGuard() { counter.fetch_sub(1, std::memory_order_relaxed); }
  } guard(activePlayerRequests);
  if (!UciOutputParser::isValidUciMove(playerMoveUci)) {
    return {false, 0, 0, 0, 0, "GOOD", "", "Invalid player UCI move"};
  }
  const std::string evalBin = ChessLevelProvider::resolveBestAvailableBinary();
  if (access(evalBin.c_str(), X_OK) != 0) {
    return {false, 0, 0, 0, 0, "GOOD", "", "Eval engine unavailable"};
  }
  ChessLevelConfig evalCfg{24, "Eval", 3500, evalBin, false,
                           20, 3500,   0,    95,      0};
  std::ostringstream beforeCmd;
  beforeCmd << "position startpos";
  if (!movesBefore.empty()) {
    beforeCmd << " moves";
    for (const auto &m : movesBefore) {
      if (!UciOutputParser::isValidUciMove(m)) {
        return {false, 0, 0, 0, 0, "GOOD", "", "Invalid history move"};
      }
      beforeCmd << ' ' << m;
    }
  }
  UciSearchOutput beforeOut = querySingleMove(evalCfg, beforeCmd.str());
  int evalBefore = beforeOut.scoreCp;
  int evalAfter = evalBefore;
  std::string quality = "BEST";
  int cpLoss = 0;
  if (beforeOut.bestMove == playerMoveUci) {
    cpLoss = 0;
    evalAfter = evalBefore;
  } else {
    std::ostringstream afterCmd;
    afterCmd << beforeCmd.str();
    if (movesBefore.empty()) {
      afterCmd << " moves";
    }
    afterCmd << ' ' << playerMoveUci;
    UciSearchOutput afterOut = querySingleMove(evalCfg, afterCmd.str());
    if (afterOut.bestMove.empty() || afterOut.bestMove == "(none)") {
      evalAfter = 2400;
    } else {
      evalAfter = -afterOut.scoreCp;
    }
    cpLoss = std::max(0, evalBefore - evalAfter);
  }
  int basePoints = 0;
  if (cpLoss <= 15) {
    quality = "BEST";
    basePoints = 25;
  } else if (cpLoss <= 45) {
    quality = "GOOD";
    basePoints = 15;
  } else if (cpLoss <= 100) {
    quality = "INACCURACY";
    basePoints = 5;
  } else if (cpLoss <= 220) {
    quality = "MISTAKE";
    basePoints = -5;
  } else {
    quality = "BLUNDER";
    basePoints = -15;
  }
  double levelMult = 1.0 + std::clamp(level, 1, 24) * 0.1;
  int scaledPoints = static_cast<int>(std::round(basePoints * levelMult));
  return {true,         evalBefore, evalAfter,          cpLoss,
          scaledPoints, quality,    beforeOut.bestMove, ""};
}

UciSearchOutput
ChessEngine::querySingleMove(const ChessLevelConfig &cfg,
                             const std::string &positionCmd) const {
  std::ostringstream cmds;
  cmds << "uci\n";
  cmds << "setoption name Threads value 1\n";
  cmds << "setoption name Hash value 32\n";
  if (cfg.limitStrength) {
    cmds << "setoption name UCI_LimitStrength value true\n";
    cmds << "setoption name UCI_Elo value " << cfg.uciElo << "\n";
  } else {
    cmds << "setoption name Skill Level value " << cfg.skillLevel << "\n";
  }
  cmds << "isready\n";
  cmds << "ucinewgame\n";
  cmds << positionCmd << "\n";
  if (cfg.depth > 0) {
    cmds << "go depth " << cfg.depth << " movetime " << cfg.moveTimeMs << "\n";
  } else {
    cmds << "go movetime " << cfg.moveTimeMs << "\n";
  }
  UciSearchOutput output;
  std::string bestMoveRaw;
  UciProcessRunner::run(cfg.binaryPath, cmds.str(), cfg.moveTimeMs + 2500,
                        [&](const std::string &line) -> bool {
                          if (line.rfind("info ", 0) == 0) {
                            output.scoreCp =
                                UciOutputParser::parseScoreFromInfo(
                                    line, output.scoreCp);
                          } else if (line.rfind("bestmove ", 0) == 0) {
                            bestMoveRaw = line.substr(9);
                            return false;
                          }
                          return true;
                        });
  UciOutputParser::parseBestMoveLine(bestMoveRaw, output);
  return output;
}

UciSearchOutput
ChessEngine::queryWeakMove(const ChessLevelConfig &cfg,
                           const std::string &positionCmd) const {
  auto lines = queryMultiPv(cfg.binaryPath, positionCmd, 5,
                            std::max(45, cfg.moveTimeMs), cfg.skillLevel);
  if (lines.empty()) {
    return {};
  }
  static thread_local std::mt19937 rng(std::random_device{}());
  size_t minIdx = lines.size() >= 3 ? 1 : 0;
  if (cfg.approxElo <= 350 && lines.size() >= 4) {
    minIdx = 2;
  }
  std::uniform_int_distribution<size_t> pick(minIdx, lines.size() - 1);
  const auto &chosen = lines[pick(rng)];
  std::string ponder = chosen.pv.size() >= 2 ? chosen.pv[1] : "";
  return {chosen.bestMove, ponder, chosen.scoreCp};
}

std::vector<ChessAnalysisLine>
ChessEngine::queryMultiPv(const std::string &binaryPath,
                          const std::string &positionCmd, int multiPv,
                          int moveTimeMs, int skillLevel) const {
  std::ostringstream cmds;
  cmds << "uci\n";
  cmds << "setoption name Threads value 1\n";
  cmds << "setoption name Hash value 32\n";
  cmds << "setoption name Skill Level value " << skillLevel << "\n";
  cmds << "setoption name MultiPV value " << multiPv << "\n";
  cmds << "isready\n";
  cmds << "ucinewgame\n";
  cmds << positionCmd << "\n";
  cmds << "go movetime " << moveTimeMs << "\n";
  std::vector<ChessAnalysisLine> lines;
  UciProcessRunner::run(binaryPath, cmds.str(), moveTimeMs + 2500,
                        [&](const std::string &line) -> bool {
                          if (line.rfind("info ", 0) == 0) {
                            UciOutputParser::parseMultiPvInfoLine(line, lines);
                          } else if (line.rfind("bestmove ", 0) == 0) {
                            return false;
                          }
                          return true;
                        });
  std::sort(lines.begin(), lines.end(),
            [](const ChessAnalysisLine &a, const ChessAnalysisLine &b) {
              return a.rank < b.rank;
            });
  return lines;
}

ChessAnalysisResult
ChessEngine::analyzePosition(const std::vector<std::string> &moves, int multiPv,
                             int moveTimeMs, const std::string &fen,
                             bool isInteractive) {
  struct RequestGuard {
    std::atomic<int> &counter;
    bool active;
    RequestGuard(std::atomic<int> &c, bool act) : counter(c), active(act) {
      if (active) {
        counter.fetch_add(1, std::memory_order_relaxed);
      }
    }
    ~RequestGuard() {
      if (active) {
        counter.fetch_sub(1, std::memory_order_relaxed);
      }
    }
  } guard(activePlayerRequests, isInteractive);
  const std::string evalBin = ChessLevelProvider::resolveBestAvailableBinary();
  if (access(evalBin.c_str(), X_OK) != 0) {
    return {false, {}, "Analysis engine unavailable"};
  }
  std::ostringstream posCmd;
  if (!fen.empty()) {
    if (!UciOutputParser::isValidFen(fen)) {
      return {false, {}, "Invalid FEN string"};
    }
    posCmd << "position fen " << fen;
  } else {
    posCmd << "position startpos";
  }
  if (!moves.empty()) {
    posCmd << " moves";
    for (const auto &m : moves) {
      if (!UciOutputParser::isValidUciMove(m)) {
        return {false, {}, "Invalid UCI move: " + m};
      }
      posCmd << ' ' << m;
    }
  }
  int clampedPv = std::clamp(multiPv, 1, 5);
  int clampedTime = std::clamp(moveTimeMs, 80, 2000);
  auto lines = queryMultiPv(evalBin, posCmd.str(), clampedPv, clampedTime, 20);
  return {true, lines, ""};
}

std::string
ChessEngine::getFenAfterMoves(const std::vector<std::string> &moves) {
  const std::string bin = ChessLevelProvider::resolveBestAvailableBinary();
  if (access(bin.c_str(), X_OK) != 0) {
    return "";
  }
  std::ostringstream cmds;
  cmds << "uci\nposition startpos";
  if (!moves.empty()) {
    cmds << " moves";
    for (const auto &m : moves) {
      if (!UciOutputParser::isValidUciMove(m)) {
        return "";
      }
      cmds << ' ' << m;
    }
  }
  cmds << "\nd\nisready\n";
  std::string extractedFen;
  UciProcessRunner::run(bin, cmds.str(), 600,
                        [&](const std::string &line) -> bool {
                          if (line.rfind("Fen: ", 0) == 0) {
                            extractedFen = line.substr(5);
                          } else if (line == "readyok") {
                            return false;
                          }
                          return true;
                        });
  return extractedFen;
}

bool ChessEngine::hasActivePlayerRequests() const {
  return activePlayerRequests.load(std::memory_order_relaxed) > 0;
}
