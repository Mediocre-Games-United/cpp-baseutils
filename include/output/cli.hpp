#pragma once

#include "cbu_state.hpp"
#include "find_config.hpp"
#include "ansi.hpp"
#include "base_types.hpp"
#include "file.hpp"
#include "logger.hpp"
#include "base_string.hpp"
#include <filesystem>
#include <format>
#include <iostream>
#include <mutex>
#include <string>

namespace cbu {
    namespace detail {
        void logger_out(std::string r);
    }
    void cli_init();
    void cli_deinit();

    void cli_input(string txt,ansi_color_code color = ansi_color_white);
    void cli_output(string txt,ansi_color_code color = ansi_color_white);

    string cli_get_string();
    bool cli_get_valid_string(string *target);

#ifdef _WIN32
    bool cli_get_valid_dirpath(fpath *target,fpath cwd = "C:/");
#else
    bool cli_get_valid_dirpath(fpath *target,fpath cwd = "/");
#endif
    bool cli_get_valid_int(int *target,int min,int max,bool default_enabled = false,int default_value = 0);
    bool cli_get_valid_bool(bool *target,bool default_enabled = false,bool default_value = false);
}
