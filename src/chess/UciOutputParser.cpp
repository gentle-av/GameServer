#include "chess/UciOutputParser.h"
#include <algorithm>
#include <cctype>
#include <sstream>

bool UciOutputParser::isValidUciMove(const std::string &move) {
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

bool UciOutputParser::isValidFen(const std::string &fen) {
  if (fen.size() < 15 || fen.size() > 100) {
    return false;
  }
  int slashes = 0;
  for (unsigned char c : fen) {
    if (c == '/') {
      slashes += 1;
    }
    if (!std::isalnum(c) && c != '/' && c != ' ' && c != '-') {
      return false;
    }
  }
  return slashes == 7;
}

int UciOutputParser::parseScoreFromInfo(const std::string &line,
                                        int fallbackCp) {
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

void UciOutputParser::parseMultiPvInfoLine(
    const std::string &line, std::vector<ChessAnalysisLine> &lines) {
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

void UciOutputParser::parseBestMoveLine(const std::string &bestMoveRaw,
                                        UciSearchOutput &output) {
  if (bestMoveRaw.empty()) {
    return;
  }
  std::istringstream iss(bestMoveRaw);
  std::string token;
  iss >> output.bestMove;
  if (iss >> token && token == "ponder") {
    iss >> output.ponderMove;
  }
}
