#include "http_server.hpp"
#include "logger.hpp"
#include <boost/asio/ip/address.hpp>
#include <boost/beast/core/error.hpp>
#include <boost/beast/core/flat_buffer.hpp>
#include <boost/beast/http/impl/read.hpp>
#include <boost/beast/http/string_body_fwd.hpp>
#include <boost/beast/http/verb.hpp>
#include <format>
#include <boost/url.hpp>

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
            cbu::log_warn(std::format("HTTP async_accept error: {}",ec.message()));
            do_accept();
            return;
        }

        cbu::log_verbose("Incoming request");
        boost::beast::flat_buffer _bfr;
        boost::beast::http::request<boost::beast::http::string_body> req;
        boost::beast::http::read(socket,_bfr,req,ec);
        if (ec) {
            cbu::log_warn(std::format("HTTP read error: {}",ec.message()));

            do_accept();
            return;
        }

        Request p = Request(req);
        take_http(p);
        do_accept();
    });
}
void HTTPServer::stop() {
    running = false;
    stopped.emit();
    _acceptor.cancel();
}
HTTPServer::Request::Request(boost::beast::http::request<boost::beast::http::string_body> req) {
    switch (req.method()) {
        case boost::beast::http::verb::get: {
            method = HTTP::Method::GET;
            break;
        } case boost::beast::http::verb::post: {
            method = HTTP::Method::POST;
            break;
        }

        default: {
            method = HTTP::Method::UNKNOWN;
        }
    }

    body = req.body();
    for (const auto& field : req.base()) {
        headers[std::string(field.name_string())] = std::string(field.value());
    }
    full_path = std::string(req.target());
    cbu::log_verbose(std::format("Incoming request at path {}",full_path));
    auto parse = boost::urls::parse_origin_form(req.target());
    if (parse) {
        for (auto segment : parse->segments()) {
            path.push_back(segment);
        }
        if (parse->has_query()) {
            for (auto param : parse->params()) {
                if (!param->has_value) params[param.key] = "";
                else params[param.key] = param.value;
            }
        }

    } else cbu::log_warn("Invalid parse parameters");
}

#endif
#endif
#endif
