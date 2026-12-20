#include "http_server.hpp"
#include "logger.hpp"
#include <boost/beast/core/error.hpp>
#include <format>
#include <netdb.h>

#ifdef CBU_INTERNET_ENABLED
#ifdef CBU_HTTP_SERVER_ENABLED
#ifdef CBU_HTTP_ENABLED


using namespace cbu;

namespace {

    int hex_value(char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    }

    bool decode_component(std::string_view input, bool plus_as_space,
                          std::string& output) {
        output.clear();

        for (std::size_t i = 0; i < input.size(); ++i) {
            char c = input[i];

            if (c == '%' && i + 2 < input.size()) {
                int hi = hex_value(input[i + 1]);
                int lo = hex_value(input[i + 2]);
                if (hi < 0 || lo < 0)
                    return false;

                output.push_back(static_cast<char>((hi << 4) | lo));
                i += 2;
            } else if (c == '%') {
                return false;
            } else if (c == '+' && plus_as_space) {
                output.push_back(' ');
            } else {
                output.push_back(c);
            }
        }

        return true;
                          }

} // namespace


HTTPServer::HTTPServer(U16 port) : _acceptor(internet_io.context(),{boost::asio::ip::make_address("127.0.0.1"),port}) {

}

void HTTPServer::start_async() {
    running = true;
    do_accept();
}
void HTTPServer::do_accept() {
    if (!running) return;

    auto res = std::make_shared<Response>(this);

    _acceptor.async_accept(res->socket(),
                           [this, res](boost::beast::error_code ec) {
                               if (ec) {
                                   cbu::log_warn(
                                       std::format("HTTP async_accept error: {}", ec.message()));
                                   do_accept();
                                   return;
                               }

                               cbu::log_verbose("Incoming request");

                               // These must remain alive until async_read completes.
                               auto buffer = std::make_shared<boost::beast::flat_buffer>();
                               auto req = std::make_shared<
                               boost::beast::http::request<
                               boost::beast::http::string_body>>();

                               boost::beast::http::async_read(
                                   res->socket(), *buffer, *req,
                                                              [this, res, buffer, req](boost::beast::error_code read_ec,
                                                                                       std::size_t) {
                                                                  if (read_ec) {
                                                                      cbu::log_warn(
                                                                          std::format("HTTP read error: {}", read_ec.message()));

                                                                      boost::system::error_code ignored;
                                                                      res->socket().close(ignored);
                                                                      return;
                                                                  }

                                                                  if (log_incoming) cbu::log_network(std::format("Incoming HTTP request from {}@'{}'",res->socket().remote_endpoint().address().to_string(),req->target()));
                                                                  res->set_req(*req);

                                                                  Request parsed_request(*req);

                                                                  // Start accepting another connection without blocking
                                                                  // this I/O thread on a synchronous read.
                                                                  do_accept();

                                                                  incoming_async(parsed_request, res);
                                                                                       });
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
    full_path = std::string(req.target());
    cbu::log_verbose(std::format("Incoming request at path {}",full_path));
    for (const auto& field : req.base()) {
        cbu::log_verbose(std::format("Request found header {} with value {}",field.name_string(),field.value()));
        headers[std::string(field.name_string())] = std::string(field.value());
    }
    const auto target_view = req.target();
    const std::string_view target(target_view.data(), target_view.size());

    const auto query_pos = target.find('?');
    const std::string_view raw_path = target.substr(0, query_pos);

    // Split the path before decoding, so an encoded slash (%2F) stays
    // inside its segment rather than becoming a separator.
    std::size_t start = raw_path.starts_with('/') ? 1 : 0;

    while (start < raw_path.size()) {
        const auto slash = raw_path.find('/', start);
        const auto end = slash == std::string_view::npos ? raw_path.size() : slash;

        std::string segment;
        if (!decode_component(raw_path.substr(start, end - start), false, segment)) {
            cbu::log_warn("Invalid percent encoding in request path");
            path.clear();
            break;
        }

        cbu::log_verbose(std::format("Path parser: found segment {}",segment));
        path.push_back(std::move(segment));

        if (slash == std::string_view::npos) break;

        start = slash + 1;
    }

    // Parse query parameters, if present.
    if (query_pos != std::string_view::npos) {
        std::string_view query = target.substr(query_pos + 1);

        while (!query.empty()) {
            const auto amp = query.find('&');
            const auto item = query.substr(0, amp);

            const auto equals = item.find('=');
            const auto raw_key = item.substr(0, equals);
            const auto raw_value = equals == std::string_view::npos
            ? std::string_view{}
            : item.substr(equals + 1);

            std::string key;
            std::string value;

            if (!decode_component(raw_key, true, key) ||
                !decode_component(raw_value, true, value)) {
                cbu::log_warn("Invalid percent encoding in query string");
                } else {
                    params[std::move(key)] = std::move(value);
                }

                if (amp == std::string_view::npos)
                    break;

            query.remove_prefix(amp + 1);
        }
    }

}


HTTPServer::Response::Response(const HTTPServer *sv) : _socket(internet_io.context()) {
    log_incoming = sv->log_incoming;
}
void HTTPServer::Response::set_req(boost::beast::http::request<boost::beast::http::string_body> req) {
    _res = {boost::beast::http::status::not_found,req.version()};
    _fres = {boost::beast::http::status::ok,req.version()};

    path = std::string(req.target());
}
HTTPServer::Response *HTTPServer::Response::set_header(string key,string val) {
    _res.set(key.to_string(),val.to_string());

    return this;
}
HTTPServer::Response *HTTPServer::Response::set_body(string stuff) {
    _res.body() = stuff.to_string();
    _res.set(boost::beast::http::field::content_type,"text/plain");

    return this;
}
HTTPServer::Response *HTTPServer::Response::set_json(string json) {
    set_body(json);
    _res.set(boost::beast::http::field::content_type,"application/json");

    return this;
}

HTTPServer::Response *HTTPServer::Response::status(unsigned code) {
    _res.result(code);

    return this;
}
void HTTPServer::Response::send() {
    _res.prepare_payload();

    // The response must stay alive until async_write completes.
    auto self = shared_from_this();

    if (log_incoming) cbu::log_network(std::format("Responding to {}@'{}' with code {}",self->_socket.remote_endpoint().address().to_string(),path,_res.result_int()));
    boost::beast::http::async_write(
        _socket, _res,
        [self](boost::beast::error_code ec, std::size_t) {
            if (ec) {
                cbu::log_warn(
                    std::format("HTTP async_write error: {}", ec.message()));
            }

            boost::system::error_code ignored;
            self->_socket.shutdown(
                boost::asio::ip::tcp::socket::shutdown_both, ignored);
            self->_socket.close(ignored);
        });
}
void HTTPServer::Response::send_file(fpath f) {
    boost::beast::error_code ec;
    _fres.body().open(f,boost::beast::file_mode::scan,ec);
    if (ec) {
        cbu::log_warn(ec.message());

        boost::beast::http::response<boost::beast::http::string_body> err = {
            boost::beast::http::status::not_found,_fres.version()
        };

        err.set(boost::beast::http::field::content_type, "text/plain");
        err.body() = "File not found";
        err.prepare_payload();

        auto self = shared_from_this();
        boost::beast::http::async_write(_socket,err,[self](boost::beast::error_code ec,SZ) {
            if (ec) {
                cbu::log_warn(
                    std::format("HTTP async_write error: {}", ec.message()));
            }

            boost::system::error_code ignored;
            self->_socket.shutdown(
                boost::asio::ip::tcp::socket::shutdown_both, ignored);
            self->_socket.close(ignored);
        });

        return;
    }

    _fres.set(boost::beast::http::field::content_type,std::format("{}",f.extension()));
    _fres.set(boost::beast::http::field::content_disposition,std::format("attachment; filename=\"{}\"",f.filename()));
    _fres.keep_alive(false);
    _fres.prepare_payload();

    auto self = shared_from_this();
    boost::beast::http::async_write(_socket,_fres,[self](boost::beast::error_code ec,SZ) {
        if (ec) {
            cbu::log_warn(
                std::format("HTTP async_write error: {}", ec.message()));
        }

        boost::system::error_code ignored;
        self->_socket.shutdown(
            boost::asio::ip::tcp::socket::shutdown_both, ignored);
        self->_socket.close(ignored);
    });
}


cbu::HTTPRouter::Server::Server(U16 port) : HTTPServer(port) {

}
bool cbu::HTTPRouter::Server::find_matching_path(
    umap<Path, token> &root,
    umap<string, string> &keys,
    SZ i,
    const Request &req,
    std::shared_ptr<Response> res)
{
    cbu::log_debug("Router: checking path segment " + std::to_string(i));

    if (i >= req.path.size()) {
        cbu::log_debug("Router: no segment available; route does not match");
        return false;
    }

    Path cand;
    cand = cand.get_static(req.path[i]);

    if (root.contains(cand)) {
        cbu::log_debug("Router: static route matched at segment " + std::to_string(i));
        i += 1;

        if (i >= req.path.size()) {
            auto &r = root[cand];
            if (r.handler) {
                cbu::log_debug("Router: dispatching static route handler");
                r.handler(req, res, keys);
                return true;
            }

            cbu::log_debug("Router: static route has no handler");
        } else {
            cbu::log_debug("Router: descending into static route");
            if (find_matching_path(root[cand].sub, keys, i, req, res)) {
                return true;
            }
            cbu::log_debug("Router: static route branch did not match");
        }
    } else {
        cbu::log_debug("Router: no static route at segment " + std::to_string(i));
    }

    cand = cand.get_variadic("key");

    if (root.contains(cand)) {
        cbu::log_debug("Router: variadic route matched at segment " + std::to_string(i));
        keys[root[cand].key] = req.path[i];

        i += 1;
        if (i >= req.path.size()) {
            auto &r = root[cand];
            if (r.handler) {
                cbu::log_debug("Router: dispatching variadic route handler");
                r.handler(req, res, keys);
            } else {
                cbu::log_debug("Router: variadic route has no handler");
                return false;
            }

            return true;
        }

        cbu::log_debug("Router: descending into variadic route");
        const bool matched = find_matching_path(root[cand].sub, keys, i, req, res);
        if (!matched) {
            cbu::log_debug("Router: variadic route branch did not match");
        }
        return matched;
    }

    cbu::log_debug("Router: no variadic route; path does not match");
    return false;
}

void cbu::HTTPRouter::Server::incoming_async(
    const Request &req,
    std::shared_ptr<Response> res)
{
    cbu::log_debug("Router: incoming async request");

    switch (req.method) {
        case HTTP::Method::GET: {
            cbu::log_debug("Router: handling GET");

            if (req.path.empty()) {
                if (get_handlers.root_handler) {
                    cbu::log_debug("Router: dispatching GET root handler");
                    get_handlers.root_handler(req, res, {});
                } else if (default_get_handler) {
                    cbu::log_debug("Router: dispatching default GET handler for root");
                    default_get_handler(req, res);
                } else if (default_handler) {
                    cbu::log_debug("Router: dispatching general default handler for root");
                    default_handler(req, res);
                } else {
                    cbu::log_debug("Router: no handler configured for GET root");
                }
                return;
            }

            umap<string, string> keys;
            if (find_matching_path(get_handlers.routes, keys, 0, req, res)) {
                cbu::log_debug("Router: GET route matched");
                return;
            }

            if (default_get_handler) {
                cbu::log_debug("Router: no GET route matched; dispatching default GET handler");
                default_get_handler(req, res);
            } else if (default_handler) {
                cbu::log_debug("Router: no GET route matched; dispatching general default handler");
                default_handler(req, res);
            } else {
                cbu::log_debug("Router: no GET route or fallback handler matched");
            }
            return;
        }

        case HTTP::Method::POST: {
            cbu::log_debug("Router: handling POST");

            if (req.path.empty()) {
                if (post_handlers.root_handler) {
                    cbu::log_debug("Router: dispatching POST root handler");
                    post_handlers.root_handler(req, res, {});
                } else if (default_post_handler) {
                    cbu::log_debug("Router: dispatching default POST handler for root");
                    default_post_handler(req, res);
                } else if (default_handler) {
                    cbu::log_debug("Router: dispatching general default handler for root");
                    default_handler(req, res);
                } else {
                    cbu::log_debug("Router: no handler configured for POST root");
                }
                return;
            }

            umap<string, string> keys;
            if (find_matching_path(post_handlers.routes, keys, 0, req, res)) {
                cbu::log_debug("Router: POST route matched");
                return;
            }

            if (default_post_handler) {
                cbu::log_debug("Router: no POST route matched; dispatching default POST handler");
                default_post_handler(req, res);
            } else if (default_handler) {
                cbu::log_debug("Router: no POST route matched; dispatching general default handler");
                default_handler(req, res);
            } else {
                cbu::log_debug("Router: no POST route or fallback handler matched");
            }
            return;
        }

        default: {
            cbu::log_debug("Router: unsupported method; checking general default handler");
            if (default_handler) {
                cbu::log_debug("Router: dispatching general default handler");
                default_handler(req, res);
            } else {
                cbu::log_debug("Router: no general default handler configured");
            }
        }
    }
}


void cbu::HTTPRouter::Server::get(vector<Path> p,HandlerCB handler) {
    if (p.empty()) {
        get_handlers.root_handler = handler;
        return;
    }
    token *latest = NULL;
    for (Path pt : p) {
        if (!latest) {
            if (!get_handlers.routes.contains(pt)) {
                get_handlers.routes[pt] = token{
                    .key = pt.match
                };
            }
            latest = &get_handlers.routes.at(pt);

            continue;
        }

        if (!latest->sub.contains(pt)) {
        latest->sub[pt] = token{
            .key = pt.match
        };
        }
        latest = &latest->sub.at(pt);
    }

    latest->handler = handler;
}
void cbu::HTTPRouter::Server::post(vector<Path> p,HandlerCB handler) {
    if (p.empty()) {
        post_handlers.root_handler = handler;
        return;
    }
    token *latest = NULL;
    for (Path pt : p) {
        if (!latest) {
            if (!post_handlers.routes.contains(pt)) {
                post_handlers.routes[pt] = token{
                    .key = pt.match
                };
            }
            latest = &post_handlers.routes.at(pt);

            continue;
        }
        if (!latest->sub.contains(pt)) {
            latest->sub[pt] = token{
                .key = pt.match
            };
        }
        latest = &latest->sub.at(pt);
    }

    latest->handler = handler;
}

void cbu::HTTPRouter::Server::default_get(DefaultHandler handler) {
    default_get_handler = handler;
}
void cbu::HTTPRouter::Server::default_post(DefaultHandler handler) {
    default_post_handler = handler;
}

void cbu::HTTPRouter::Server::default_fallback(DefaultHandler handler) {
    default_handler = handler;
}


#endif
#endif
#endif
