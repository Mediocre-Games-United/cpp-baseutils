#include "http_server.hpp"
#include "logger.hpp"
#include <boost/asio/ip/address.hpp>
#include <boost/beast/core/error.hpp>

#ifdef CBU_INTERNET_ENABLED
#ifdef CBU_HTTP_SERVER_ENABLED
#ifdef CBU_HTTP_ENABLED

#include "internet.hpp"

using namespace cbu;

HTTPServer::HTTPServer(U16 port) : _acceptor(internet_io.context(),{boost::asio::ip::make_address("127.0.0.1"),port}) {

}

void HTTPServer::start_async() {
    running = true;
    do_accept();
}
void HTTPServer::do_accept() {
    if (!running) return;
    _acceptor.async_accept([this](boost::beast::error_code ec,boost::asio::ip::tcp::socket socket) {
        if (ec) {
            cbu::log_warn(ec.message());
            do_accept();
            return;
        }

        cbu::log_verbose("Incoming request");
        do_accept();
    });
}
void HTTPServer::stop() {
    running = false;
    stopped.emit();
    _acceptor.cancel();
}

#endif
#endif
#endif
