#pragma once

#include "file.hpp"
#include "get_enabled_modules.hpp"
#include "json.hpp"
#ifdef CBU_INTERNET_ENABLED
#ifdef CBU_HTTP_ENABLED

#include "time.hpp"
#include <boost/beast.hpp>
#include "socket.hpp"
#include "base_string.hpp"
#include "base_types.hpp"
#include "uri.hpp"

namespace cbu {
    namespace HTTP {
        class RBase {
        public:
            const URI uri;
            mutable string body;
            umap<string,string> headers;

            void set_body(string n);
            void set_header(string header,string value);
            void remove_header(string header);
        protected:
            RBase(URI uri);
        };
        class Response : public RBase {
        public:
            const HTTP::ResponseStatus status;
            const U32 response_code;
            mutable F64 request_time = 0;
            void set_request_time(F64 t) { request_time = t; }

            Response(HTTP::ResponseStatus status,U32 code);
            Response(URI uri,boost::beast::http::response<boost::beast::http::string_body> res);
        };
        class Request : public RBase {
        public:
            Request(URI uri);
            virtual ~Request() = default;

            F64 timeout = 30;
            void set_timeout(F64 n);

            virtual void prepare() = 0;
            virtual void http_write_async(boost::beast::tcp_stream &stream,func<void(bool,Response)> fail,func<void()> next) = 0;
            virtual void https_write_async(boost::asio::ssl::stream<boost::beast::tcp_stream> &stream,func<void(bool,Response)> fail,func<void()> next) = 0;
        };

        class GetRequest : public Request {
        public:
            GetRequest(URI uri);

            boost::beast::http::request<boost::beast::http::empty_body> _request;
            void prepare() override;
            void http_write_async(boost::beast::tcp_stream &stream,func<void(bool,Response)> fail,func<void()> next) override;
            void https_write_async(boost::asio::ssl::stream<boost::beast::tcp_stream> &stream,func<void(bool,Response)> fail,func<void()> next) override;
        };
        class PostRequest : public Request {
        public:
            PostRequest(URI uri,string body);
            inline PostRequest(URI uri,cbu::json body) : PostRequest(uri,body.to_string()) {
                set_header("Content-Type","application/json");
            }

            boost::beast::http::request<boost::beast::http::string_body> _request;
            void prepare() override;
            void http_write_async(boost::beast::tcp_stream &stream,func<void(bool,Response)> fail,func<void()> next) override;
            void https_write_async(boost::asio::ssl::stream<boost::beast::tcp_stream> &stream,func<void(bool,Response)> fail,func<void()> next) override;
        };
        class PutRequest : public PostRequest {
        public:
            PutRequest(URI uri,string body);
            inline PutRequest(URI uri,cbu::json body) : PutRequest(uri,body.to_string()) {
                set_header("Content-Type","application/json");
            }
        };
        class FileUpload : public Request {
            FileUpload(URI uri,fpath path);

            boost::beast::http::request<boost::beast::http::file_body> _request;
            void prepare() override;
            void http_write_async(boost::beast::tcp_stream &stream,func<void(bool,Response)> fail,func<void()> next) override;
            void https_write_async(boost::asio::ssl::stream<boost::beast::tcp_stream> &stream,func<void(bool,Response)> fail,func<void()> next) override;
        };

        using cb = func<void(bool,Response)>;

    }
    class HTTPBase {
    public:
        void poll_async();
        virtual ~HTTPBase();
        bool is_completed = false;

        std::unique_ptr<HTTP::Request> _req = NULL;
        static HTTPBase *get_schema(HTTP::Schema sc,HTTP::cb callback);
        virtual void run_async() = 0;

        void set_autotrigger();
    protected:
        HTTPBase(HTTP::cb);
        HTTP::cb _callback = NULL;
        void callback(bool,HTTP::Response);

        Timer timer{main_clock};

        bool _autotrigger = false;
        boost::asio::ip::tcp::resolver _resolver;
        boost::beast::flat_buffer _buffer;

        std::mutex state_lock;
        bool _res_success;
        bool _res_completed = false;
        std::unique_ptr<HTTP::Response> _res = NULL;
        boost::beast::http::response<boost::beast::http::string_body> _response;
    };
    namespace HTTP {
        std::unique_ptr<HTTPBase> send(HTTP::GetRequest *req,cb callback);
        std::unique_ptr<HTTPBase> send(HTTP::PostRequest *req,cb callback);
        std::unique_ptr<HTTPBase> send(HTTP::PutRequest *req,cb callback);
        std::unique_ptr<HTTPBase> upload(HTTP::FileUpload *req,cb callback);
        void poll_sync(std::unique_ptr<HTTPBase> &handle,F64 delay = 0.001);
    }
}

#endif
#endif
