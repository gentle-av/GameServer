#include "go/GoEngine.h"
#include "go/GoProcessRunner.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <sstream>

std::string GoEngine::resolveBinary() const {
  const std::vector<std::string> candidates = {"/usr/bin/gnugo",
                                               "/usr/local/bin/gnugo"};
  for (const auto &path : candidates) {
    if (std::filesystem::exists(path)) {
      return path;
    }
  }
  return "";
}

bool GoEngine::isValidColor(const std::string &color) const {
  return color == "black" || color == "white" || color == "b" || color == "w";
}

bool GoEngine::isValidVertex(const std::string &vertex, int boardSize) const {
  if (vertex.empty() || vertex.size() > 4) {
    return false;
  }
  std::string upper;
  for (char c : vertex) {
    upper.push_back(
        static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
  }
  if (upper == "PASS") {
    return true;
  }
  if (upper.size() < 2) {
    return false;
  }
  char col = upper[0];
  if (col < 'A' || col > 'T' || col == 'I') {
    return false;
  }
  int colIndex = (col < 'I') ? (col - 'A') : (col - 'A' - 1);
  if (colIndex < 0 || colIndex >= boardSize) {
    return false;
  }
  int row = 0;
  for (size_t i = 1; i < upper.size(); ++i) {
    if (!std::isdigit(static_cast<unsigned char>(upper[i]))) {
      return false;
    }
    row = row * 10 + (upper[i] - '0');
  }
  return row >= 1 && row <= boardSize;
}

std::string
GoEngine::buildSetupScript(int boardSize, double komi,
                           const std::vector<GoMoveInput> &moves) const {
  std::ostringstream ss;
  ss << "boardsize " << boardSize << "\n";
  ss << "clear_board\n";
  ss << "komi " << komi << "\n";
  for (const auto &m : moves) {
    if (isValidColor(m.color) && isValidVertex(m.vertex, boardSize)) {
      ss << "play " << m.color << " " << m.vertex << "\n";
    }
  }
  return ss.str();
}

GoMoveResult
GoEngine::computeBestMove(int boardSize, int level, double komi,
                          const std::string &botColor,
                          const std::vector<GoMoveInput> &moves) const {
  GoMoveResult result;
  std::string binary = resolveBinary();
  if (binary.empty()) {
    result.error = "Движок GNU Go не найден в системе";
    return result;
  }
  if (!isValidColor(botColor)) {
    result.error = "Некорректный цвет камней";
    return result;
  }
  int size =
      (boardSize == 9 || boardSize == 13 || boardSize == 19) ? boardSize : 9;
  int clampedLevel = std::clamp(level, 1, 10);
  double clampedKomi = std::clamp(komi, -50.0, 50.0);
  std::ostringstream script;
  script << buildSetupScript(size, clampedKomi, moves);
  script << "genmove " << botColor << "\n";
  script << "quit\n";
  std::vector<std::string> args = {"--mode", "gtp", "--quiet", "--level",
                                   std::to_string(clampedLevel)};
  std::string lastOk;
  std::string lastErr;
  GoProcessRunner::run(
      binary, args, script.str(), 6000, [&](const std::string &line) {
        if (line.rfind("= ", 0) == 0 && line.size() > 2) {
          lastOk = line.substr(2);
        } else if (line.rfind("? ", 0) == 0 && line.size() > 2) {
          lastErr = line.substr(2);
        }
        return false;
      });
  if (!lastErr.empty()) {
    result.error = lastErr;
    return result;
  }
  if (lastOk.empty()) {
    result.error = "GNU Go не вернул ход";
    return result;
  }
  result.success = true;
  result.move = lastOk;
  return result;
}

GoScoreResult
GoEngine::estimateScore(int boardSize, double komi,
                        const std::vector<GoMoveInput> &moves) const {
  GoScoreResult result;
  std::string binary = resolveBinary();
  if (binary.empty()) {
    result.error = "Движок GNU Go не найден в системе";
    return result;
  }
  int size =
      (boardSize == 9 || boardSize == 13 || boardSize == 19) ? boardSize : 9;
  double clampedKomi = std::clamp(komi, -50.0, 50.0);
  std::ostringstream script;
  script << buildSetupScript(size, clampedKomi, moves);
  script << "final_score\n";
  script << "quit\n";
  std::vector<std::string> args = {"--mode", "gtp", "--quiet", "--level", "5"};
  std::string lastOk;
  GoProcessRunner::run(binary, args, script.str(), 6000,
                       [&](const std::string &line) {
                         if (line.rfind("= ", 0) == 0 && line.size() > 2) {
                           lastOk = line.substr(2);
                         }
                         return false;
                       });
  if (lastOk.empty()) {
    result.error = "Не удалось подсчитать очки";
    return result;
  }
  result.success = true;
  result.scoreText = lastOk;
  if (lastOk == "0" || lastOk == "Jigo") {
    result.winner = "draw";
    result.margin = 0.0;
  } else if (lastOk.size() >= 3 && (lastOk[0] == 'B' || lastOk[0] == 'W') &&
             lastOk[1] == '+') {
    result.winner = (lastOk[0] == 'B') ? "black" : "white";
    try {
      result.margin = std::stod(lastOk.substr(2));
    } catch (...) {
      result.margin = 0.0;
    }
  }
  return result;
}
