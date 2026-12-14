#pragma once // shell.hpp
#include "base_types.hpp"
#include "file.hpp"

namespace cbu {
    namespace detail {
        U8 run_shell_command_capture(fpath dir,string cmd,std::string *out); // writes output to *out and does not capture stdin
        U8 run_shell_command_stream(fpath dir,string cmd); // switches all execu
    }

    inline U8 run_shell_nocapture(fpath dir,string cmd) {
        std::string _o;
        U8 c = detail::run_shell_command_capture(dir,cmd,&_o);
        if (c) cbu::log_error(false,std::format("Command '{}' failed with exit code {} and output:\n{}",cmd,c,_o));

        return c;
    }
    inline U8 run_shell_silent(fpath dir,string cmd) {
        std::string _o;
        return detail::run_shell_command_capture(dir,cmd,&_o);
    }
    inline U8 run_shell_stream(fpath dir,string cmd) {
        return detail::run_shell_command_stream(dir,cmd);
    }
    inline U8 run_shell_capture(fpath dir,string cmd,string *out) {
        std::string _o;
        U8 c = detail::run_shell_command_capture(dir,cmd,&_o);
        if (c) cbu::log_error(false,std::format("Command '{}' failed with exit code {} and output:\n{}",cmd,c,_o));
        *out = _o;
        return c;
    }
}
