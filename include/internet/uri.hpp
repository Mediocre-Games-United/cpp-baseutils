#pragma once

#include "base_types.hpp"
#include "base_string.hpp"
#include "logger.hpp"
#include <format>

namespace cbu::HTTP {
    enum class ResponseStatus : U8 {
        OK = 0,
        DNS_FAILURE = 1,
        HOST_UNREACHABLE = 2,
        TIMED_OUT = 3,
        CONNECTION_REFUSED = 4,
        NETWORK_OFFLINE = 5,
        CONNECTION_CLOSED = 6,
        INCOMPLETE_RESPONSE = 7,
        BAD_HTTP = 8,
        TLS_ERROR = 9
    };
    enum class Schema : U8 {
        HTTP = 0,
        HTTPS = 1
    };
    enum class Method : U8 {
        UNKNOWN = 0,
        GET = 1,
        POST = 2,
    };
    class URI {
    public:
        inline URI(string full) {
            string hp = "";
            if (full.starts_with("https://")) {
                schema = Schema::HTTPS;
                hp = full.substr(8);
            } else if (full.starts_with("http://")) {
                schema = Schema::HTTP;
                hp = full.substr(7);
            } else if (full.starts_with("localhost")) {
                schema = Schema::HTTP;
                hp = full;
            } else {
                host = "";
                path = "";
                return;
            }

            SZ p;
            if (!hp.find('/',&p)) {
                host = hp;
                path = "";
                return;
            }

            host = hp.substr(0,p);
            path = hp.substr(p);

            if (host.find(':',&p)) {
                string ports = host.substr(p + 1,host.size() - p - 1);
                host = host.substr(0,p);

                int pn = atoi(ports.c_str());
                if (pn > 65535 or pn < 0) {
                    port = 0;
                } else port = pn;
            }
        }
        inline URI(const char *c) : URI(string(c)) {}
        inline URI(Schema sc,string host,string path) {
            this->schema = sc;
            this->host = host;
            this->path = path;
        }
        inline URI() {}
        Schema schema = Schema::HTTP;
        string host = "";
        string path = "";
        U16 port = 0;

        inline URI set_port(U16 p) const  {
            URI n = *this;
            n.port = p;

            return n;
        }
        inline URI append_path(string p) const {
            URI n = *this;

            if (!n.path.ends_with("/")) n.path.append('/');
            n.path.append(p);
            return n;
        }
    };
}
