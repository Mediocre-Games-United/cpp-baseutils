#include "cli.hpp"

#include <cerrno>
#include <iostream>
#include <poll.h>
#include <termios.h>
#include <unistd.h>

static termios old_settings{};
static std::string sticky_input;
static std::string last_string;
static bool is_cli_mode = false;
static bool input_active = false;
static std::size_t cursor_pos = 0;
static std::string previous_string;
static std::string draft_string;
static bool history_selected = false;


static void update() {
    if (!is_cli_mode || !input_active) return;

    std::cout << '\r' << "\x1b[2K"
    << sticky_input << last_string;

    const std::size_t chars_after_cursor = last_string.size() - cursor_pos;
    if (chars_after_cursor > 0)
        std::cout << "\x1b[" << chars_after_cursor << 'D';

    std::cout << std::flush;
}

// Read one byte only if it arrives within the timeout.
static bool read_byte(unsigned char& c, int timeout_ms) {
    pollfd pfd{STDIN_FILENO, POLLIN, 0};
    int result;

    do {
        result = poll(&pfd, 1, timeout_ms);
    } while (result == -1 && errno == EINTR);

    if (result <= 0) return false;

    ssize_t n;
    do {
        n = ::read(STDIN_FILENO, &c, 1);
    } while (n == -1 && errno == EINTR);

    return n == 1;
}

void cbu::cli_init() {
    if (tcgetattr(STDIN_FILENO, &old_settings) == -1) return;

    termios settings = old_settings;
    settings.c_lflag &= ~(ICANON | ECHO | ISIG);
    settings.c_cc[VMIN] = 1;
    settings.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSANOW, &settings) == -1) return;

    is_cli_mode = true;
}

void cbu::cli_deinit() {
    input_active = false;

    if (is_cli_mode)
        tcsetattr(STDIN_FILENO, TCSANOW, &old_settings);

    is_cli_mode = false;
}

void cbu::cli_input(string txt, ansi_color_code color) {
    sticky_input = ansi_wrap_string(std::format("{}: ", txt), color);
    update(); // Prints only if cli_get_string() is currently active.
}

void cbu::cli_output(string txt, ansi_color_code color) {
    detail::logger_out(std::format("{}\n", ansi_wrap_string(txt, color)));
}

void cbu::detail::logger_out(std::string r) {
    if (!is_cli_mode || !input_active) {
        std::cout << r << std::flush;
        return;
    }

    // Print the log above the active prompt, then redraw the input.
    std::cout << '\r' << "\x1b[2K" << r;
    if (r.empty() || r.back() != '\n')
        std::cout << '\n';

    update();
}

string cbu::cli_get_string() {
    if (!is_cli_mode) return {};

    last_string.clear();
    cursor_pos = 0;
    history_selected = false;
    draft_string.clear();
    input_active = true;
    update();

    for (;;) {
        unsigned char c;
        if (!read_byte(c, -1)) {
            input_active = false;
            last_string.clear();
            return {};
        }

        if (c == 3) { // Ctrl+C
            input_active = false;
            last_string.clear();
            std::cout << '\n' << std::flush;
            return {};
        }

        if (c == '\n' || c == '\r') {
            std::string result = last_string;
            if (!result.empty()) previous_string = result;

            input_active = false;
            last_string.clear();
            std::cout << '\n' << std::flush;
            return result;
        }

        if (c == 27) { // Escape sequence, commonly used for arrow keys
            unsigned char second, third;
            if (!read_byte(second, 30) || second != '[' ||
                !read_byte(third, 30)) {
                continue;
                }

                switch (third) {
                    case 'A': // Up: select previous submitted string
                        if (!previous_string.empty() && !history_selected) {
                            draft_string = last_string;
                            last_string = previous_string;
                            cursor_pos = last_string.size();
                            history_selected = true;
                        }
                        break;

                    case 'B': // Down: deselect history and restore the draft
                        if (history_selected) {
                            last_string = draft_string;
                            cursor_pos = last_string.size();
                            history_selected = false;
                        }
                        break;

                    case 'D': // Left
                        if (cursor_pos > 0) --cursor_pos;
                        break;

                    case 'C': // Right
                        if (cursor_pos < last_string.size()) ++cursor_pos;
                        break;

                    case 'H': // Home
                        cursor_pos = 0;
                        break;

                    case 'F': // End
                        cursor_pos = last_string.size();
                        break;

                    case '3': // Delete is usually ESC [ 3 ~
                        if (read_byte(second, 30) && second == '~' &&
                            cursor_pos < last_string.size()) {
                            last_string.erase(cursor_pos, 1);
                            }
                            break;

                    default:
                        break;
                }

                update();
                continue;
        }

        if (c == 8 || c == 127) { // Backspace
            if (cursor_pos > 0) {
                last_string.erase(cursor_pos - 1, 1);
                --cursor_pos;
                update();
            }
            continue;
        }

        if (c >= 32 && c <= 126) { // Printable ASCII
            last_string.insert(last_string.begin() + cursor_pos,
                               static_cast<char>(c));
            ++cursor_pos;
            update();
        }
    }
}



