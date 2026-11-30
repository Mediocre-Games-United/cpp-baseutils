#pragma once

#include "internet.hpp"
#include "logger.hpp"
#include "workers.hpp"
#include "get_enabled_modules.hpp"

namespace cbu {
    inline void init() {
        cbu::log_debug("Starting C baseutills");
        start_worker_threads();
#ifdef CBU_INTERNET_ENABLED
        cbu::internet_io.start();
#endif

        cbu::log_debug("C baseutils succesfully started");
    }
    inline void deinit() {
        cbu::log_debug("Stopping C baseutills...");
        quit_all_threads();
#ifdef CBU_INTERNET_ENABLED
        cbu::internet_io.stop();
#endif
    }
};
