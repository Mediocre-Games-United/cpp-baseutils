#pragma once

#include "get_enabled_modules.hpp"
#include "socket.hpp"
#include <boost/asio/ip/tcp.hpp>
#include <boost/beast.hpp>
#include "http.hpp"
#include "json.hpp"
#include "logger.hpp"
#include "internet.hpp"
#include "file.hpp"
#include "base_types.hpp"

#ifdef CBU_INTERNET_ENABLED
#ifdef CBU_HTTP_SERVER_ENABLED
#ifdef CBU_HTTP_ENABLED



namespace cbu {
    class HTTPServer {
    public:
        HTTPServer(U16 port);
        void start_async();
        void stop();

        bool log_incoming = false;
        Socket stopped;
        class RBase {
        public:
            vector<string> path;
            umap<string,string> params;
            string full_path;
            umap<string,string> headers;
        };
        class Request : public RBase {
        public:
            Request(boost::beast::http::request<boost::beast::http::string_body> req);

            HTTP::Method method;
            string body;
        };
        class UploadReq : public RBase {
        public:
            UploadReq();
        };
        class Upload : public RBase {
        public:
            Upload();
            ~Upload();

            fpath upload_data;
        };
        class Response : public std::enable_shared_from_this<Response> {
        public:
            Response(const HTTPServer *sv);
            void set_req(boost::beast::http::request<boost::beast::http::string_body> req);

            bool log_incoming;
            Response *set_header(string key,string val);
            Response *set_body(string stuff);
            Response *set_json(string json);

            Response *status(unsigned code);

            // will delete the object immediately after send is succesful, object should be discarded after calling this
            void send();
            void send_file(fpath f);
            inline boost::asio::ip::tcp::socket &socket() { return _socket; }
            boost::beast::http::response<boost::beast::http::string_body> _res;
            boost::beast::http::response<boost::beast::http::file_body> _fres;
        private:
            string path;
            boost::asio::ip::tcp::socket _socket;
        };

    private:
        virtual bool incoming_upload(const UploadReq &up) { return false; }
        virtual bool upload_complete(const Upload &up) = 0;
        virtual void incoming_async(const Request &req,std::shared_ptr<Response> res) = 0;
        std::atomic<bool> running = false;
        boost::asio::ip::tcp::acceptor _acceptor;
        void do_accept();
        void read_some();
    };


    namespace HTTPRouter {
        class Path {
        public:
            static Path get_static(string p) {
                Path o;
                o.is_variadic = false;
                o.match = p;
                return o;
            }
            static Path get_variadic(string key) {
                Path o;
                o.is_variadic = true;
                o.match = key;
                return o;
            }
            friend bool operator==(const Path& a, const Path& b) {
                if (a.is_variadic or b.is_variadic) {
                    return a.is_variadic == b.is_variadic;
                }
                return a.match == b.match;
            }
            inline std::size_t hash_index() const {
                if (is_variadic) return 0;

                return std::hash<string>{}(match);
            }
            string match = "key";
        private:
            bool is_variadic = false;
        };
    }
}
template<>
struct std::hash<cbu::HTTPRouter::Path> {
    size_t operator()(const cbu::HTTPRouter::Path& s) const noexcept {
        return std::hash<size_t>{}(s.hash_index());
    }
};
namespace cbu::HTTPRouter {
    class Server : public HTTPServer {
    public:
        Server(U16 port);

        using HandlerCB = func<void(const Request &req,std::shared_ptr<Response> res,umap<string,string> var)>;
        using DefaultHandler = func<void(const Request &req,std::shared_ptr<Response> res)>;

        void incoming_async(const Request &req,std::shared_ptr<Response> res) override final;

        void get(vector<Path> p,HandlerCB handler);
        void post(vector<Path> p,HandlerCB handler);

        void default_get(DefaultHandler handler);
        void default_post(DefaultHandler handler);

        void default_fallback(DefaultHandler handler);
    private:
        struct token {
            umap<Path,token> sub;
            string key = "";
            HandlerCB handler = NULL;
        };
        struct roothandler {
            umap<Path,token> routes;
            HandlerCB root_handler = NULL;
        };
        bool find_matching_path(umap<Path,token> &root,umap<string,string> &keys,SZ i,const Request &req,std::shared_ptr<Response> res);
        roothandler get_handlers;
        roothandler post_handlers;

        DefaultHandler default_get_handler = NULL;
        DefaultHandler default_post_handler = NULL;
        DefaultHandler default_handler = NULL;
    };
}


#endif
#endif
#endif
