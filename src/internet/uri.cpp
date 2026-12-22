#include "uri.hpp"

cbu::HTTP::URI::URI(string full) {
    string hp = "";
    if (full.starts_with("https://")) {
        schema = Schema::HTTPS;
        hp = full.substr(8);
    } else if (full.starts_with("http://")) {
        schema = Schema::HTTP;
        hp = full.substr(7);
    } else if (full.starts_with("wss://")) {
        schema = Schema::HTTPS;
        hp = full.substr(6);
    } else if (full.starts_with("ws://")) {
        schema = Schema::HTTP;
        hp = full.substr(5);
    } else {
        schema = Schema::HTTP;
        hp = full;
    }

    SZ p;
    if (!hp.find('/',&p)) {
        host = hp;
        path = "";
    } else {
        host = hp.substr(0,p);
        path = hp.substr(p);
    }


    if (host.find(':',&p)) {
        string ports = host.substr(p + 1,host.size() - p - 1);
        host = host.substr(0,p);

        cbu::log_verbose(std::format("URI port '{}'",ports));
        int pn = atoi(ports.c_str());
        if (pn > 65535 or pn < 0) {
            cbu::log_verbose(std::format("URI found invalid port {}",pn));
            port = 0;
        } else {
            cbu::log_verbose(std::format("URI found port {}",pn));
            port = pn;
        }
    }
}
