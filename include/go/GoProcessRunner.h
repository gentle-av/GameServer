#pragma once

#include <functional>
#include <string>
#include <vector>

class GoProcessRunner {
public:
  using LineHandler = std::function<bool(const std::string &line)>;
  static void run(const std::string &binaryPath,
                  const std::vector<std::string> &args,
                  const std::string &gtpScript, int timeoutMs,
                  const LineHandler &onLine);
};
