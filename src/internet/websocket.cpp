#include "websocket.hpp"

#ifdef CBU_INTERNET_ENABLED
#ifdef CBU_WS_ENABLED

using namespace cbu;
using namespace cbu::WS;


class WSAsync : public cbu::WSBase {
public:
    WSAsync(WS::ccb connect_callback,WS::cb callback);

    void connect_async() override;
    void close_async() override;
    boost::beast::websocket::stream<boost::beast::tcp_stream> _stream;
};
WSBase *WSBase::get_schema(HTTP::Schema sc,ccb connect_callback,cb callback) {
    switch (sc) {
        case HTTP::Schema::HTTP: {
            return new WSAsync(connect_callback,callback);
        }
        case HTTP::Schema::HTTPS: {
            return new detail::WSSAsync(connect_callback,callback);
        }
    }
}
std::unique_ptr<cbu::WSBase> cbu::WS::connect(const HTTP::URI &uri,ccb connect_callback,cb callback) {
    cbu::log_network("Connecting websocket");
    WSBase *r = WSBase::get_schema(uri.schema,connect_callback,callback);
    r->set_uri(uri);

    r->connect_async();

    std::unique_ptr<WSBase> ptr = NULL;
    ptr.reset(r);
    return std::move(ptr);
}
void cbu::WS::disconnect(std::unique_ptr<cbu::WSBase> handle) {
    handle->close_async();
}

#endif
#endif
