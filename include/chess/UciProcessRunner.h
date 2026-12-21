#pragma once

#include <functional>
#include <string>

class UciProcessRunner {
public:
  using LineHandler = std::function<bool(const std::string &line)>;
  static void run(const std::string &binaryPath, const std::string &uciScript,
                  int timeoutMs, const LineHandler &onLine);
};
