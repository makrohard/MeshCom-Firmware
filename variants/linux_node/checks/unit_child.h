// unit_child.h: child processes for the unit checks in test/test_softnode_*. Test code only.
//
// Some checks are about what a NEW process finds or does (a node reads its settings and its start
// arguments once per process). Such a step runs in a child process and answers with its exit code; a
// child never uses a unity macro. A test program that includes this header has no fork() and no kill()
// of its own, and its tearDown() calls unit_child::end_all().
//
// The rules, all in this file: a failed fork() gives -1 and nothing is signalled; a signal goes only to
// an id that start() returned and that was not waited for yet; a child asks for SIGKILL at its parent's
// death; every wait for a child has a limit of 60 s.
#pragma once

#include <chrono>
#include <cstdio>
#include <functional>
#include <set>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

namespace unit_child {

// Started here and not waited for yet.
inline std::set<pid_t> &children() {
    static std::set<pid_t> set;
    return set;
}

// Starts `step` in a child process. Returns the child's id, or -1: then the caller fails its check.
inline pid_t start(const std::function<int()> &step) {
    fflush(stdout);
    fflush(stderr);
    pid_t parent = getpid();
    pid_t pid = fork();
    if (pid > 0) children().insert(pid);
    if (pid != 0) return pid;
    prctl(PR_SET_PDEATHSIG, SIGKILL);   // no child outlives a test run that died
    if (getppid() != parent) _exit(99);
    _exit(step());
}

// Signals a child of this run that is still there; any other id is left alone.
inline void stop(pid_t pid, int sig) {
    if (pid > 0 && children().count(pid)) kill(pid, sig);
}

// Waits for a child, at most 60 s. Returns its exit code, 128 + the signal that ended it,
// or -1 (no such child, or it had to be killed here).
inline int finish(pid_t pid) {
    if (pid <= 0 || !children().count(pid)) return -1;
    int status = 0, answer = -1;
    // By the clock: sleeps of 1 ms each take longer than that on a busy PC.
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(60);
    while (std::chrono::steady_clock::now() < end) {
        if (waitpid(pid, &status, WNOHANG) == pid) {
            answer = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
            break;
        }
        usleep(1000);
    }
    if (answer < 0) {
        stop(pid, SIGKILL);
        waitpid(pid, &status, 0);
    }
    children().erase(pid);
    return answer;
}

inline int run(const std::function<int()> &step) { return finish(start(step)); }

// For tearDown(), also after a failed check: no child stays behind.
inline void end_all() {
    while (!children().empty()) {
        pid_t pid = *children().begin();
        stop(pid, SIGKILL);
        finish(pid);
    }
}

}  // namespace unit_child
