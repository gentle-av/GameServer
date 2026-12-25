#include "go/GoProcessRunner.h"
#include <chrono>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include "go/GoProcessRunner.h"
#include <chrono>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

void GoProcessRunner::run(const std::string &binaryPath,
                          const std::vector<std::string> &args,
                          const std::string &gtpScript, int timeoutMs,
                          const LineHandler &onLine) {
  int inPipe[2];
  int outPipe[2];
  if (pipe(inPipe) != 0) {
    return;
  }
  if (pipe(outPipe) != 0) {
    close(inPipe[0]);
    close(inPipe[1]);
    return;
  }
  pid_t pid = fork();
  if (pid < 0) {
    close(inPipe[0]);
    close(inPipe[1]);
    close(outPipe[0]);
    close(outPipe[1]);
    return;
  }
  if (pid == 0) {
    dup2(inPipe[0], STDIN_FILENO);
    dup2(outPipe[1], STDOUT_FILENO);
    dup2(outPipe[1], STDERR_FILENO);
    close(inPipe[0]);
    close(inPipe[1]);
    close(outPipe[0]);
    close(outPipe[1]);
    std::vector<char *> argv;
    argv.push_back(const_cast<char *>(binaryPath.c_str()));
    for (const auto &arg : args) {
      argv.push_back(const_cast<char *>(arg.c_str()));
    }
    argv.push_back(nullptr);
    execv(binaryPath.c_str(), argv.data());
    _exit(127);
  }
  close(inPipe[0]);
  close(outPipe[1]);
  size_t totalWritten = 0;
  while (totalWritten < gtpScript.size()) {
    ssize_t written = write(inPipe[1], gtpScript.data() + totalWritten,
                            gtpScript.size() - totalWritten);
    if (written <= 0) {
      break;
    }
    totalWritten += static_cast<size_t>(written);
  }
  close(inPipe[1]);
  int flags = fcntl(outPipe[0], F_GETFL, 0);
  fcntl(outPipe[0], F_SETFL, flags | O_NONBLOCK);
  std::string buffer;
  char chunk[1024];
  auto start = std::chrono::steady_clock::now();
  bool finished = false;
  while (!finished) {
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::steady_clock::now() - start)
                       .count();
    if (elapsed >= timeoutMs) {
      break;
    }
    struct pollfd pfd{};
    pfd.fd = outPipe[0];
    pfd.events = POLLIN;
    int waitMs = static_cast<int>(timeoutMs - elapsed);
    int ready = poll(&pfd, 1, waitMs > 100 ? 100 : waitMs);
    if (ready > 0) {
      while (true) {
        ssize_t bytesRead = read(outPipe[0], chunk, sizeof(chunk));
        if (bytesRead > 0) {
          buffer.append(chunk, static_cast<size_t>(bytesRead));
          size_t pos = 0;
          while ((pos = buffer.find('\n')) != std::string::npos) {
            std::string line = buffer.substr(0, pos);
            buffer.erase(0, pos + 1);
            if (!line.empty() && line.back() == '\r') {
              line.pop_back();
            }
            if (onLine(line)) {
              finished = true;
              break;
            }
          }
          if (finished) {
            break;
          }
        } else if (bytesRead == 0) {
          finished = true;
          break;
        } else {
          break;
        }
      }
    } else if (ready < 0) {
      break;
    }
  }
  close(outPipe[0]);
  int status = 0;
  if (waitpid(pid, &status, WNOHANG) == 0) {
    kill(pid, SIGKILL);
    waitpid(pid, &status, 0);
  }
}
