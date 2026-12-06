#pragma once

#include "get_enabled_modules.hpp"
#include "socket.hpp"
#include <boost/asio/ip/tcp.hpp>
#include <boost/beast.hpp>
#include "http.hpp"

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
        class Request {
        public:
            Request(boost::beast::http::request<boost::beast::http::string_body> req);

            HTTP::Method method;
            string body;
            vector<string> path;
            umap<string,string> params;
            string full_path;
            umap<string,string> headers;
        };
    private:
        virtual void take_http(Request &res) = 0;
        std::atomic<bool> running = false;
        boost::asio::ip::tcp::acceptor _acceptor;
        void do_accept();
    };
}

#endif
#endif
#endif
