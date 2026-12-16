#pragma once

#include <html-server/app/App.h>
#include <html-server/controllers/RestController.h>
#include <html-server/fs/StaticFileHandler.h>
#include <html-server/templates/HttpResponse.h>
#include <memory>

class GameController : public RestController<App> {
public:
  explicit GameController(App &app);
  ~GameController() override = default;

protected:
  void register_all_routes() override;

private:
  StringHttpResponse handleRoot(const StringHttpRequest &req);
  StringHttpResponse handleServeStatic(const StringHttpRequest &req);
  StaticFileHandler localHandler;
};
