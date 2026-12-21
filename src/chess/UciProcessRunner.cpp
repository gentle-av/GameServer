#include "chess/UciProcessRunner.h"
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

void UciProcessRunner::run(const std::string &binaryPath,
                           const std::string &uciScript, int timeoutMs,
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
    int devNull = open("/dev/null", O_WRONLY);
    if (devNull >= 0) {
      dup2(devNull, STDERR_FILENO);
      close(devNull);
    }
    close(inPipe[0]);
    close(inPipe[1]);
    close(outPipe[0]);
    close(outPipe[1]);
    execl(binaryPath.c_str(), binaryPath.c_str(), nullptr);
    _exit(127);
  }
  close(inPipe[0]);
  close(outPipe[1]);
  ssize_t written = write(inPipe[1], uciScript.data(), uciScript.size());
  (void)written;
  std::string buffer;
  bool stopReading = false;
  char chunk[512];
  struct pollfd pfd{};
  pfd.fd = outPipe[0];
  pfd.events = POLLIN;
  while (!stopReading) {
    int pr = poll(&pfd, 1, timeoutMs);
    if (pr <= 0) {
      break;
    }
    ssize_t n = read(outPipe[0], chunk, sizeof(chunk));
    if (n <= 0) {
      break;
    }
    buffer.append(chunk, static_cast<size_t>(n));
    size_t pos = 0;
    while (true) {
      size_t nl = buffer.find('\n', pos);
      if (nl == std::string::npos) {
        buffer.erase(0, pos);
        break;
      }
      std::string line = buffer.substr(pos, nl - pos);
      if (!line.empty() && line.back() == '\r') {
        line.pop_back();
      }
      if (!onLine(line)) {
        stopReading = true;
        break;
      }
      pos = nl + 1;
    }
  }
  const char *quitCmd = "quit\n";
  ssize_t quitWritten = write(inPipe[1], quitCmd, 5);
  (void)quitWritten;
  close(inPipe[1]);
  close(outPipe[0]);
  int status = 0;
  if (waitpid(pid, &status, WNOHANG) == 0) {
    usleep(20000);
    if (waitpid(pid, &status, WNOHANG) == 0) {
      kill(pid, SIGKILL);
      waitpid(pid, &status, 0);
    }
  }
}
