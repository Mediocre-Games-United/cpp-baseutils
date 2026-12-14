#include "cli.hpp"
#include <termios.h>
#include <iostream>
#include <unistd.h>


static termios old_settings{};
static std::string sticky_input = "";
static bool is_cli_mode = false;
static std::string last_string = "";

static void update() {
    if (!is_cli_mode) return;

    std::cout << '\r' << "\x1b[2K"
    << sticky_input << last_string
    << std::flush;
}
void cbu::cli_init() {
    if (tcgetattr(STDIN_FILENO, &old_settings) == -1) return;

    termios settings = old_settings;
    settings.c_lflag &= ~(ICANON | ECHO | ISIG);
    settings.c_cc[VMIN] = 1;
    settings.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSANOW, &settings) == -1) return;

    is_cli_mode = true;
    update();
}

void cbu::cli_deinit() {
    if (is_cli_mode) {
        tcsetattr(STDIN_FILENO, TCSANOW, &old_settings);
    }
    is_cli_mode = false;
}
void cbu::cli_input(string txt, ansi_color_code color) { // should be at the very bottom
    sticky_input = ansi_wrap_string(std::format("{}: ", txt), color);
    update();
}
void cbu::cli_output(string txt, ansi_color_code color) {
    detail::logger_out(std::format("{}\n", ansi_wrap_string(txt, color)));
}


void cbu::detail::logger_out(std::string r) {
    if (!is_cli_mode) {
        std::cout << r << std::flush;
        return;
    }

    // Clear the input line, print the log, then redraw the prompt and input.
    std::cout << '\r' << "\x1b[2K"
    << r
    << sticky_input << last_string
    << std::flush;
}

string cbu::cli_get_string() {
    if (!is_cli_mode) return {};

    last_string.clear();
    update();

    for (;;) {
        unsigned char c;
        const ssize_t n = ::read(STDIN_FILENO, &c, 1);

        if (n == -1) {
            if (errno == EINTR) continue;
            break;
        }
        if (n == 0) break;

        if (c == 3) { // Ctrl+C, since ISIG is disabled
            last_string.clear();
            update();
            return {};
        }

        if (c == '\n' || c == '\r') {
            string result = last_string;
            last_string.clear();
            std::cout << '\n' << std::flush;
            return result;
        }

        if (c == 8 || c == 127) { // Backspace on common terminals
            if (!last_string.empty()) {
                last_string.pop_back();
                update();
            }
            continue;
        }

        if (c >= 32 && c <= 126) { // Printable ASCII
            last_string.push_back(static_cast<char>(c));
            update();
        }
    }

    last_string.clear();
    return {};
}


bool cbu::cli_get_valid_string(string *target) {
    string raw = cbu::cli_get_string();
    if (raw.empty())
        return false;

    *target = raw;
    return true;
}
bool cbu::cli_get_valid_dirpath(fpath *target, fpath cwd) {
    cli_output("Welcome to the directory select utility!");
    string cmd;
    while (true) {
        cli_input(std::format("@[{}]: q to cancel h to help", cwd));
        cmd = cli_get_string();
        if (cmd == "h") {
            cli_output("[ls] list the current directory\n[cd] change working "
            "directory\n[s] submit current directory\n[q] cancel");
            continue;
        }
        if (cmd == "q") {
            return false;
        }
        if (cmd == "s") {
            log_debug(std::format("Submitting directory {}", cwd));
            break;
        }
        if (cmd == "ls") {
            auto ret = iterate_dir(cwd);
            bool is_empty = true;
            for (auto &s : ret) {
                if (!std::filesystem::is_directory(s))
                    continue;
                is_empty = false;
                auto rel = std::filesystem::relative(s, cwd);
                cli_output(std::format("{}", fpath(rel)));
            }
            if (is_empty)
                cli_output("Current working directory empty");
            continue;
        }
        if (cmd.starts_with("cd ")) {
            string sub = cmd.substr(3);
            fpath n = cwd / sub;
            n = std::filesystem::path(n).lexically_normal();
            if (!std::filesystem::is_directory(n)) {
                log_warn(std::format("{} is not a directory!", n));
                continue;
            }

            cwd = n;
        }
    }

    *target = cwd;
    return true;
}
bool cbu::cli_get_valid_int(int *target, int min, int max,
                       bool default_enabled, int default_value) {
    string str = cbu::cli_get_string();
    if (str.empty()) {
        if (default_enabled) {
            *target = default_value;
            return true;
        }
        return false;
    }
    int raw = atoi(str);
    if (raw < min)
        return false;
    if (raw > max)
        return false;
    *target = raw;

    return true;
                       }
                       bool cbu::cli_get_valid_bool(bool *target, bool default_enabled,
                                               bool default_value) {
                           string raw = cbu::cli_get_string();
                           if (raw.empty()) {
                               if (default_enabled)
                                   return default_value;
                               return false;
                           }
                           raw = raw.to_uppercase();
                           if (raw == "TRUE" || raw == "YES" || raw == "Y" || raw == "T") {
                               *target = true;
                               return true;
                           }
                           if (raw == "FALSE" || raw == "NO" || raw == "N" || raw == "F") {
                               *target = false;
                               return true;
                           }
                           if (default_enabled)
                               return default_value;

                           return false;
                                               }
