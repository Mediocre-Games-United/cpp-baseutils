#pragma once

#include "file.hpp"
#include "get_enabled_modules.hpp"
#ifdef CBU_INTERNET_ENABLED
#ifdef CBU_WS_ENABLED

#include "time.hpp"
#include <boost/beast.hpp>
#include "socket.hpp"
#include "base_string.hpp"
#include "base_types.hpp"
#include "uri.hpp"
#include <boost/asio/ssl/stream.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/websocket.hpp>
#include <boost/beast/core/tcp_stream.hpp>
#include <boost/beast/websocket/stream.hpp>
#include <semaphore>

namespace cbu {
    namespace WS {
        class Request {

        };
        class Response {
        public:
            Response(std::string msg);

            std::string msg_str;
            BYTEARRAY msg_bytes;
        };
        using ccb = func<void(bool)>;
        using cb = func<void(Response)>;
    }

    class WSBase {
    public:
        virtual ~WSBase();

        static WSBase *get_schema(HTTP::Schema sc,WS::ccb connect_callback,WS::cb callback);
        virtual void connect_async() = 0;
        virtual void close_async() = 0;

        inline void set_uri(const HTTP::URI &uri) { this->uri = uri; }

        void wait_async();
    protected:
        WSBase(WS::ccb,WS::cb);
        WS::cb _callback = NULL;
        WS::ccb _connect_callback = NULL;
        void callback(WS::Response);
        void connect(bool);

        Timer timer{main_clock};

        boost::asio::ip::tcp::resolver _resolver;
        boost::beast::flat_buffer _buffer;
        std::counting_semaphore<> _async_completed;
        std::mutex state_lock;
        SZ _async_count = 0;

        void start_async();
        void end_async();

        HTTP::URI uri;
        bool is_connected = false;
    };

    namespace WS {
        std::unique_ptr<WSBase> connect(const HTTP::URI &uri,WS::ccb connect_callback,WS::cb callback);
        void disconnect(std::unique_ptr<WSBase> handle);
    }
}


namespace cbu::detail {
    class WSSAsync : public cbu::WSBase {
    public:
        WSSAsync(WS::ccb connect_callback,WS::cb callback);

        void connect_async() override;
        void close_async() override;
        boost::beast::websocket::stream<boost::asio::ssl::stream<boost::beast::tcp_stream>> _stream;
    private:
        void on_read();
    };
}

#endif
#endif
