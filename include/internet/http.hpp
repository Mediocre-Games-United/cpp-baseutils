#pragma once

#include "get_enabled_modules.hpp"
#ifdef CBU_INTERNET_ENABLED
#ifdef CBU_HTTP_ENABLED

#include <boost/beast.hpp>
#include "socket.hpp"
#include "base_string.hpp"
#include "base_types.hpp"

namespace cbu {
    class HTTP {
    public:
        enum class ResponseStatus : U8 {
            OK = 0,
            DNS_FAILURE = 1,
            HOST_UNREACHABLE = 2,
            TIMED_OUT = 3,
            CONNECTION_REFUSED = 4,
            NETWORK_OFFLINE = 5,
            CONNECTION_CLOSED = 6,
            INCOMPLETE_RESPONSE = 7,
            BAD_HTTP = 8,
            TLS_ERROR = 9
        };
        enum class Schema : U8 {
            HTTP = 0,
            HTTPS = 1
        };

    protected:
        class RBase {
        public:
            const string host;
            const string path;
            mutable string body;
            umap<string,string> headers;

            void set_body(string n);
            void set_header(string header,string value);
            void remove_header(string header);
        protected:
            RBase(string host,string path);
        };
    public:
        class Response : public RBase {
        public:
            const ResponseStatus status;
            const U32 response_code;

            Response(ResponseStatus status,U32 code);
            Response(boost::beast::http::response<boost::beast::http::string_body> res);
        };
    protected:
        class Request : public RBase {
        public:
            Request(string host,string path,U16 port);

            const U16 port;

            F64 timeout = 30;
            void set_timeout(F64 n);

            virtual void http_write_async(boost::beast::tcp_stream &stream,func<void(bool,Response)> fail,func<void()> next) = 0;
            virtual void https_write_async(boost::asio::ssl::stream<boost::beast::tcp_stream> &stream,func<void(bool,Response)> fail,func<void()> next) = 0;
        };
    public:
        class GetRequest : public Request {
        public:
            GetRequest(string host,string path,U16 port = 0);

            boost::beast::http::request<boost::beast::http::empty_body> _request;
            void http_write_async(boost::beast::tcp_stream &stream,func<void(bool,Response)> fail,func<void()> next) override;
            void https_write_async(boost::asio::ssl::stream<boost::beast::tcp_stream> &stream,func<void(bool,Response)> fail,func<void()> next) override;
        };
        class PostRequest : public Request {
        public:
            PostRequest(string host,string path,string body,U16 port = 0);

            boost::beast::http::request<boost::beast::http::string_body> _request;
            void http_write_async(boost::beast::tcp_stream &stream,func<void(bool,Response)> fail,func<void()> next) override;
            void https_write_async(boost::asio::ssl::stream<boost::beast::tcp_stream> &stream,func<void(bool,Response)> fail,func<void()> next) override;
        };

        using cb = func<void(bool,Response)>;
        static void get(Schema sc,GetRequest *req,cb callback);
        static void post(Schema sc,PostRequest *req,string body,cb callback);
    protected:
        static HTTP *get_schema(Schema sc,cb callback);

        HTTP(cb);
        ~HTTP();
        cb _callback;
        void callback(bool,Response);

        virtual void run_async() = 0;
        boost::asio::ip::tcp::resolver _resolver;
        boost::beast::flat_buffer _buffer;
        std::unique_ptr<Request> _req;
        boost::beast::http::response<boost::beast::http::string_body> _response;
    };
}

#endif
#endif
