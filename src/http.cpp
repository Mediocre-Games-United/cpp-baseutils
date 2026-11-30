#include "http.hpp"
#include "internet.hpp"
#include <boost/beast/core/error.hpp>
#include <boost/beast/core/tcp_stream.hpp>
#include <boost/beast/http/impl/write.hpp>

#ifdef CBU_INTERNET_ENABLED
#ifdef CBU_HTTP_ENABLED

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

}
HTTP::PostRequest::PostRequest(string host,string path,string body,U16 port) : Request(host,path,port) {
    set_body(body);
}

HTTP::HTTP(cb callback) : _resolver(boost::asio::make_strand(internet_io.context())) {

}

void HTTP::callback(bool success,Response res) {
    _req.reset();
    _callback(success,res);
}
inline U16 get_port(U16 og,U16 ov) {
    if (ov == 0) return og;

    return ov;
}

void HTTP::GetRequest::http_write_async(boost::beast::tcp_stream &stream,func<void(bool,Response)> fail,func<void()> next) {
    boost::beast::http::async_write(stream,_request,[this,fail,next](boost::beast::error_code ec,SZ) {
        if (ec) {
            fail(false,Response(ResponseStatus::CONNECTION_CLOSED,0));

            return;
        }

        next();
    });
}
void HTTP::GetRequest::https_write_async(boost::asio::ssl::stream<boost::beast::tcp_stream> &stream,func<void(bool,Response)> fail,func<void()> next) {

}

class HTTPAsync : public HTTP {
public:
    HTTPAsync(cb callback) : HTTP(callback), _stream(_resolver.get_executor()) {

    }

    void run_async() override {
        _resolver.async_resolve(std::string(_req.get()->host),std::format("{}",get_port(80,_req.get()->port)),[this](boost::beast::error_code ec,boost::asio::ip::tcp::resolver::results_type res) {
            if (ec) {
                callback(false,Response(ResponseStatus::DNS_FAILURE,0));

                return;
            }

            _stream.expires_after(std::chrono::seconds((U64) _req.get()->timeout));
            _stream.async_connect(res,[this](boost::beast::error_code ec,boost::asio::ip::tcp::resolver::results_type::endpoint_type) {
                if (ec) {
                    callback(false,Response(ResponseStatus::HOST_UNREACHABLE,0));

                    return;
                }

                _req.get()->http_write_async(_stream,[this](bool res,Response resp) {
                    callback(res,resp);
                },[this]() {
                    boost::beast::http::async_read(_stream,_buffer,_response,[this](boost::beast::error_code ec,SZ) {
                        if (ec) {
                            callback(false,Response(ResponseStatus::INCOMPLETE_RESPONSE,0));

                            return;
                        }

                        callback(true,_response);

                        boost::beast::error_code ignored;
                        boost::system::error_code sys = _stream.socket().shutdown(boost::asio::ip::tcp::socket::shutdown_both,ignored);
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
void HTTP::get(Schema sc,GetRequest *req,cb callback) {
    HTTP *r = get_schema(sc,callback);
    r->_req.reset(req);

    r->run_async();
}
void HTTP::post(Schema sc,PostRequest *req,string body,cb callback) {
    HTTP *r = get_schema(sc,callback);
    r->_req.reset(req);

    r->run_async();
}

#endif
#endif
