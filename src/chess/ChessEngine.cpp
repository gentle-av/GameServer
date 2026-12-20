#include "chess/ChessEngine.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <random>
#include <signal.h>
#include <sstream>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
ChessEngine::ChessEngine() = default;

ChessLevelConfig ChessEngine::getLevelConfig(int level) const {
  int clamped = std::clamp(level, 1, 24);
  const std::string fairyBin = "/usr/bin/fairy-stockfish";
  const std::string sfBin = "/usr/bin/stockfish";
  switch (clamped) {
  case 1:
    return {1, "Уровень 1", 200, fairyBin, false, 0, 200, 1, 50, 68};
  case 2:
    return {2, "Уровень 2", 250, fairyBin, false, 0, 250, 1, 55, 62};
  case 3:
    return {3, "Уровень 3", 300, fairyBin, false, 0, 300, 1, 60, 56};
  case 4:
    return {4, "Уровень 4", 350, fairyBin, false, 1, 350, 1, 65, 50};
  case 5:
    return {5, "Уровень 5", 400, fairyBin, false, 1, 400, 1, 70, 44};
  case 6:
    return {6, "Уровень 6", 450, fairyBin, false, 2, 450, 1, 75, 38};
  case 7:
    return {7, "Уровень 7", 500, fairyBin, false, 2, 500, 2, 80, 32};
  case 8:
    return {8, "Уровень 8", 550, fairyBin, false, 3, 550, 2, 85, 27};
  case 9:
    return {9, "Уровень 9", 600, fairyBin, false, 3, 600, 2, 95, 22};
  case 10:
    return {10, "Уровень 10", 650, fairyBin, false, 4, 650, 2, 105, 18};
  case 11:
    return {11, "Уровень 11", 700, fairyBin, false, 5, 700, 2, 115, 14};
  case 12:
    return {12, "Уровень 12", 750, fairyBin, false, 6, 750, 3, 125, 10};
  case 13:
    return {13, "Уровень 13", 800, fairyBin, false, 7, 800, 3, 135, 7};
  case 14:
    return {14, "Уровень 14", 850, fairyBin, false, 8, 850, 3, 145, 4};
  case 15:
    return {15, "Уровень 15", 900, fairyBin, false, 9, 900, 3, 160, 2};
  case 16:
    return {16, "Уровень 16", 950, sfBin, true, 20, 1320, 0, 175, 12};
  case 17:
    return {17, "Уровень 17", 1000, sfBin, true, 20, 1320, 0, 185, 8};
  case 18:
    return {18, "Уровень 18", 1050, sfBin, true, 20, 1320, 0, 195, 5};
  case 19:
    return {19, "Уровень 19", 1100, sfBin, true, 20, 1320, 0, 205, 2};
  case 20:
    return {20, "Уровень 20", 1150, sfBin, true, 20, 1320, 0, 215, 0};
  case 21:
    return {21, "Уровень 21", 1200, sfBin, true, 20, 1340, 0, 225, 0};
  case 22:
    return {22, "Уровень 22", 1250, sfBin, true, 20, 1360, 0, 235, 0};
  case 23:
    return {23, "Уровень 23", 1300, sfBin, true, 20, 1380, 0, 245, 0};
  default:
    return {24, "Уровень 24", 1350, sfBin, true, 20, 1400, 0, 260, 0};
  }
}

bool ChessEngine::isValidUciMove(const std::string &move) const {
  if (move.size() < 4 || move.size() > 5) {
    return false;
  }
  if (move[0] < 'a' || move[0] > 'h' || move[2] < 'a' || move[2] > 'h') {
    return false;
  }
  if (move[1] < '1' || move[1] > '8' || move[3] < '1' || move[3] > '8') {
    return false;
  }
  if (move.size() == 5) {
    char p =
        static_cast<char>(std::tolower(static_cast<unsigned char>(move[4])));
    if (p != 'q' && p != 'r' && p != 'b' && p != 'n') {
      return false;
    }
  }
  return true;
}

bool ChessEngine::isValidFen(const std::string &fen) const {
  if (fen.empty() || fen.size() > 120) {
    return false;
  }
  for (unsigned char c : fen) {
    if (c == '\n' || c == '\r' || c == ';' || c == '|' || c == '&') {
      return false;
    }
  }
  return true;
}

int ChessEngine::parseScoreFromInfo(const std::string &line,
                                    int fallbackCp) const {
  std::istringstream iss(line);
  std::string tok;
  while (iss >> tok) {
    if (tok == "score") {
      std::string kind;
      if (!(iss >> kind)) {
        break;
      }
      if (kind == "cp") {
        int cp = 0;
        if (iss >> cp) {
          return std::clamp(cp, -2500, 2500);
        }
      } else if (kind == "mate") {
        int mateIn = 0;
        if (iss >> mateIn) {
          if (mateIn > 0) {
            return std::max(1200, 2400 - mateIn * 40);
          }
          if (mateIn < 0) {
            return std::min(-1200, -2400 - mateIn * 40);
          }
        }
      }
    }
  }
  return fallbackCp;
}

ChessMoveResult
ChessEngine::computeBestMove(int level, const std::vector<std::string> &moves,
                             const std::string &fen) {
  std::lock_guard<std::mutex> lock(mutex_);
  ChessLevelConfig cfg = getLevelConfig(level);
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
    if (!isValidFen(fen)) {
      return {false, "", "", cfg.title, cfg.approxElo, 0, "Invalid FEN string"};
    }
    posCmd << "position fen " << fen;
  } else {
    posCmd << "position startpos";
  }
  if (!moves.empty()) {
    posCmd << " moves";
    for (const auto &m : moves) {
      if (!isValidUciMove(m)) {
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
      out = queryWeakMoveProcess(cfg, posCmd.str());
    }
  }
  if (out.bestMove.empty()) {
    out = queryUciProcess(cfg, posCmd.str());
  }
  if (out.bestMove.empty() || out.bestMove == "(none)") {
    return {false, "", "", cfg.title, cfg.approxElo, 0, "No legal moves"};
  }
  return {true,      out.bestMove,  out.ponderMove,
          cfg.title, cfg.approxElo, out.scoreCp,
          ""};
}

ChessEngine::UciSearchOutput
ChessEngine::queryWeakMoveProcess(const ChessLevelConfig &cfg,
                                  const std::string &positionCmd) const {
  auto lines =
      queryMultiPvProcess(cfg.binaryPath, positionCmd, 5,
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

ChessMoveEvalResult
ChessEngine::evaluatePlayerMove(int level,
                                const std::vector<std::string> &movesBefore,
                                const std::string &playerMoveUci) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!isValidUciMove(playerMoveUci)) {
    return {false, 0, 0, 0, 0, "GOOD", "", "Invalid player UCI move"};
  }
  const std::string evalBin = access("/usr/bin/stockfish", X_OK) == 0
                                  ? "/usr/bin/stockfish"
                                  : "/usr/bin/fairy-stockfish";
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
      if (!isValidUciMove(m)) {
        return {false, 0, 0, 0, 0, "GOOD", "", "Invalid history move"};
      }
      beforeCmd << ' ' << m;
    }
  }
  UciSearchOutput beforeOut = queryUciProcess(evalCfg, beforeCmd.str());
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
    UciSearchOutput afterOut = queryUciProcess(evalCfg, afterCmd.str());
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

ChessEngine::UciSearchOutput
ChessEngine::queryUciProcess(const ChessLevelConfig &cfg,
                             const std::string &positionCmd) const {
  UciSearchOutput output;
  int inPipe[2];
  int outPipe[2];
  if (pipe(inPipe) != 0) {
    return output;
  }
  if (pipe(outPipe) != 0) {
    close(inPipe[0]);
    close(inPipe[1]);
    return output;
  }
  pid_t pid = fork();
  if (pid < 0) {
    close(inPipe[0]);
    close(inPipe[1]);
    close(outPipe[0]);
    close(outPipe[1]);
    return output;
  }
  if (pid == 0) {
    dup2(inPipe[0], STDIN_FILENO);
    dup2(outPipe[1], STDOUT_FILENO);
    int devNull = open("/dev/null", O_WRONLY);
    if (devNull >= 0) {
      dup2(devNull, STDERR_FILENO);
      close(devNull);
    }
    close(inPipe[0]);
    close(inPipe[1]);
    close(outPipe[0]);
    close(outPipe[1]);
    execl(cfg.binaryPath.c_str(), cfg.binaryPath.c_str(), nullptr);
    _exit(127);
  }
  close(inPipe[0]);
  close(outPipe[1]);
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
  std::string script = cmds.str();
  ssize_t written = write(inPipe[1], script.data(), script.size());
  (void)written;
  std::string buffer;
  std::string bestMoveRaw;
  char chunk[512];
  struct pollfd pfd{};
  pfd.fd = outPipe[0];
  pfd.events = POLLIN;
  int timeoutMs = cfg.moveTimeMs + 2500;
  while (true) {
    int pr = poll(&pfd, 1, timeoutMs);
    if (pr <= 0) {
      break;
    }
    ssize_t n = read(outPipe[0], chunk, sizeof(chunk));
    if (n <= 0) {
      break;
    }
    buffer.append(chunk, static_cast<size_t>(n));
    size_t pos = 0;
    while (true) {
      size_t nl = buffer.find('\n', pos);
      if (nl == std::string::npos) {
        buffer.erase(0, pos);
        break;
      }
      std::string line = buffer.substr(pos, nl - pos);
      if (!line.empty() && line.back() == '\r') {
        line.pop_back();
      }
      if (line.rfind("info ", 0) == 0) {
        output.scoreCp = parseScoreFromInfo(line, output.scoreCp);
      } else if (line.rfind("bestmove ", 0) == 0) {
        bestMoveRaw = line.substr(9);
        break;
      }
      pos = nl + 1;
    }
    if (!bestMoveRaw.empty()) {
      break;
    }
  }
  const char *quitCmd = "quit\n";
  ssize_t quitWritten = write(inPipe[1], quitCmd, 5);
  (void)quitWritten;
  close(inPipe[1]);
  close(outPipe[0]);
  int status = 0;
  if (waitpid(pid, &status, WNOHANG) == 0) {
    usleep(20000);
    if (waitpid(pid, &status, WNOHANG) == 0) {
      kill(pid, SIGKILL);
      waitpid(pid, &status, 0);
    }
  }
  if (!bestMoveRaw.empty()) {
    std::istringstream iss(bestMoveRaw);
    std::string token;
    iss >> output.bestMove;
    if (iss >> token && token == "ponder") {
      iss >> output.ponderMove;
    }
  }
  return output;
}

ChessAnalysisResult
ChessEngine::analyzePosition(const std::vector<std::string> &moves, int multiPv,
                             int moveTimeMs) {
  std::lock_guard<std::mutex> lock(mutex_);
  const std::string evalBin = access("/usr/bin/stockfish", X_OK) == 0
                                  ? "/usr/bin/stockfish"
                                  : "/usr/bin/fairy-stockfish";
  if (access(evalBin.c_str(), X_OK) != 0) {
    return {false, {}, "Analysis engine unavailable"};
  }
  std::ostringstream posCmd;
  posCmd << "position startpos";
  if (!moves.empty()) {
    posCmd << " moves";
    for (const auto &m : moves) {
      if (!isValidUciMove(m)) {
        return {false, {}, "Invalid UCI move: " + m};
      }
      posCmd << ' ' << m;
    }
  }
  int clampedPv = std::clamp(multiPv, 1, 5);
  int clampedTime = std::clamp(moveTimeMs, 80, 2000);
  auto lines =
      queryMultiPvProcess(evalBin, posCmd.str(), clampedPv, clampedTime, 20);
  return {true, lines, ""};
}

std::vector<ChessAnalysisLine>
ChessEngine::queryMultiPvProcess(const std::string &binaryPath,
                                 const std::string &positionCmd, int multiPv,
                                 int moveTimeMs, int skillLevel) const {
  std::vector<ChessAnalysisLine> lines;
  int inPipe[2];
  int outPipe[2];
  if (pipe(inPipe) != 0) {
    return lines;
  }
  if (pipe(outPipe) != 0) {
    close(inPipe[0]);
    close(inPipe[1]);
    return lines;
  }
  pid_t pid = fork();
  if (pid < 0) {
    close(inPipe[0]);
    close(inPipe[1]);
    close(outPipe[0]);
    close(outPipe[1]);
    return lines;
  }
  if (pid == 0) {
    dup2(inPipe[0], STDIN_FILENO);
    dup2(outPipe[1], STDOUT_FILENO);
    int devNull = open("/dev/null", O_WRONLY);
    if (devNull >= 0) {
      dup2(devNull, STDERR_FILENO);
      close(devNull);
    }
    close(inPipe[0]);
    close(inPipe[1]);
    close(outPipe[0]);
    close(outPipe[1]);
    execl(binaryPath.c_str(), binaryPath.c_str(), nullptr);
    _exit(127);
  }
  close(inPipe[0]);
  close(outPipe[1]);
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
  std::string script = cmds.str();
  ssize_t written = write(inPipe[1], script.data(), script.size());
  (void)written;
  std::string buffer;
  bool done = false;
  char chunk[512];
  struct pollfd pfd{};
  pfd.fd = outPipe[0];
  pfd.events = POLLIN;
  int timeoutMs = moveTimeMs + 2500;
  while (!done) {
    int pr = poll(&pfd, 1, timeoutMs);
    if (pr <= 0) {
      break;
    }
    ssize_t n = read(outPipe[0], chunk, sizeof(chunk));
    if (n <= 0) {
      break;
    }
    buffer.append(chunk, static_cast<size_t>(n));
    size_t pos = 0;
    while (true) {
      size_t nl = buffer.find('\n', pos);
      if (nl == std::string::npos) {
        buffer.erase(0, pos);
        break;
      }
      std::string line = buffer.substr(pos, nl - pos);
      if (!line.empty() && line.back() == '\r') {
        line.pop_back();
      }
      if (line.rfind("info ", 0) == 0) {
        parseMultiPvInfoLine(line, lines);
      } else if (line.rfind("bestmove ", 0) == 0) {
        done = true;
        break;
      }
      pos = nl + 1;
    }
  }
  const char *quitCmd = "quit\n";
  ssize_t quitWritten = write(inPipe[1], quitCmd, 5);
  (void)quitWritten;
  close(inPipe[1]);
  close(outPipe[0]);
  int status = 0;
  if (waitpid(pid, &status, WNOHANG) == 0) {
    usleep(20000);
    if (waitpid(pid, &status, WNOHANG) == 0) {
      kill(pid, SIGKILL);
      waitpid(pid, &status, 0);
    }
  }
  std::sort(lines.begin(), lines.end(),
            [](const ChessAnalysisLine &a, const ChessAnalysisLine &b) {
              return a.rank < b.rank;
            });
  return lines;
}

void ChessEngine::parseMultiPvInfoLine(
    const std::string &line, std::vector<ChessAnalysisLine> &lines) const {
  std::istringstream iss(line);
  std::string tok;
  int multiPvRank = 1;
  int scoreCp = 0;
  int mateIn = 0;
  bool hasScore = false;
  std::vector<std::string> pvMoves;
  while (iss >> tok) {
    if (tok == "multipv") {
      iss >> multiPvRank;
    } else if (tok == "score") {
      std::string kind;
      if (iss >> kind) {
        if (kind == "cp" && (iss >> scoreCp)) {
          scoreCp = std::clamp(scoreCp, -2500, 2500);
          hasScore = true;
        } else if (kind == "mate" && (iss >> mateIn)) {
          scoreCp = mateIn > 0 ? std::max(1200, 2400 - mateIn * 40)
                               : std::min(-1200, -2400 - mateIn * 40);
          hasScore = true;
        }
      }
    } else if (tok == "pv") {
      std::string mv;
      while (iss >> mv && pvMoves.size() < 8) {
        if (isValidUciMove(mv)) {
          pvMoves.push_back(mv);
        }
      }
      break;
    }
  }
  if (!hasScore || pvMoves.empty()) {
    return;
  }
  ChessAnalysisLine entry{multiPvRank, scoreCp, mateIn, pvMoves.front(),
                          pvMoves};
  auto it = std::find_if(lines.begin(), lines.end(),
                         [multiPvRank](const ChessAnalysisLine &item) {
                           return item.rank == multiPvRank;
                         });
  if (it != lines.end()) {
    *it = std::move(entry);
  } else {
    lines.push_back(std::move(entry));
  }
}
