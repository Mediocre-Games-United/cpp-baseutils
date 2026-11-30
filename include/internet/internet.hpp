#pragma once

#include "get_enabled_modules.hpp"
#include "logger.hpp"
#ifdef CBU_INTERNET_ENABLED

#include <boost/asio.hpp>
#include <boost/optional.hpp>
#include <boost/asio/ssl.hpp>
#include <thread>
#include <openssl/ssl.h>
#include <openssl/store.h>
#include <openssl/x509.h>


namespace cbu {
    class IoRunner {
    public:
        void start() {
            if (thread_.joinable()) return;

            io_.restart();
            work_.emplace(boost::asio::make_work_guard(io_));

            thread_ = std::thread([this] {
                io_.run();
            });
        }

        void stop() {
            if (!thread_.joinable()) return;

            work_.reset();
            io_.stop();
            thread_.join();
        }

        boost::asio::io_context &context() {
            if (!thread_.joinable()) throw std::runtime_error("IOContext is not running!");

            return io_;
        }
        boost::asio::ssl::context &ssl() {
            return ssl_;
        }

        operator boost::asio::io_context &() {
            return context();
        }
        operator boost::asio::ssl::context &() {
            return ssl();
        }

        ~IoRunner() {
            stop();
        }
        IoRunner() : ssl_(boost::asio::ssl::context::tls_client) {
            ssl_.set_default_verify_paths();
            ssl_.set_verify_mode(boost::asio::ssl::verify_peer);

            SSL_CTX* ssl_ctx = ssl_.native_handle();
#ifdef _WIN32
            if (SSL_CTX_load_verify_store(ssl_ctx, "org.openssl.winstore:") != 1) {
                // Drain and log the OpenSSL error queue here.
                throw std::runtime_error("Failed to load Windows trust store");
            }

            ssl_.set_verify_mode(boost::asio::ssl::verify_peer);
#endif
        }

    private:
        boost::asio::io_context io_;
        boost::asio::ssl::context ssl_;
        using WorkGuard =
        boost::asio::executor_work_guard<boost::asio::io_context::executor_type>;

        boost::optional<WorkGuard> work_;
        std::thread thread_;
    };

    extern IoRunner internet_io;
}

#endif
