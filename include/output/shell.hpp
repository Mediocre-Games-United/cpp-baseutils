#include <cerrno>
#include <string>
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#include "file.hpp"

namespace cbu {
    inline U8 run_shell_command(
        fpath directory,
        string command,
        std::string* output
    ) {
        int pipefd[2] = {-1, -1};

        if (output != nullptr) {
            output->clear();
            if (pipe(pipefd) == -1)
                return 255;
        }

        const pid_t pid = fork();
        if (pid == -1) {
            if (pipefd[0] != -1) close(pipefd[0]);
            if (pipefd[1] != -1) close(pipefd[1]);
            return 255;
        }

        if (pid == 0) {
            if (output != nullptr) {
                close(pipefd[0]);
                if (dup2(pipefd[1], STDOUT_FILENO) == -1 ||
                    dup2(pipefd[1], STDERR_FILENO) == -1)
                    _exit(126);
                close(pipefd[1]);
            }

            if (chdir(directory.c_str()) == -1)
                _exit(126);

            execl("/bin/sh", "sh", "-c", command.c_str(),
                static_cast<char*>(nullptr));
            _exit(127);
        }

        if (output != nullptr) {
            close(pipefd[1]);

            char buffer[4096];
            ssize_t n;

            while ((n = read(pipefd[0], buffer, sizeof(buffer))) > 0)
                output->append(buffer, static_cast<std::size_t>(n));

            close(pipefd[0]);
        } else if (isatty(STDIN_FILENO)) {
            // Give the child the terminal while it runs.
            setpgid(pid, pid);
            const pid_t originalForegroundGroup = tcgetpgrp(STDIN_FILENO);
            if (originalForegroundGroup != -1)
                tcsetpgrp(STDIN_FILENO, pid);
        }

        int status;
        while (waitpid(pid, &status, 0) == -1) {
            if (errno != EINTR)
                return 255;
        }

        if (output == nullptr && isatty(STDIN_FILENO)) {
            const pid_t originalForegroundGroup = getpgrp();
            tcsetpgrp(STDIN_FILENO, originalForegroundGroup);
        }

        if (WIFEXITED(status))
            return static_cast<U8>(WEXITSTATUS(status));
        if (WIFSIGNALED(status))
            return static_cast<U8>(128 + WTERMSIG(status));
        return 255;
    }
}
