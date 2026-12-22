#include "http.hpp"
#include "https.hpp"
#include <thread>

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
using namespace cbu::HTTP;

HTTP::RBase::RBase(URI uri) : uri(uri) {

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
HTTP::Request::Request(URI uri) : RBase(uri) {

}
void HTTP::GetRequest::prepare() {
    for (auto [key,value] : headers) {
        _request.set(key.c_str(),value.c_str());
    }
}
void HTTP::PostRequest::prepare() {
    for (auto [key,value] : headers) {
        _request.set(key.c_str(),value.c_str());
    }
}
void HTTP::FileUpload::prepare() {
    for (auto [key,value] : headers) {
        _request.set(key.c_str(),value.c_str());
    }
}
HTTP::GetRequest::GetRequest(URI uri) : Request(uri) {
    _request.version(11); // HTTP/1.1
    _request.method(boost::beast::http::verb::get);
    _request.target(uri.path.c_str());
    _request.set(boost::beast::http::field::host,uri.host.c_str());
    _request.set(boost::beast::http::field::user_agent,APP_HTTP_USERAGENT);
    _request.prepare_payload();
}
HTTP::PostRequest::PostRequest(URI uri,string body) : Request(uri) {
    set_body(body);
    _request.version(11); // HTTP/1.1
    _request.method(boost::beast::http::verb::post);
    _request.target(uri.path.c_str());
    _request.set(boost::beast::http::field::host,uri.host.c_str());
    _request.set(boost::beast::http::field::user_agent,APP_HTTP_USERAGENT);
    _request.body() = body.c_str();
    _request.prepare_payload(); // sets Content-Length
}
HTTP::PutRequest::PutRequest(URI uri,string body) : PostRequest(uri,body) {
    _request.method(boost::beast::http::verb::put);
}
HTTP::FileUpload::FileUpload(URI uri,fpath path) : Request(uri) {
    set_body(body);
    _request.version(11); // HTTP/1.1
    _request.method(boost::beast::http::verb::post);
    _request.target(uri.path.c_str());
    _request.set(boost::beast::http::field::host,uri.host.c_str());
    _request.set(boost::beast::http::field::user_agent,APP_HTTP_USERAGENT);
    _request.set(boost::beast::http::field::content_type, "application/octet-stream");
    boost::beast::error_code ec;
    _request.body().open(path.c_str(),boost::beast::file_mode::scan,ec);
    _request.prepare_payload(); // sets Content-Length
}

HTTP::Response::Response(ResponseStatus stat,U32 code) : RBase({}), status(stat), response_code(code) {

}
HTTP::Response::Response(URI uri,boost::beast::http::message<false,boost::beast::http::basic_string_body<char>> res) : RBase(uri), status(ResponseStatus::OK), response_code(res.result_int()) {
    set_body(res.body());
    for (auto &field : res) {
        set_header(std::string(field.name_string()),std::string(field.value()));
    }
}

HTTPBase::HTTPBase(HTTP::cb callback) : _resolver(boost::asio::make_strand(internet_io.context())), _callback(callback) {

}
HTTPBase::~HTTPBase() {
    std::lock_guard lock(state_lock);
    if (!_res_completed) cbu::log_error(true,"HTTPRequest destroyed before finishing");
}

void HTTPBase::set_autotrigger() {
    _autotrigger = true;
}
void HTTPBase::callback(bool success,Response res) {
    auto rs = [&res,success]() {
        if (!success) cbu::log_network(std::format("HTTP Request failed"));
        else cbu::log_network(std::format("HTTP Request succesful in {}",os_format_time(res.request_time)));
    };
    if (_autotrigger) {
        rs();
        if (_callback) _callback(success,res);

        _res_completed = true;
        delete this;
        return;
    }

    std::lock_guard lock(state_lock);
    _req.reset();
    res.set_request_time(timer.previous_delta());
    _res.reset(new Response(res));
    _res_success = success;
    _res_completed = true;

    rs();
}

void cbu::HTTP::poll_sync(std::unique_ptr<HTTPBase> &handle,F64 delay) {
    while (!handle->is_completed) {
        std::this_thread::sleep_for(std::chrono::duration<F64>(delay));
        handle->poll_async();
    }
    handle.reset();
}
void HTTPBase::poll_async() {
    if (is_completed) return;

    std::lock_guard lock(state_lock);
    if (!_res) return;
    if (!_callback) return;

    is_completed = true;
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
void HTTP::FileUpload::http_write_async(boost::beast::tcp_stream &stream,func<void(bool,Response)> fail,func<void()> next) {
    boost::beast::http::async_write(stream,_request,[this,fail,next](boost::beast::error_code ec,SZ) {
        if (ec) {
            cbu::log_network(std::format("HTTP async_write failed: {}",ec.message()));
            fail(false,Response(ResponseStatus::CONNECTION_CLOSED,0));

            return;
        }

        next();
    });
}


class HTTPAsync : public HTTPBase {
public:
    HTTPAsync(cb callback) : HTTPBase(callback), _stream(_resolver.get_executor()) {

    }

    void run_async() override {
        timer.set_baseline();
        _resolver.async_resolve(std::string(_req->uri.host),std::format("{}",get_port(80,_req->uri.port)),[this](boost::beast::error_code ec,boost::asio::ip::tcp::resolver::results_type res) {
            if (ec) {
                cbu::log_network(std::format("HTTP async_resolve failed: {}",ec.message()));
                callback(false,Response(ResponseStatus::DNS_FAILURE,0));

                return;
            }

            _stream.expires_after(std::chrono::seconds((U64) _req->timeout));
            _stream.async_connect(res,[this](boost::beast::error_code ec,boost::asio::ip::tcp::resolver::results_type::endpoint_type) {
                if (ec) {
                    cbu::log_network(std::format("HTTP async_connect failed: {}",ec.message()));
                    callback(false,Response(ResponseStatus::HOST_UNREACHABLE,0));

                    return;
                }

                _req->prepare();
                _req->http_write_async(_stream,[this](bool res,Response resp) {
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

                        callback(true,{_req->uri,_response});
                    });
                });
            });
        });
    }

    boost::beast::tcp_stream _stream;
};


HTTPBase *HTTPBase::get_schema(Schema sc,cb callback) {
    switch (sc) {
        case HTTP::Schema::HTTP: {
            return new HTTPAsync(callback);
        }
        case HTTP::Schema::HTTPS: {
            return new detail::HTTPSAsync(callback);
        }
    }
}
std::unique_ptr<HTTPBase> cbu::HTTP::send(GetRequest *req,cb callback) {
    cbu::log_network("Sending GET Request");
    HTTPBase *r = HTTPBase::get_schema(req->uri.schema,callback);
    r->_req.reset(req);
    r->run_async();

    std::unique_ptr<HTTPBase> ptr = NULL;
    ptr.reset(r);
    return std::move(ptr);
}
std::unique_ptr<HTTPBase> cbu::HTTP::send(PostRequest *req,cb callback) {
    cbu::log_network("Sending POST Request");
    HTTPBase *r = HTTPBase::get_schema(req->uri.schema,callback);
    r->_req.reset(req);
    r->run_async();

    std::unique_ptr<HTTPBase> ptr = NULL;
    ptr.reset(r);
    return std::move(ptr);
}
std::unique_ptr<HTTPBase> cbu::HTTP::send(PutRequest *req,cb callback) {
    cbu::log_network("Sending PUT Request");
    HTTPBase *r = HTTPBase::get_schema(req->uri.schema,callback);
    r->_req.reset(req);
    r->run_async();

    std::unique_ptr<HTTPBase> ptr = NULL;
    ptr.reset(r);
    return std::move(ptr);
}

#endif
#endif
