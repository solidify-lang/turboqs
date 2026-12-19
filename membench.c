/* membench: run a command, report its peak RSS (KB) and wall time (ms).
 * Uses wait4(2) rusage, so it works on Linux/Android without GNU time.
 * Build: cc -O2 -o membench membench.c   Usage: ./membench ./rvm prog.sld */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <sys/time.h>

static double now_ms(void) {
  struct timeval tv; gettimeofday(&tv, NULL);
  return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

int main(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr, "usage: membench cmd [args...]\n"); return 2; }
  double t0 = now_ms();
  pid_t pid = fork();
  if (pid < 0) { perror("fork"); return 1; }
  if (pid == 0) { execvp(argv[1], &argv[1]); perror("exec"); _exit(127); }
  int status = 0;
  struct rusage ru; memset(&ru, 0, sizeof(ru));
  if (wait4(pid, &status, 0, &ru) < 0) { perror("wait4"); return 1; }
  double t1 = now_ms();
  if (!WIFEXITED(status)) {
    fprintf(stderr, "child failed by signal %d\n", WTERMSIG(status));
    return 1;
  }
  printf("rss=%ld KB  time=%.1f ms  exit=%d\n", (long)ru.ru_maxrss, t1 - t0, WEXITSTATUS(status));
  return 0;
}