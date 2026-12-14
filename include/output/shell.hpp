#include <cerrno>
#include <format>
#include <string>
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#include "file.hpp"
#include "logger.hpp"

namespace cbu {
    namespace detail {
        U8 run_shell_command(fpath dir,string cmd,std::string *out);
    }

    inline U8 run_shell_nocapture(fpath dir,string cmd) {
        std::string _o;
        U8 c = detail::run_shell_command(dir,cmd,&_o);
        if (c) cbu::log_error(false,std::format("Command '{}' failed with exit code {} and output:\n{}",cmd,c,_o));

        return c;
    }
    inline U8 run_shell_silent(fpath dir,string cmd) {
        std::string _o;
        return detail::run_shell_command(dir,cmd,&_o);
    }
    inline U8 run_shell_stream(fpath dir,string cmd) {
        return detail::run_shell_command(dir,cmd,NULL);
    }
    inline U8 run_shell_capture(fpath dir,string cmd,string *out) {
        std::string _o;
        U8 c = detail::run_shell_command(dir,cmd,&_o);
        if (c) cbu::log_error(false,std::format("Command '{}' failed with exit code {} and output:\n{}",cmd,c,_o));
        *out = _o;
        return c;
    }
}
