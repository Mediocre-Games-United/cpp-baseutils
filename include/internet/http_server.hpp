#pragma once

#include "get_enabled_modules.hpp"
#include "socket.hpp"
#include <boost/asio/ip/tcp.hpp>

#ifdef CBU_INTERNET_ENABLED
#ifdef CBU_HTTP_SERVER_ENABLED
#ifdef CBU_HTTP_ENABLED


#include "base_types.hpp"

namespace cbu {
    class HTTPServer {
    public:
        HTTPServer(U16 port);
        void start_async();
        void stop();

        Socket stopped;
    private:
        std::atomic<bool> running = false;
        boost::asio::ip::tcp::acceptor _acceptor;
        void do_accept();
    };
}

#endif
#endif
#endif
