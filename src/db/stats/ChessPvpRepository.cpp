#include "db/stats/ChessPvpRepository.h"
#include "db/core/SqliteStatement.h"
#include <sstream>
#include <tuple>
#include <utility>
#include <vector>

ChessPvpRepository::ChessPvpRepository(std::shared_ptr<DatabaseConnection> db)
    : db(std::move(db)) {}

int64_t ChessPvpRepository::createChallenge(int64_t fromUserId,
                                            int64_t toUserId,
                                            const std::string &challengerColor,
                                            std::string &errorOut) {
  if (fromUserId <= 0 || toUserId <= 0 || fromUserId == toUserId) {
    errorOut = "Некорректный получатель вызова";
    return 0;
  }
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle) {
    errorOut = "База данных недоступна";
    return 0;
  }
  SqliteStatement userCheck(handle,
                            "SELECT 1 FROM users WHERE id = ? LIMIT 1;");
  if (!userCheck.isValid()) {
    errorOut = "Ошибка запроса";
    return 0;
  }
  userCheck.bind(1, toUserId);
  if (!userCheck.step()) {
    errorOut = "Пользователь не найден";
    return 0;
  }
  SqliteStatement dupCheck(
      handle,
      "SELECT id FROM chess_pvp_challenges "
      "WHERE from_user_id = ? AND to_user_id = ? AND status = 'PENDING' "
      "LIMIT 1;");
  if (dupCheck.isValid()) {
    dupCheck.bind(1, fromUserId);
    dupCheck.bind(2, toUserId);
    if (dupCheck.step()) {
      return dupCheck.getInt64(0);
    }
  }
  SqliteStatement activeMatchCheck(
      handle, "SELECT 1 FROM chess_pvp_matches "
              "WHERE status = 'ACTIVE' AND "
              "((white_user_id = ? AND black_user_id = ?) OR "
              " (white_user_id = ? AND black_user_id = ?)) LIMIT 1;");
  if (activeMatchCheck.isValid()) {
    activeMatchCheck.bind(1, fromUserId);
    activeMatchCheck.bind(2, toUserId);
    activeMatchCheck.bind(3, toUserId);
    activeMatchCheck.bind(4, fromUserId);
    if (activeMatchCheck.step()) {
      errorOut = "У вас уже идёт активная партия с этим игроком";
      return 0;
    }
  }
  SqliteStatement ins(handle,
                      "INSERT INTO chess_pvp_challenges "
                      "(from_user_id, to_user_id, challenger_color, status) "
                      "VALUES (?, ?, ?, 'PENDING');");
  if (!ins.isValid()) {
    errorOut = "Не удалось создать вызов";
    return 0;
  }
  ins.bind(1, fromUserId);
  ins.bind(2, toUserId);
  ins.bind(3, challengerColor == "b" ? "b" : "w");
  if (ins.stepResult() != SQLITE_DONE) {
    errorOut = "Не удалось сохранить вызов";
    return 0;
  }
  return db->lastInsertRowId();
}

nlohmann::json ChessPvpRepository::respondChallenge(int64_t userId,
                                                    int64_t challengeId,
                                                    bool accept,
                                                    std::string &errorOut) {
  nlohmann::json matchOut = nullptr;
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle || userId <= 0 || challengeId <= 0) {
    errorOut = "Некорректные параметры";
    return matchOut;
  }
  SqliteStatement sel(
      handle, "SELECT from_user_id, to_user_id, challenger_color, status "
              "FROM chess_pvp_challenges WHERE id = ? LIMIT 1;");
  if (!sel.isValid()) {
    errorOut = "Ошибка запроса";
    return matchOut;
  }
  sel.bind(1, challengeId);
  if (!sel.step()) {
    errorOut = "Вызов не найден";
    return matchOut;
  }
  int64_t fromUserId = sel.getInt64(0);
  int64_t toUserId = sel.getInt64(1);
  std::string challengerColor = sel.getText(2);
  std::string status = sel.getText(3);
  if (toUserId != userId) {
    errorOut = "Нет прав на ответ по этому вызову";
    return matchOut;
  }
  if (status != "PENDING") {
    errorOut = "Вызов уже обработан";
    return matchOut;
  }
  SqliteStatement upd(
      handle, "UPDATE chess_pvp_challenges SET status = ? WHERE id = ?;");
  if (!upd.isValid()) {
    errorOut = "Ошибка обновления вызова";
    return matchOut;
  }
  upd.bind(1, accept ? "ACCEPTED" : "DECLINED");
  upd.bind(2, challengeId);
  if (upd.stepResult() != SQLITE_DONE) {
    errorOut = "Не удалось обновить статус вызова";
    return matchOut;
  }
  if (!accept) {
    return matchOut;
  }
  int64_t whiteUserId = challengerColor == "b" ? toUserId : fromUserId;
  int64_t blackUserId = challengerColor == "b" ? fromUserId : toUserId;
  SqliteStatement createMatch(handle,
                              "INSERT INTO chess_pvp_matches "
                              "(white_user_id, black_user_id, turn, status) "
                              "VALUES (?, ?, 'w', 'ACTIVE');");
  if (!createMatch.isValid()) {
    errorOut = "Не удалось создать партию";
    return matchOut;
  }
  createMatch.bind(1, whiteUserId);
  createMatch.bind(2, blackUserId);
  if (createMatch.stepResult() != SQLITE_DONE) {
    errorOut = "Ошибка сохранения партии";
    return matchOut;
  }
  int64_t matchId = db->lastInsertRowId();
  return fetchMatchLocked(handle, matchId);
}

nlohmann::json ChessPvpRepository::getState(int64_t userId) {
  nlohmann::json incoming = nlohmann::json::array();
  nlohmann::json activeMatches = nlohmann::json::array();
  nlohmann::json finishedMatches = nlohmann::json::array();
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle || userId <= 0) {
    return {{"incoming", incoming},
            {"active_matches", activeMatches},
            {"finished_matches", finishedMatches}};
  }
  SqliteStatement chStmt(
      handle,
      "SELECT c.id, c.from_user_id, u1.username, c.to_user_id, u2.username, "
      "c.challenger_color, datetime(c.created_at, 'localtime') "
      "FROM chess_pvp_challenges c "
      "JOIN users u1 ON u1.id = c.from_user_id "
      "JOIN users u2 ON u2.id = c.to_user_id "
      "WHERE c.to_user_id = ? AND c.status = 'PENDING' "
      "ORDER BY c.id DESC;");
  if (chStmt.isValid()) {
    chStmt.bind(1, userId);
    while (chStmt.step()) {
      incoming.push_back({{"id", chStmt.getInt64(0)},
                          {"from_user_id", chStmt.getInt64(1)},
                          {"from_username", chStmt.getText(2)},
                          {"to_user_id", chStmt.getInt64(3)},
                          {"to_username", chStmt.getText(4)},
                          {"challenger_color", chStmt.getText(5)},
                          {"created_at", chStmt.getText(6)}});
    }
  }
  SqliteStatement mStmt(
      handle,
      "SELECT m.id, m.white_user_id, uw.username, m.black_user_id, "
      "ub.username, "
      "m.uci_moves, m.san_moves, m.turn, m.status, m.winner_color, "
      "datetime(m.updated_at, 'localtime') "
      "FROM chess_pvp_matches m "
      "JOIN users uw ON uw.id = m.white_user_id "
      "JOIN users ub ON ub.id = m.black_user_id "
      "WHERE (m.white_user_id = ? OR m.black_user_id = ?) AND ("
      "  m.status = 'ACTIVE' OR "
      "  (m.status = 'FINISHED' AND m.updated_at >= datetime('now', '-30 "
      "seconds'))"
      ") "
      "ORDER BY m.updated_at DESC, m.id DESC;");
  if (mStmt.isValid()) {
    mStmt.bind(1, userId);
    mStmt.bind(2, userId);
    while (mStmt.step()) {
      nlohmann::json item = {{"id", mStmt.getInt64(0)},
                             {"white_user_id", mStmt.getInt64(1)},
                             {"white_username", mStmt.getText(2)},
                             {"black_user_id", mStmt.getInt64(3)},
                             {"black_username", mStmt.getText(4)},
                             {"uci_moves", mStmt.getText(5)},
                             {"san_moves", mStmt.getText(6)},
                             {"turn", mStmt.getText(7)},
                             {"status", mStmt.getText(8)},
                             {"winner_color", mStmt.getText(9)},
                             {"updated_at", mStmt.getText(10)}};
      if (mStmt.getText(8) == "ACTIVE") {
        activeMatches.push_back(std::move(item));
      } else {
        finishedMatches.push_back(std::move(item));
      }
    }
  }
  return {{"incoming", incoming},
          {"active_matches", activeMatches},
          {"finished_matches", finishedMatches}};
}

nlohmann::json ChessPvpRepository::submitMove(int64_t userId, int64_t matchId,
                                              const std::string &uciMoves,
                                              const std::string &sanMoves,
                                              const std::string &nextTurn,
                                              const std::string &finishedResult,
                                              std::string &errorOut) {
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle || userId <= 0 || matchId <= 0) {
    errorOut = "Некорректные данные хода";
    return nullptr;
  }
  SqliteStatement sel(handle,
                      "SELECT white_user_id, black_user_id, turn, status "
                      "FROM chess_pvp_matches WHERE id = ? LIMIT 1;");
  if (!sel.isValid()) {
    errorOut = "Ошибка запроса";
    return nullptr;
  }
  sel.bind(1, matchId);
  if (!sel.step()) {
    errorOut = "Партия не найдена";
    return nullptr;
  }
  int64_t whiteUserId = sel.getInt64(0);
  int64_t blackUserId = sel.getInt64(1);
  std::string currentTurn = sel.getText(2);
  std::string status = sel.getText(3);
  if (status != "ACTIVE") {
    errorOut = "Партия уже завершена";
    return nullptr;
  }
  if ((currentTurn == "w" && userId != whiteUserId) ||
      (currentTurn == "b" && userId != blackUserId)) {
    errorOut = "Сейчас не ваш ход";
    return nullptr;
  }
  std::string nextStatus = "ACTIVE";
  std::string winnerColor;
  if (finishedResult == "WIN") {
    nextStatus = "FINISHED";
    winnerColor = currentTurn;
  } else if (finishedResult == "LOSS") {
    nextStatus = "FINISHED";
    winnerColor = currentTurn == "w" ? "b" : "w";
  } else if (finishedResult == "DRAW") {
    nextStatus = "FINISHED";
    winnerColor = "DRAW";
  }
  std::string normalizedNextTurn = nextTurn == "b" ? "b" : "w";
  SqliteStatement upd(handle, "UPDATE chess_pvp_matches SET "
                              "uci_moves = ?, san_moves = ?, turn = ?, "
                              "status = ?, winner_color = ?, "
                              "updated_at = CURRENT_TIMESTAMP "
                              "WHERE id = ?;");
  if (!upd.isValid()) {
    errorOut = "Ошибка сохранения хода";
    return nullptr;
  }
  upd.bind(1, uciMoves);
  upd.bind(2, sanMoves);
  upd.bind(3, normalizedNextTurn);
  upd.bind(4, nextStatus);
  upd.bind(5, winnerColor);
  upd.bind(6, matchId);
  if (upd.stepResult() != SQLITE_DONE) {
    errorOut = "Не удалось записать ход";
    return nullptr;
  }
  if (nextStatus == "FINISHED") {
    recordFinishedGamesLocked(handle, whiteUserId, blackUserId, winnerColor,
                              uciMoves, sanMoves);
  }
  return fetchMatchLocked(handle, matchId);
}

nlohmann::json ChessPvpRepository::resignMatch(int64_t userId,
                                               int64_t matchId) {
  auto guard = db->lock();
  sqlite3 *handle = db->handle();
  if (!handle || userId <= 0 || matchId <= 0) {
    return nullptr;
  }
  SqliteStatement sel(
      handle,
      "SELECT white_user_id, black_user_id, uci_moves, san_moves, status "
      "FROM chess_pvp_matches WHERE id = ? LIMIT 1;");
  if (!sel.isValid()) {
    return nullptr;
  }
  sel.bind(1, matchId);
  if (!sel.step()) {
    return nullptr;
  }
  int64_t whiteUserId = sel.getInt64(0);
  int64_t blackUserId = sel.getInt64(1);
  std::string uciMoves = sel.getText(2);
  std::string sanMoves = sel.getText(3);
  std::string status = sel.getText(4);
  if (status != "ACTIVE" || (userId != whiteUserId && userId != blackUserId)) {
    return nullptr;
  }
  std::string winnerColor = userId == whiteUserId ? "b" : "w";
  SqliteStatement upd(handle, "UPDATE chess_pvp_matches SET "
                              "status = 'FINISHED', winner_color = ?, "
                              "updated_at = CURRENT_TIMESTAMP "
                              "WHERE id = ?;");
  if (!upd.isValid()) {
    return nullptr;
  }
  upd.bind(1, winnerColor);
  upd.bind(2, matchId);
  if (upd.stepResult() != SQLITE_DONE) {
    return nullptr;
  }
  recordFinishedGamesLocked(handle, whiteUserId, blackUserId, winnerColor,
                            uciMoves, sanMoves);
  return fetchMatchLocked(handle, matchId);
}

nlohmann::json ChessPvpRepository::fetchMatchLocked(sqlite3 *handle,
                                                    int64_t matchId) {
  SqliteStatement stmt(
      handle, "SELECT m.id, m.white_user_id, uw.username, m.black_user_id, "
              "ub.username, "
              "m.uci_moves, m.san_moves, m.turn, m.status, m.winner_color, "
              "datetime(m.updated_at, 'localtime') "
              "FROM chess_pvp_matches m "
              "JOIN users uw ON uw.id = m.white_user_id "
              "JOIN users ub ON ub.id = m.black_user_id "
              "WHERE m.id = ? LIMIT 1;");
  if (!stmt.isValid()) {
    return nullptr;
  }
  stmt.bind(1, matchId);
  if (!stmt.step()) {
    return nullptr;
  }
  return {{"id", stmt.getInt64(0)},
          {"white_user_id", stmt.getInt64(1)},
          {"white_username", stmt.getText(2)},
          {"black_user_id", stmt.getInt64(3)},
          {"black_username", stmt.getText(4)},
          {"uci_moves", stmt.getText(5)},
          {"san_moves", stmt.getText(6)},
          {"turn", stmt.getText(7)},
          {"status", stmt.getText(8)},
          {"winner_color", stmt.getText(9)},
          {"updated_at", stmt.getText(10)}};
}

void ChessPvpRepository::recordFinishedGamesLocked(
    sqlite3 *handle, int64_t whiteUserId, int64_t blackUserId,
    const std::string &winnerColor, const std::string &uciMoves,
    const std::string &sanMoves) {
  std::istringstream iss(uciMoves);
  std::string tok;
  int plies = 0;
  while (iss >> tok) {
    plies += 1;
  }
  if (plies == 0) {
    return;
  }
  int movesCount = (plies + 1) / 2;
  std::string whiteRes =
      winnerColor == "DRAW" ? "DRAW" : (winnerColor == "w" ? "WIN" : "LOSS");
  std::string blackRes =
      winnerColor == "DRAW" ? "DRAW" : (winnerColor == "b" ? "WIN" : "LOSS");
  const std::vector<std::tuple<int64_t, std::string, std::string>> rows = {
      {whiteUserId, "w", whiteRes}, {blackUserId, "b", blackRes}};
  for (const auto &[uid, col, res] : rows) {
    SqliteStatement stmt(
        handle,
        "INSERT INTO chess_games (user_id, level, player_color, result, "
        "score, moves_count, uci_moves, san_moves) "
        "VALUES (?, -1, ?, ?, 0, ?, ?, ?);");
    if (stmt.isValid()) {
      stmt.bind(1, uid);
      stmt.bind(2, col);
      stmt.bind(3, res);
      stmt.bind(4, static_cast<int64_t>(movesCount));
      stmt.bind(5, uciMoves);
      stmt.bind(6, sanMoves);
      stmt.stepResult();
    }
  }
}
