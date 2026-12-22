#include "websocket.hpp"
#include "internet.hpp"
#include "logger.hpp"
#include <format>

#ifdef CBU_INTERNET_ENABLED
#ifdef CBU_WS_ENABLED

using namespace cbu;
using namespace cbu::WS;

cbu::WSBase::WSBase(ccb connect_callback,cb callback) : _resolver(internet_io.context()) {
    _callback = callback;
    _connect_callback = connect_callback;
}
void cbu::WSBase::start_async() {
    std::lock_guard lock(state_lock);

    _async_count ++;
}
void cbu::WSBase::end_async() {
    std::lock_guard lock(state_lock);

    _async_count --;
    if (_async_count or !_async_waiting) return;

    _async_completed.release();
}
void cbu::WSBase::wait_async() {
    {
        std::lock_guard lock(state_lock);
        if (!_async_count) return;
        _async_waiting = true;
    }

    _async_completed.acquire();
}
void cbu::WSBase::callback(WS::Response res) {
    if (_callback) _callback(res);
}
void cbu::WSBase::connect(bool status) {
    is_connected = status;

    if (_connect_callback) _connect_callback(status,false);
}
void cbu::WSBase::disconnect() {
    is_connected = false;
    if (_connect_callback) _connect_callback(false,true);
}
void WSBase::send_async(const std::string &msg) {
    std::lock_guard lock(_write_lock);
    if (_is_writing) {
        _write_queue.push(msg);
        return;
    }

    _is_writing = true;
    cbu::log_debug(std::format("WS sending msg '{}'",msg));
    do_write(msg);
}
void WSBase::on_write() {
    std::lock_guard lock(_write_lock);
    if (_write_queue.empty()) {
        _is_writing = false;
        return;
    }

    const auto &ref = _write_queue.front();
    cbu::log_debug(std::format("WS sending msg '{}'",ref));
    do_write(ref);
    _write_queue.pop();
}

cbu::WS::Response::Response(std::string msg) {
    msg_str = msg;
    msg_bytes = {msg.begin(),msg.end()};
}

class WSAsync : public cbu::WSBase {
public:
    WSAsync(WS::ccb connect_callback,WS::cb callback) : WSBase(connect_callback,callback), _stream(internet_io.context()) {

    }

    void connect_async() override {

    }
    void close_async() override {

    }
    void do_write(const std::string &msg) override {

    }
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
    handle->wait_async();
}

#endif
#endif
