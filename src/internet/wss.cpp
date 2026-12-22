#include "logger.hpp"
#include "websocket.hpp"
#include "internet.hpp"
#include <boost/beast/core/error.hpp>
#include <boost/beast/websocket/stream_base.hpp>
#include <boost/beast/websocket/ssl.hpp>

#ifdef CBU_INTERNET_ENABLED
#ifdef CBU_WS_ENABLED

using namespace cbu;
using namespace cbu::detail;
using namespace cbu::WS;

WSSAsync::WSSAsync(WS::ccb connect_callback,WS::cb callback) : WSBase(connect_callback,callback), _stream(boost::asio::make_strand(internet_io.context()),internet_io.ssl()) {

}
inline U16 get_port(U16 og,U16 ov) {
    if (ov == 0) return og;

    return ov;
}
void WSSAsync::connect_async() {
    timer.set_baseline();
    std::string host = std::string(uri.host);

    _stream.next_layer().set_verify_mode(boost::asio::ssl::verify_peer);
    _stream.next_layer().set_verify_callback(
        [](bool preverified, boost::asio::ssl::verify_context& ctx)
        {
            auto* store = ctx.native_handle();
            int error = X509_STORE_CTX_get_error(store);
            cbu::log_network(std::format("Certificate check: {} (preverified={})",X509_verify_cert_error_string(error),preverified));
            return preverified; // keep verification enforced
        });

    if (!SSL_set_tlsext_host_name(_stream.next_layer().native_handle(),host.c_str())) {
        connect(false);
        return;
    }

    std::string p = std::format("{}",get_port(443,uri.port));
    _resolver.async_resolve(host,p,[this,p](boost::beast::error_code ec,boost::asio::ip::tcp::resolver::results_type res) {
        if (ec) {
            cbu::log_network(std::format("WSS async_resolve failed: {}",ec.message()));
            connect(false);
            return;
        }

        boost::beast::get_lowest_layer(_stream).expires_after(
            std::chrono::seconds(
                static_cast<U64>(30)));

        boost::beast::get_lowest_layer(_stream).async_connect(res,[this,p](boost::beast::error_code ec,boost::asio::ip::tcp::resolver::results_type::endpoint_type) {
            if (ec) {
                cbu::log_network(std::format("WSS async_connect failed: {}",ec.message()));
                connect(false);
                return;
            }

            _stream.next_layer().async_handshake(boost::asio::ssl::stream_base::client,[this,p](boost::beast::error_code ec) {
                if (ec) {
                    cbu::log_network(std::format("WSS async_handshake failed: {}",ec.message()));
                    ERR_print_errors_fp(stderr);

                    connect(false);
                    return;
                }

                _stream.set_option(boost::beast::websocket::stream_base::timeout::suggested(boost::beast::role_type::client));
                _stream.async_handshake(std::string(uri.host + ":" + p),std::string(uri.path),[this](boost::beast::error_code ec) {
                    if (ec) {
                        cbu::log_network(std::format("WSS async_handshake failed: {}",ec.message()));

                        connect(false);
                        return;
                    }

                    boost::beast::get_lowest_layer(_stream).expires_never();
                    connect(true);
                    on_read();
                });
            });
        });
    });
}
void WSSAsync::on_read() {
    start_async();
    _stream.async_read(_buffer,[this](boost::beast::error_code ec,SZ) {
        if (ec == boost::beast::websocket::error::closed) {
            cbu::log_network(std::format("WSS async_read closed with code {} - {}",_stream.reason().code,_stream.reason().reason.c_str()));

            end_async();
            disconnect();
            return;
        }
        if (ec) {
            cbu::log_network(std::format("WSS async_read failed: {}",ec.message()));

            end_async();
            disconnect();
            return;
        }
        std::string message = boost::beast::buffers_to_string(_buffer.data());

        _buffer.consume(_buffer.size());
        on_read();

        callback(WS::Response(message));
        end_async();
    });
}
void WSSAsync::close_async() {
    if (!is_connected) return;
    start_async();
    _stream.async_close(boost::beast::websocket::close_code::normal,[this](boost::beast::error_code ec) {
        if (ec) {
            cbu::log_network(std::format("WSS async_close failed: {}",ec.message()));

        }
        end_async();
    });
}
void WSSAsync::do_write(const std::string &msg) {
    start_async();
    _stream.async_write(boost::asio::buffer(msg),[this](boost::beast::error_code ec,SZ) {
        if (ec) {
            cbu::log_network(std::format("WSS async_write failed: {}",ec.message()));

            end_async();
            disconnect();
            return;
        }

        cbu::log_debug("Write succesful");
        end_async();
        on_write();
    });
}

#endif
#endif
