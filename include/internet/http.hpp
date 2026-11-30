#pragma once

#include "get_enabled_modules.hpp"
#ifdef CBU_INTERNET_ENABLED
#ifdef CBU_HTTP_ENABLED

#include <boost/beast.hpp>
#include "socket.hpp"

namespace cbu {
    class HTTP {
    public:
        struct Response {

        };

        static HTTP get();
        static HTTP post();

        BaseSocket<Response> success;
        void start_async();
    };
}

#endif
#endif
