#pragma once

#include "get_enabled_modules.hpp"
#include "socket.hpp"
#include <boost/asio/ip/tcp.hpp>
#include <boost/beast.hpp>
#include <boost/beast/http/string_body_fwd.hpp>
#include "http.hpp"
#include "json.hpp"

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
        class Response : public std::enable_shared_from_this<Response> {
        public:
            Response();
            void set_req(boost::beast::http::request<boost::beast::http::string_body> req);

            Response *set_header(string key,string val);
            Response *set_body(string stuff);
            Response *set_json(cbu::json obj);

            Response *status(unsigned code);

            // will delete the object immediately after send is succesful, object should be discarded after calling this
            void send();
            inline boost::asio::ip::tcp::socket &socket() { return _socket; }
            boost::beast::http::response<boost::beast::http::string_body> _res;
        private:
            boost::asio::ip::tcp::socket _socket;
        };

    private:
        virtual void incoming_async(const Request &req,std::shared_ptr<Response> res) = 0;
        std::atomic<bool> running = false;
        boost::asio::ip::tcp::acceptor _acceptor;
        void do_accept();
    };
}

#endif
#endif
#endif
