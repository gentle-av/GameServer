#include "chess/ChessPuzzleGenerator.h"
#include "chess/ChessLevelProvider.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <sstream>
#include <utility>

ChessPuzzleGenerator::ChessPuzzleGenerator(std::shared_ptr<ChessEngine> engine)
    : engine(std::move(engine)) {}

std::vector<GeneratedPuzzleCandidate> ChessPuzzleGenerator::extractFromMistakes(
    int64_t gameId, int level, const std::string &playerColor,
    const std::string &uciMovesStr, const std::vector<int> &mistakePlies,
    int maxPuzzles) const {
  std::vector<GeneratedPuzzleCandidate> results;
  std::istringstream iss(uciMovesStr);
  std::vector<std::string> moves;
  std::string token;
  while (iss >> token) {
    moves.push_back(token);
  }
  if (moves.size() < 6 || mistakePlies.empty()) {
    return results;
  }
  std::string targetSide = playerColor == "b" ? "b" : "w";
  ChessLevelConfig cfg = ChessLevelProvider::getConfig(std::max(1, level));
  int lastPickedPly = -6;
  for (int rawPly : mistakePlies) {
    if (static_cast<int>(results.size()) >= maxPuzzles) {
      break;
    }
    if (rawPly < 4 || rawPly >= static_cast<int>(moves.size())) {
      continue;
    }
    size_t ply = static_cast<size_t>(rawPly);
    std::string sideToMove = (ply % 2 == 0) ? "w" : "b";
    if (sideToMove != targetSide) {
      continue;
    }
    if (rawPly - lastPickedPly < 4) {
      continue;
    }
    std::string phase = detectGamePhase(moves, rawPly);
    std::vector<std::string> prefix(moves.begin(), moves.begin() + ply);
    ChessAnalysisResult analysis = engine->analyzePosition(prefix, 2, 320);
    if (!analysis.success || analysis.lines.empty()) {
      continue;
    }
    const auto &bestLine = analysis.lines[0];
    if (bestLine.bestMove.empty() || bestLine.bestMove == moves[ply]) {
      continue;
    }
    if (bestLine.pv.size() < 3) {
      continue;
    }
    int secondCp = analysis.lines.size() >= 2 ? analysis.lines[1].scoreCp
                                              : bestLine.scoreCp - 350;
    int cpAdvantage = bestLine.scoreCp - secondCp;
    bool clearWin = false;
    if (bestLine.mateIn > 0 && bestLine.mateIn <= 3 && cpAdvantage >= 200) {
      clearWin = true;
    } else if (phase == "OPENING") {
      if (bestLine.scoreCp >= 150 && cpAdvantage >= 135) {
        clearWin = true;
      }
    } else {
      if (bestLine.scoreCp >= 320 && cpAdvantage >= 250) {
        clearWin = true;
      }
    }
    if (!clearWin) {
      continue;
    }
    size_t desiredPlies = 5;
    if (bestLine.mateIn == 2) {
      desiredPlies = 3;
    } else if (bestLine.mateIn == 3) {
      desiredPlies = 5;
    }
    int playerMovesCount = 0;
    std::string solution =
        joinSolution(bestLine.pv, desiredPlies, playerMovesCount);
    if (solution.empty() || playerMovesCount < 2 || playerMovesCount > 3) {
      continue;
    }
    GeneratedPuzzleCandidate candidate;
    candidate.sourceGameId = gameId;
    candidate.ply = rawPly;
    candidate.phase = phase;
    candidate.playerColor = targetSide;
    candidate.initialUciMoves = joinMoves(moves, ply);
    candidate.solutionUci = solution;
    candidate.themeHint = buildThemeHint(phase, bestLine.scoreCp,
                                         bestLine.mateIn, playerMovesCount);
    candidate.evalCp = bestLine.scoreCp;
    candidate.cpAdvantage = cpAdvantage;
    candidate.rating = std::clamp(cfg.approxElo + (cpAdvantage / 5), 400, 2400);
    results.push_back(std::move(candidate));
    lastPickedPly = rawPly;
  }
  return results;
}

std::string
ChessPuzzleGenerator::detectGamePhase(const std::vector<std::string> &moves,
                                      int ply) const {
  std::array<std::array<char, 8>, 8> board{};
  const char *backRank = "rnbqkbnr";
  for (int f = 0; f < 8; ++f) {
    board[0][f] = static_cast<char>(std::toupper(backRank[f]));
    board[1][f] = 'P';
    board[6][f] = 'p';
    board[7][f] = backRank[f];
  }
  int limit = std::min<int>(ply, static_cast<int>(moves.size()));
  for (int i = 0; i < limit; ++i) {
    const std::string &m = moves[i];
    if (m.size() < 4) {
      continue;
    }
    int f0 = m[0] - 'a';
    int r0 = m[1] - '1';
    int f1 = m[2] - 'a';
    int r1 = m[3] - '1';
    if (f0 < 0 || f0 > 7 || r0 < 0 || r0 > 7 || f1 < 0 || f1 > 7 || r1 < 0 ||
        r1 > 7) {
      continue;
    }
    char piece = board[r0][f0];
    board[r0][f0] = 0;
    if ((piece == 'P' || piece == 'p') && f0 != f1 && board[r1][f1] == 0) {
      board[r0][f1] = 0;
    }
    if ((piece == 'K' || piece == 'k') && std::abs(f1 - f0) == 2) {
      if (f1 == 6) {
        board[r0][5] = board[r0][7];
        board[r0][7] = 0;
      } else if (f1 == 2) {
        board[r0][3] = board[r0][0];
        board[r0][0] = 0;
      }
    }
    if (m.size() >= 5) {
      char promo = m[4];
      board[r1][f1] = (piece >= 'A' && piece <= 'Z')
                          ? static_cast<char>(std::toupper(promo))
                          : static_cast<char>(std::tolower(promo));
    } else {
      board[r1][f1] = piece;
    }
  }
  int nonPawnMaterial = 0;
  int queensCount = 0;
  for (int r = 0; r < 8; ++r) {
    for (int f = 0; f < 8; ++f) {
      char c = static_cast<char>(std::tolower(board[r][f]));
      if (c == 'q') {
        nonPawnMaterial += 9;
        queensCount += 1;
      } else if (c == 'r') {
        nonPawnMaterial += 5;
      } else if (c == 'b' || c == 'n') {
        nonPawnMaterial += 3;
      }
    }
  }
  if (queensCount == 0 && nonPawnMaterial <= 16) {
    return "ENDGAME";
  }
  if (nonPawnMaterial <= 13) {
    return "ENDGAME";
  }
  if (ply <= 14 && nonPawnMaterial >= 50) {
    return "OPENING";
  }
  return "MIDDLEGAME";
}

std::string ChessPuzzleGenerator::buildThemeHint(const std::string &phase,
                                                 int evalCp, int mateIn,
                                                 int playerMovesCount) const {
  std::string movesWord = playerMovesCount == 2 ? "2 хода" : "3 хода";
  if (mateIn > 0 && mateIn <= 3) {
    std::string mateWord = mateIn == 2 ? "2 хода" : "3 хода";
    return "Мат в " + mateWord;
  }
  if (phase == "OPENING") {
    return "Дебют: решающий перевес в " + movesWord;
  }
  if (phase == "ENDGAME") {
    return "Эндшпиль: выигрыш в " + movesWord;
  }
  if (evalCp >= 700) {
    return "Миттельшпиль: разгром в " + movesWord;
  }
  return "Миттельшпиль: выигрыш материала в " + movesWord;
}

std::string
ChessPuzzleGenerator::joinMoves(const std::vector<std::string> &moves,
                                size_t count) const {
  std::ostringstream oss;
  size_t limit = std::min(count, moves.size());
  for (size_t i = 0; i < limit; ++i) {
    if (i > 0) {
      oss << ' ';
    }
    oss << moves[i];
  }
  return oss.str();
}

std::string
ChessPuzzleGenerator::joinSolution(const std::vector<std::string> &pv,
                                   size_t targetPlies,
                                   int &outPlayerMoves) const {
  size_t limit = std::min(targetPlies, pv.size());
  if (limit % 2 == 0 && limit > 1) {
    limit -= 1;
  }
  if (limit < 3) {
    outPlayerMoves = 0;
    return "";
  }
  outPlayerMoves = static_cast<int>((limit + 1) / 2);
  std::ostringstream oss;
  for (size_t i = 0; i < limit; ++i) {
    if (i > 0) {
      oss << ' ';
    }
    oss << pv[i];
  }
  return oss.str();
}
