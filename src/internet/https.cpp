#include "https.hpp"
#include "http.hpp"

#ifdef CBU_INTERNET_ENABLED
#ifdef CBU_HTTP_ENABLED

#include "internet.hpp"
#include "logger.hpp"
#include <boost/asio/ssl/host_name_verification.hpp>
#include <boost/asio/ssl/verify_mode.hpp>
#include <boost/beast/core/error.hpp>
#include <boost/beast/core/tcp_stream.hpp>
#include <boost/beast/http/impl/write.hpp>
#include <boost/beast.hpp>
#include <format>
#include "os.hpp"
#include <openssl/tls1.h>
#include "find_config.hpp"


using namespace cbu;
using namespace cbu::detail;
using namespace cbu::HTTP;

void HTTP::GetRequest::https_write_async(boost::asio::ssl::stream<boost::beast::tcp_stream> &stream,func<void(bool,Response)> fail,func<void()> next) {
    boost::beast::http::async_write(stream,_request,[this,fail,next](boost::beast::error_code ec,SZ) {
        if (ec) {
            cbu::log_network(std::format("HTTP async_write failed: {}",ec.message()));
            fail(false,Response(ResponseStatus::CONNECTION_CLOSED,0));

            return;
        }

        next();
    });
}
void HTTP::PostRequest::https_write_async(boost::asio::ssl::stream<boost::beast::tcp_stream> &stream,func<void(bool,Response)> fail,func<void()> next) {
    boost::beast::http::async_write(stream,_request,[this,fail,next](boost::beast::error_code ec,SZ) {
        if (ec) {
            cbu::log_network(std::format("HTTP async_write failed: {}",ec.message()));
            fail(false,Response(ResponseStatus::CONNECTION_CLOSED,0));

            return;
        }

        next();
    });
}
void HTTP::FileUpload::https_write_async(boost::asio::ssl::stream<boost::beast::tcp_stream> &stream,func<void(bool,Response)> fail,func<void()> next) {
    boost::beast::http::async_write(stream,_request,[this,fail,next](boost::beast::error_code ec,SZ) {
        if (ec) {
            cbu::log_network(std::format("HTTP async_write failed: {}",ec.message()));
            fail(false,Response(ResponseStatus::CONNECTION_CLOSED,0));

            return;
        }

        next();
    });
}

HTTPSAsync::HTTPSAsync(HTTP::cb callback) : HTTPBase(callback), _stream(boost::asio::make_strand(internet_io.context()),internet_io.ssl()) {

}
inline U16 get_port(U16 og,U16 ov) {
    if (ov == 0) return og;

    return ov;
}
void HTTPSAsync::run_async() {
    timer.set_baseline();
    std::string host = std::string(_req->uri.host);

    _stream.set_verify_mode(boost::asio::ssl::verify_peer);
    _stream.set_verify_callback(
        [](bool preverified, boost::asio::ssl::verify_context& ctx)
        {
            auto* store = ctx.native_handle();
            int error = X509_STORE_CTX_get_error(store);
            cbu::log_network(std::format("Certificate check: {} (preverified={})",X509_verify_cert_error_string(error),preverified));
            return preverified; // keep verification enforced
        });

    if (!SSL_set_tlsext_host_name(_stream.native_handle(),host.c_str())) {
        callback(false,Response(ResponseStatus::TLS_ERROR,0));
        return;
    }

    _resolver.async_resolve(host,std::format("{}",get_port(443,_req->uri.port)),[this](boost::beast::error_code ec,boost::asio::ip::tcp::resolver::results_type res) {
        if (ec) {
            cbu::log_network(std::format("HTTPS async_resolve failed: {}",ec.message()));
            callback(false,Response(ResponseStatus::DNS_FAILURE,0));
            return;
        }

        boost::beast::get_lowest_layer(_stream).expires_after(
            std::chrono::seconds(
                static_cast<U64>(_req.get()->timeout)));

        boost::beast::get_lowest_layer(_stream).async_connect(
            res,
            [this](boost::beast::error_code ec,
                   boost::asio::ip::tcp::resolver::results_type::endpoint_type) {
                if (ec) {
                    cbu::log_network(std::format("HTTPS async_connect failed: {}",ec.message()));
                    callback(false,
                             Response(ResponseStatus::HOST_UNREACHABLE, 0));
                    return;
                }

                _stream.async_handshake(
                    boost::asio::ssl::stream_base::client,
                    [this](boost::beast::error_code ec) {
                        if (ec) {
                            cbu::log_network(std::format("HTTPS async_handshake failed: {}",ec.message()));
                            ERR_print_errors_fp(stderr);

                            callback(false,
                                     Response(ResponseStatus::HOST_UNREACHABLE, 0));
                            return;
                        }

                        _req->prepare();
                        _req->https_write_async(
                            _stream,
                            [this](bool ok, Response resp) {
                                callback(ok, resp);
                            },
                            [this]() {
                                boost::beast::http::async_read(
                                    _stream, _buffer, _response,
                                    [this](boost::beast::error_code ec, SZ) {
                                        if (ec) {
                                            cbu::log_network(std::format("HTTPS async_read failed: {}",ec.message()));
                                            callback(
                                                false,
                                                Response(ResponseStatus::INCOMPLETE_RESPONSE, 0));
                                            return;
                                        }

                                        callback(true, {
                                            _req.get()->uri,
                                                 _response
                                        });
                                    });
                            });
                    });
                   });
    });
}

#endif
#endif
