#pragma once

#include <string>
#include <string_view>

namespace cbu {
    // PEM-encoded RSA keys. Keep the private key secret.
    struct CryptoKeypair {
        std::string publicKeyPem;
        std::string privateKeyPem;
    };

    CryptoKeypair genererate_keypair(unsigned int bits = 3072);

    namespace crypto {
    std::string encrypt(
        std::string_view plaintext,
        std::string_view publicKeyPem);

    std::string decrypt(
        std::string_view ciphertext,
        std::string_view privateKeyPem);

    std::string sign(
        std::string_view message,
        std::string_view privateKeyPem);

    bool verify(
        std::string_view message,
        std::string_view signature,
        std::string_view publicKeyPem);

    // Returns a lowercase hex SHA-256 digest.
    // Appropriate for high-entropy random tokens; not for passwords.
    std::string sha256Hex(std::string_view input);

    // Generates exactly n characters from [0-9a-f].
    std::string random_tokens(std::size_t n);

    // Constant-time comparison of a token against its stored SHA-256 hex digest.
    bool verify_tokens(
        std::string_view token,
        std::string_view storedSha256Hex);

    }

}
