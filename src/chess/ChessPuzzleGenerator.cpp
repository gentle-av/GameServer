#include "chess/ChessPuzzleGenerator.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <random>
#include <sstream>
#include <thread>
#include <utility>

ChessPuzzleGenerator::ChessPuzzleGenerator(std::shared_ptr<ChessEngine> engine)
    : engine(std::move(engine)) {}

std::vector<GeneratedPuzzleCandidate>
ChessPuzzleGenerator::generateBatch(const std::string &targetCategory,
                                    int count) const {
  std::vector<GeneratedPuzzleCandidate> results;
  int maxGames = std::clamp(count, 1, 4);
  for (int g = 0; g < maxGames; ++g) {
    auto mined = mineFromLiveGame(targetCategory);
    for (auto &item : mined) {
      results.push_back(std::move(item));
    }
    if (static_cast<int>(results.size()) >= count * 2) {
      break;
    }
  }
  return results;
}

std::vector<GeneratedPuzzleCandidate> ChessPuzzleGenerator::mineFromLiveGame(
    const std::string &preferredCategory) const {
  static const std::vector<std::vector<std::string>> openings = {
      {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6"},
      {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6"},
      {"e2e4", "e7e5", "f2f4", "e5f4", "g1f3", "g7g5", "f1c4", "g5g4"},
      {"d2d4", "d7d5", "c2c4", "e7e6", "b1c3", "g8f6", "c1g5", "f8e7"},
      {"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "f8b4", "e4e5", "c7c5"},
      {"e2e4", "c7c6", "d2d4", "d7d5", "b1c3", "d5e4", "c3e4", "c8f5"},
      {"e2e4", "d7d5", "e4d5", "d8d5", "b1c3", "d5a5", "d2d4", "g8f6"},
      {"e2e4", "e7e5", "g1f3", "g8f6", "f3e5", "d7d6", "e5f3", "f6e4"},
      {"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "f8g7", "e2e4", "d7d6"},
      {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6"},
      {"e2e4", "c7c5", "b1c3", "b8c6", "f2f4", "g7g6", "g1f3", "f8g7"},
      {"d2d4", "d7d5", "g1f3", "g8f6", "c1f4", "c7c5", "e2e3", "b8c6"},
      {"e2e4", "e7e5", "g1f3", "d7d6", "d2d4", "c8g4", "d4e5", "g4f3"},
      {"e2e4", "g8f6", "e4e5", "f6d5", "d2d4", "d7d6", "g1f3", "c8g4"},
      {"c2c4", "e7e5", "b1c3", "g8f6", "g2g3", "d7d5", "c4d5", "f6d5"},
      {"e2e4", "e7e5", "f1c4", "g8f6", "d2d3", "f8c5", "b1c3", "d7d6"},
      {"d2d4", "f7f5", "g2g3", "g8f6", "f1g2", "e7e6", "g1f3", "f8e7"},
      {"e2e4", "b7b6", "d2d4", "c8b7", "b1c3", "e7e6", "g1f3", "f8b4"}};
  static thread_local std::mt19937 rng(std::random_device{}());
  std::uniform_int_distribution<size_t> openDist(0, openings.size() - 1);
  std::uniform_int_distribution<int> blunderSideDist(0, 1);
  std::uniform_int_distribution<int> weakLvlDist(1, 3);
  std::vector<std::string> moves = openings[openDist(rng)];
  bool whiteBlunders = blunderSideDist(rng) == 0;
  std::vector<GeneratedPuzzleCandidate> found;
  int maxPlies = 34;
  while (static_cast<int>(moves.size()) < maxPlies && found.size() < 3) {
    if (engine->hasActivePlayerRequests()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(150));
      continue;
    }
    bool isWhiteTurn = (moves.size() % 2 == 0);
    bool makeWeak = (isWhiteTurn == whiteBlunders);
    int playLevel = makeWeak ? weakLvlDist(rng) : 22;
    ChessMoveResult stepMove = engine->computeBestMove(playLevel, moves);
    if (!stepMove.success || stepMove.bestMove.empty()) {
      break;
    }
    moves.push_back(stepMove.bestMove);
    if (!makeWeak) {
      continue;
    }
    ChessAnalysisResult check =
        engine->analyzePosition(moves, 2, 165, "", false);
    if (!check.success || check.lines.empty()) {
      continue;
    }
    const auto &best = check.lines[0];
    if (best.bestMove.empty() || best.pv.empty()) {
      continue;
    }
    int secondCp =
        check.lines.size() >= 2 ? check.lines[1].scoreCp : best.scoreCp - 400;
    int cpAdv = best.scoreCp - secondCp;
    std::string category;
    size_t desiredPlies = 1;
    int expectedMoves = 1;
    if (best.mateIn == 1) {
      category = "MATE_1";
      desiredPlies = 1;
      expectedMoves = 1;
    } else if (best.mateIn == 2) {
      category = "MATE_2";
      desiredPlies = 3;
      expectedMoves = 2;
    } else if (best.mateIn == 3) {
      category = "MATE_3";
      desiredPlies = 5;
      expectedMoves = 3;
    } else if (best.mateIn == 0 && best.scoreCp >= 270 &&
               best.scoreCp <= 1100 && cpAdv >= 220) {
      category = "WIN_PIECE";
      desiredPlies = 3;
      expectedMoves = 2;
    } else {
      continue;
    }
    if (!preferredCategory.empty() && preferredCategory != "ALL" &&
        category != preferredCategory && found.size() >= 1) {
      continue;
    }
    int playerMovesCount = 0;
    std::string solution =
        joinSolution(best.pv, desiredPlies, playerMovesCount);
    if (solution.empty() || playerMovesCount != expectedMoves) {
      continue;
    }
    std::string fen = engine->getFenAfterMoves(moves);
    if (fen.empty()) {
      continue;
    }
    std::string sig = computePieceSignature(fen);
    bool alreadyHasCat =
        std::any_of(found.begin(), found.end(),
                    [&](const auto &item) { return item.phase == category; });
    if (alreadyHasCat) {
      continue;
    }
    int64_t stamp = std::chrono::duration_cast<std::chrono::microseconds>(
                        std::chrono::steady_clock::now().time_since_epoch())
                        .count();
    GeneratedPuzzleCandidate cand;
    cand.sourceGameId = stamp;
    cand.ply = static_cast<int>(moves.size());
    cand.phase = category;
    cand.motif = sig;
    cand.playerColor = (moves.size() % 2 == 0) ? "w" : "b";
    cand.initialUciMoves = fen;
    cand.solutionUci = solution;
    cand.themeHint = buildThemeHint(category, playerMovesCount);
    cand.evalCp = best.scoreCp;
    cand.cpAdvantage = cpAdv;
    int baseElo =
        category == "MATE_1"
            ? 850
            : (category == "MATE_2" ? 1100
                                    : (category == "MATE_3" ? 1350 : 1150));
    cand.rating = std::clamp(baseElo + (cpAdv / 8), 600, 2200);
    found.push_back(std::move(cand));
    if (best.mateIn == 1) {
      break;
    }
  }
  return found;
}

std::string
ChessPuzzleGenerator::computePieceSignature(const std::string &fen) const {
  std::string boardPart = fen.substr(0, fen.find(' '));
  std::string whitePieces;
  std::string blackPieces;
  for (unsigned char c : boardPart) {
    if (std::isalpha(c)) {
      if (std::isupper(c)) {
        whitePieces.push_back(static_cast<char>(c));
      } else {
        blackPieces.push_back(static_cast<char>(c));
      }
    }
  }
  std::sort(whitePieces.begin(), whitePieces.end());
  std::sort(blackPieces.begin(), blackPieces.end());
  return whitePieces + "_" + blackPieces;
}

std::string ChessPuzzleGenerator::buildThemeHint(const std::string &category,
                                                 int playerMovesCount) const {
  if (category == "MATE_1") {
    return "Мат в 1 ход";
  }
  if (category == "MATE_2") {
    return "Мат в 2 хода";
  }
  if (category == "MATE_3") {
    return "Мат в 3 хода";
  }
  std::string movesWord = playerMovesCount == 2 ? "2 хода" : "3 хода";
  return "Выигрыш фигуры в " + movesWord;
}

std::string
ChessPuzzleGenerator::joinSolution(const std::vector<std::string> &pv,
                                   size_t targetPlies,
                                   int &outPlayerMoves) const {
  if (pv.empty()) {
    outPlayerMoves = 0;
    return "";
  }
  size_t limit = std::min(targetPlies, pv.size());
  if (limit % 2 == 0 && limit > 1) {
    limit -= 1;
  }
  if (limit < 1) {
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
