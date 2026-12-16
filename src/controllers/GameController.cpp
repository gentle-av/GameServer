#include "controllers/GameController.h"

GameController::GameController(App &app) : RestController<App>(app) {}

void GameController::register_all_routes() {
  localHandler.setBaseDirectory("/home/avr/.local/html/Games");
  app_.get("/", [this](const StringHttpRequest &req) -> StringHttpResponse {
    return handleRoot(req);
  });
  app_.get("/static/{filename}",
           [this](const StringHttpRequest &req) -> StringHttpResponse {
             return handleServeStatic(req);
           });
}

StringHttpResponse GameController::handleRoot(const StringHttpRequest &req) {
  StringHttpResponse res;
  try {
    localHandler.serveFile("/", res);
  } catch (const std::exception &e) {
    res.setHtmlContent(std::string("Error: ") + e.what());
    res.setStatus(500);
  }
  return res;
}

StringHttpResponse
GameController::handleServeStatic(const StringHttpRequest &req) {
  StringHttpResponse res;
  try {
    std::string filename = req.getParam("filename");
    localHandler.serveFile("/static/" + filename, res);
  } catch (const std::exception &e) {
    res.setHtmlContent(std::string("Error: ") + e.what());
    res.setStatus(500);
  }
  return res;
}
