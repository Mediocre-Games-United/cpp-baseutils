#include "cli.hpp"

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
