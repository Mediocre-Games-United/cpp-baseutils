#include "http.hpp"
#include <iostream>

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

HTTP::RBase::RBase(string host,string path) : host(host), path(path) {

}

void HTTP::RBase::set_body(string n) {
    body = n;
}
void HTTP::RBase::set_header(string header,string value) {
    headers[header] = value;
}
void HTTP::RBase::remove_header(string header) {
    if (!headers.contains(header)) return;
    headers.erase(header);
}
void HTTP::Request::set_timeout(F64 n) {
    timeout = n;
}
HTTP::Request::Request(string host,string path,U16 port) : RBase(host,path), port(port) {

}
HTTP::GetRequest::GetRequest(string host,string path,U16 port) : Request(host,path,port) {
    _request.version(11); // HTTP/1.1
    _request.method(boost::beast::http::verb::get);
    _request.target(path.c_str());
    _request.set(boost::beast::http::field::host,host.c_str());
    _request.set(boost::beast::http::field::user_agent,APP_HTTP_USERAGENT);
    _request.prepare_payload();
}
HTTP::PostRequest::PostRequest(string host,string path,string body,U16 port) : Request(host,path,port) {
    set_body(body);
    _request.version(11); // HTTP/1.1
    _request.method(boost::beast::http::verb::post);
    _request.target(path.c_str());
    _request.set(boost::beast::http::field::host,host.c_str());
    _request.set(boost::beast::http::field::user_agent,APP_HTTP_USERAGENT);
    _request.body() = body.c_str();
    _request.prepare_payload(); // sets Content-Length
}

HTTP::Response::Response(ResponseStatus stat,U32 code) : RBase("",""), status(stat), response_code(code) {

}
HTTP::Response::Response(string host,string path,boost::beast::http::message<false,boost::beast::http::basic_string_body<char>> res) : RBase(host,path), status(ResponseStatus::OK), response_code(res.result_int()) {
    set_body(res.body());
    for (auto &field : res) {
        set_header(std::string(field.name_string()),std::string(field.value()));
    }
}

HTTP::HTTP(cb callback) : _resolver(boost::asio::make_strand(internet_io.context())), _callback(callback) {

}
HTTP::~HTTP() {
    std::lock_guard lock(state_lock);
    if (!_res) cbu::log_error(true,"HTTPRequest destroyed before finishing");
}

void HTTP::callback(bool success,Response res) {
    std::lock_guard lock(state_lock);
    _req.reset();
    res.set_request_time(timer.previous_delta());
    _res.reset(new Response(res));
    _res_success = success;

    if (!success) cbu::log_network(std::format("HTTP Request failed"));
    else cbu::log_network(std::format("HTTP Request succesful in {}",os_format_time(res.request_time)));
}
void HTTP::poll() {
    std::lock_guard lock(state_lock);
    if (!_res) return;
    if (!_callback) return;

    _callback(_res_success,*_res);
}

inline U16 get_port(U16 og,U16 ov) {
    if (ov == 0) return og;

    return ov;
}

void HTTP::GetRequest::http_write_async(boost::beast::tcp_stream &stream,func<void(bool,Response)> fail,func<void()> next) {
    boost::beast::http::async_write(stream,_request,[this,fail,next](boost::beast::error_code ec,SZ) {
        if (ec) {
            cbu::log_network(std::format("HTTP async_write failed: {}",ec.message()));
            fail(false,Response(ResponseStatus::CONNECTION_CLOSED,0));

            return;
        }

        next();
    });
}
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

void HTTP::PostRequest::http_write_async(boost::beast::tcp_stream &stream,func<void(bool,Response)> fail,func<void()> next) {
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


class HTTPAsync : public HTTP {
public:
    HTTPAsync(cb callback) : HTTP(callback), _stream(_resolver.get_executor()) {

    }

    void run_async() override {
        timer.set_baseline();
        _resolver.async_resolve(std::string(_req.get()->host),std::format("{}",get_port(80,_req.get()->port)),[this](boost::beast::error_code ec,boost::asio::ip::tcp::resolver::results_type res) {
            if (ec) {
                cbu::log_network(std::format("HTTP async_resolve failed: {}",ec.message()));
                callback(false,Response(ResponseStatus::DNS_FAILURE,0));

                return;
            }

            _stream.expires_after(std::chrono::seconds((U64) _req.get()->timeout));
            _stream.async_connect(res,[this](boost::beast::error_code ec,boost::asio::ip::tcp::resolver::results_type::endpoint_type) {
                if (ec) {
                    cbu::log_network(std::format("HTTP async_connect failed: {}",ec.message()));
                    callback(false,Response(ResponseStatus::HOST_UNREACHABLE,0));

                    return;
                }

                _req.get()->http_write_async(_stream,[this](bool res,Response resp) {
                    callback(res,resp);
                },[this]() {
                    boost::beast::http::async_read(_stream,_buffer,_response,[this](boost::beast::error_code ec,SZ) {
                        if (ec) {
                            cbu::log_network(std::format("HTTP async_read failed: {}",ec.message()));
                            callback(false,Response(ResponseStatus::INCOMPLETE_RESPONSE,0));

                            return;
                        }

                        boost::beast::error_code ignored;
                        boost::system::error_code sys = _stream.socket().shutdown(boost::asio::ip::tcp::socket::shutdown_both,ignored);

                        callback(true,{_req.get()->host,_req.get()->path,_response});
                    });
                });
            });
        });
    }

    boost::beast::tcp_stream _stream;
};
class HTTPSAsync : public HTTP {
public:
    HTTPSAsync(cb callback) : HTTP(callback), _stream(boost::asio::make_strand(internet_io.context()),internet_io.ssl()) {

    }

    void run_async() override {
        timer.set_baseline();
        std::string host = std::string(_req->host);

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

        _resolver.async_resolve(host,std::format("{}",get_port(443,_req->port)),[this](boost::beast::error_code ec,boost::asio::ip::tcp::resolver::results_type res) {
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

                            _req.get()->https_write_async(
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
                                                _req.get()->host,
                                                     _req.get()->path,
                                                     _response
                                            });
                                        });
                                });
                        });
                       });
        });
    }

    boost::asio::ssl::stream<boost::beast::tcp_stream> _stream;
};

HTTP *HTTP::get_schema(Schema sc,cb callback) {
    switch (sc) {
        case HTTP::Schema::HTTP: {
            return new HTTPAsync(callback);
        }
        case HTTP::Schema::HTTPS: {
            return new HTTPSAsync(callback);
        }
    }
}
std::unique_ptr<HTTP> HTTP::get(Schema sc,GetRequest *req,cb callback) {
    cbu::log_network("Sending GET Request");
    HTTP *r = get_schema(sc,callback);
    r->_req.reset(req);
    r->run_async();

    std::unique_ptr<HTTP> ptr = NULL;
    ptr.reset(r);
    return std::move(ptr);
}
std::unique_ptr<HTTP> HTTP::post(Schema sc,PostRequest *req,string body,cb callback) {
    cbu::log_network("Sending POST Request");
    HTTP *r = get_schema(sc,callback);
    r->_req.reset(req);
    r->run_async();

    std::unique_ptr<HTTP> ptr = NULL;
    ptr.reset(r);
    return std::move(ptr);
}

#endif
#endif
