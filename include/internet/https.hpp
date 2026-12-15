#pragma once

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

namespace cbu::detail {
    class HTTPSAsync : public cbu::HTTPBase {
    public:
        HTTPSAsync(HTTP::cb callback);

        void run_async() override;
        boost::asio::ssl::stream<boost::beast::tcp_stream> _stream;
    };
}


#endif
#endif
