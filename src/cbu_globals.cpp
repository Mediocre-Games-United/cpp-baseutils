#include "cbu_state.hpp"
#include "internet.hpp"
#include "time.hpp"
#include "get_enabled_modules.hpp"

cbu::GlobalCBUState cbu::global_state = {};
Clock main_clock{};

#ifdef CBU_INTERNET_ENABLED
cbu::IoRunner cbu::internet_io{};

#endif
