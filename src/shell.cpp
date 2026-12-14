// shell.cpp
#include "shell.hpp"

#include <cerrno>
#include <fcntl.h>
#include <filesystem>
#include <string>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

namespace cbu::detail {
    namespace {

        U8 wait_for_child(pid_t pid) {
            int status = 0;

            while (waitpid(pid, &status, 0) == -1) {
                if (errno == EINTR)
                    continue;
                return 255; // Could not retrieve child status.
            }

            if (WIFEXITED(status))
                return static_cast<U8>(WEXITSTATUS(status));

            return 255; // The process was terminated by a signal.
        }

        pid_t start_shell(const fpath& dir, const std::string& cmd,
                          int stdout_fd, int stderr_fd, int stdin_fd) {
            const pid_t pid = fork();
            if (pid != 0) return pid; // Child PID, or -1 on failure.

            if (chdir(dir.c_str()) == -1) _exit(126);

            if (stdin_fd >= 0 && dup2(stdin_fd, STDIN_FILENO) == -1)
                _exit(126);
            if (stdout_fd >= 0 && dup2(stdout_fd, STDOUT_FILENO) == -1)
                _exit(126);
            if (stderr_fd >= 0 && dup2(stderr_fd, STDERR_FILENO) == -1)
                _exit(126);

            execl("/bin/sh", "sh", "-c", cmd.c_str(), static_cast<char*>(nullptr));
            _exit(127);
                          }

    } // namespace

    U8 run_shell_command_capture(fpath dir, string cmd, std::string* out) {
        if (!out)
            return 255;

        out->clear();

        int pipe_fd[2];
        if (pipe(pipe_fd) == -1)
            return 255;

        const int null_fd = open("/dev/null", O_RDONLY);
        if (null_fd == -1) {
            close(pipe_fd[0]);
            close(pipe_fd[1]);
            return 255;
        }

        const std::string command(cmd);
        const pid_t pid = start_shell(dir, command, pipe_fd[1], pipe_fd[1], null_fd);

        close(null_fd);
        close(pipe_fd[1]);

        if (pid == -1) {
            close(pipe_fd[0]);
            return 255;
        }

        char buffer[4096];
        for (;;) {
            const ssize_t n = read(pipe_fd[0], buffer, sizeof(buffer));
            if (n > 0) {
                out->append(buffer, static_cast<std::size_t>(n));
            } else if (n == 0) {
                break;
            } else if (errno != EINTR) {
                close(pipe_fd[0]);
                wait_for_child(pid);
                return 255;
            }
        }

        close(pipe_fd[0]);
        return wait_for_child(pid);
    }

    U8 run_shell_command_stream(fpath dir, string cmd) {
        const std::string command(cmd);
        const pid_t pid = start_shell(dir, command, -1, -1, -1);

        if (pid == -1)
            return 255;

        return wait_for_child(pid);
    }

} // namespace cbu::detail
