#include "crypto_utils.hpp"
#include "logger.hpp"

#include <format>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rand.h>
#include <openssl/rsa.h>

#include <array>
#include <memory>
#include <stdexcept>
#include <vector>
#include <openssl/err.h>

#include <algorithm>
#include <climits>
#include <cstdint>
#include <limits>

namespace {
    constexpr std::size_t kAesKeySize = 32; // AES-256
    constexpr std::size_t kGcmNonceSize = 12;
    constexpr std::size_t kGcmTagSize = 16;
    constexpr std::size_t kPackageHeaderSize = 4 + 2 + kGcmNonceSize;
    constexpr unsigned char kMagic[4] = {'H', 'Y', 'B', '1'};

    void appendU16(std::string& out, std::uint16_t value) {
        out.push_back(static_cast<char>((value >> 8) & 0xff));
        out.push_back(static_cast<char>(value & 0xff));
    }

    std::uint16_t readU16(std::string_view in, std::size_t offset) {
        return (static_cast<std::uint16_t>(
            static_cast<unsigned char>(in[offset])) << 8) |
            static_cast<unsigned char>(in[offset + 1]);
    }

    bool hasMagic(std::string_view in) {
        return in.size() >= 4 &&
        std::equal(std::begin(kMagic), std::end(kMagic), in.begin());
    }
} // namespace


namespace cbu {
    namespace {

        using BioPtr = std::unique_ptr<BIO, decltype(&BIO_free)>;
        using PkeyPtr = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;
        using PkeyCtxPtr = std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)>;
        using MdCtxPtr = std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)>;

        [[noreturn]] void fail(const char* message) {
            throw std::runtime_error(message);
        }

        PkeyPtr readPublicKey(std::string_view pem) {
            BioPtr bio(BIO_new_mem_buf(pem.data(), static_cast<int>(pem.size())), BIO_free);
            if (!bio) fail("Could not create public-key BIO");

            PkeyPtr key(PEM_read_bio_PUBKEY(bio.get(), nullptr, nullptr, nullptr),
                        EVP_PKEY_free);
            if (!key) fail("Could not parse public key");
            return key;
        }

        PkeyPtr readPrivateKey(std::string_view pem) {
            BioPtr bio(BIO_new_mem_buf(pem.data(), static_cast<int>(pem.size())), BIO_free);
            if (!bio) fail("Could not create private-key BIO");

            PkeyPtr key(PEM_read_bio_PrivateKey(bio.get(), nullptr, nullptr, nullptr),
                        EVP_PKEY_free);
            if (!key) fail("Could not parse private key");
            return key;
        }

        std::string bioContents(BIO* bio) {
            BUF_MEM* mem = nullptr;
            BIO_get_mem_ptr(bio, &mem);
            if (!mem) fail("Could not read key output");
            return std::string(mem->data, mem->length);
        }

        void configureOaep(EVP_PKEY_CTX* ctx) {
            if (EVP_PKEY_CTX_set_rsa_padding(ctx, RSA_PKCS1_OAEP_PADDING) <= 0 ||
                EVP_PKEY_CTX_set_rsa_oaep_md(ctx, EVP_sha256()) <= 0 ||
                EVP_PKEY_CTX_set_rsa_mgf1_md(ctx, EVP_sha256()) <= 0)
                fail("Could not configure RSA-OAEP");
        }

        void configurePss(EVP_PKEY_CTX* ctx) {
            if (EVP_PKEY_CTX_set_rsa_padding(ctx, RSA_PKCS1_PSS_PADDING) <= 0 ||
                EVP_PKEY_CTX_set_rsa_pss_saltlen(ctx, RSA_PSS_SALTLEN_DIGEST) <= 0)
                fail("Could not configure RSA-PSS");
        }

    } // namespace

    namespace detail {
        std::string encryptWithPublicKey(
            std::string_view plaintext, std::string_view publicKeyPem) {
            auto rsaKey = readPublicKey(publicKeyPem);

            // Create a fresh AES key and GCM nonce for each message.
            std::array<unsigned char, kAesKeySize> aesKey{};
            std::array<unsigned char, kGcmNonceSize> nonce{};
            if (RAND_bytes(aesKey.data(), static_cast<int>(aesKey.size())) != 1 ||
                RAND_bytes(nonce.data(), static_cast<int>(nonce.size())) != 1)
                fail("Secure random generation failed");

            // Wrap (RSA-encrypt) only the small AES key.
            PkeyCtxPtr rsaCtx(EVP_PKEY_CTX_new(rsaKey.get(), nullptr),
                              EVP_PKEY_CTX_free);
            if (!rsaCtx || EVP_PKEY_encrypt_init(rsaCtx.get()) <= 0)
                fail("Could not initialize RSA-OAEP");
            configureOaep(rsaCtx.get());

            std::size_t wrappedLen = 0;
            if (EVP_PKEY_encrypt(rsaCtx.get(), nullptr, &wrappedLen,
                aesKey.data(), aesKey.size()) <= 0)
                fail("RSA-OAEP sizing failed");

            if (wrappedLen > std::numeric_limits<std::uint16_t>::max())
                fail("Wrapped key is too large for package format");

            std::string wrappedKey(wrappedLen, '\0');
            if (EVP_PKEY_encrypt(
                rsaCtx.get(),
                                 reinterpret_cast<unsigned char*>(wrappedKey.data()), &wrappedLen,
                                 aesKey.data(), aesKey.size()) <= 0)
                fail("RSA-OAEP encryption failed");
            wrappedKey.resize(wrappedLen);

            // AES-256-GCM encrypts the full message. Process in INT_MAX-sized chunks
            // because EVP_EncryptUpdate takes an int length.
            MdCtxPtr unused(nullptr, EVP_MD_CTX_free); // not used; AES has its own ctx
            EVP_CIPHER_CTX* rawCipherCtx = EVP_CIPHER_CTX_new();
            if (!rawCipherCtx) fail("Could not create AES-GCM context");
            std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)>
            cipherCtx(rawCipherCtx, EVP_CIPHER_CTX_free);

            if (EVP_EncryptInit_ex(cipherCtx.get(), EVP_aes_256_gcm(), nullptr,
                nullptr, nullptr) != 1 ||
                EVP_CIPHER_CTX_ctrl(cipherCtx.get(), EVP_CTRL_GCM_SET_IVLEN,
                                    static_cast<int>(nonce.size()), nullptr) != 1 ||
                                    EVP_EncryptInit_ex(cipherCtx.get(), nullptr, nullptr,
                                                       aesKey.data(), nonce.data()) != 1)
                fail("Could not initialize AES-GCM encryption");

            if (plaintext.size() > std::numeric_limits<std::size_t>::max() -
                kPackageHeaderSize - wrappedKey.size() -
                kGcmTagSize)
                fail("Input is too large");

            std::string ciphertext(plaintext.size() + 16, '\0');
            std::size_t inputOffset = 0;
            std::size_t outputOffset = 0;

            while (inputOffset < plaintext.size()) {
                const int chunk = static_cast<int>(std::min<std::size_t>(
                    plaintext.size() - inputOffset, static_cast<std::size_t>(INT_MAX)));
                int produced = 0;
                if (EVP_EncryptUpdate(
                    cipherCtx.get(),
                                      reinterpret_cast<unsigned char*>(ciphertext.data() + outputOffset),
                                      &produced,
                                      reinterpret_cast<const unsigned char*>(plaintext.data() + inputOffset),
                                      chunk) != 1)
                    fail("AES-GCM encryption failed");
                inputOffset += static_cast<std::size_t>(chunk);
                outputOffset += static_cast<std::size_t>(produced);
            }

            int finalBytes = 0;
            if (EVP_EncryptFinal_ex(
                cipherCtx.get(),
                                    reinterpret_cast<unsigned char*>(ciphertext.data() + outputOffset),
                                    &finalBytes) != 1)
                fail("AES-GCM finalization failed");
            outputOffset += static_cast<std::size_t>(finalBytes);
            ciphertext.resize(outputOffset);

            std::array<unsigned char, kGcmTagSize> tag{};
            if (EVP_CIPHER_CTX_ctrl(cipherCtx.get(), EVP_CTRL_GCM_GET_TAG,
                static_cast<int>(tag.size()), tag.data()) != 1)
                fail("Could not retrieve AES-GCM tag");

            // Package layout: magic | wrapped-key length (2 bytes, big-endian) |
            // nonce | wrapped AES key | ciphertext | GCM tag.
            std::string package;
            package.reserve(kPackageHeaderSize + wrappedKey.size() +
            ciphertext.size() + tag.size());
            package.append(reinterpret_cast<const char*>(kMagic), sizeof(kMagic));
            appendU16(package, static_cast<std::uint16_t>(wrappedKey.size()));
            package.append(reinterpret_cast<const char*>(nonce.data()), nonce.size());
            package.append(wrappedKey);
            package.append(ciphertext);
            package.append(reinterpret_cast<const char*>(tag.data()), tag.size());

            OPENSSL_cleanse(aesKey.data(), aesKey.size());
            return package;
            }

            std::string decryptWithPrivateKey(
                std::string_view package, std::string_view privateKeyPem) {
                if (package.size() < kPackageHeaderSize + kGcmTagSize || !hasMagic(package))
                    fail("Invalid encrypted package");

                const std::uint16_t wrappedLen = readU16(package, 4);
                const std::size_t wrappedOffset = kPackageHeaderSize;
                const std::size_t nonceOffset = 6;
                const std::size_t ciphertextOffset = wrappedOffset + wrappedLen;

                if (ciphertextOffset > package.size() ||
                    package.size() - ciphertextOffset < kGcmTagSize)
                    fail("Invalid encrypted package");

                const std::size_t ciphertextLen =
                package.size() - ciphertextOffset - kGcmTagSize;
                const auto* nonce = reinterpret_cast<const unsigned char*>(
                    package.data() + nonceOffset);
                const auto* wrappedKey = reinterpret_cast<const unsigned char*>(
                    package.data() + wrappedOffset);
                const auto* ciphertext = reinterpret_cast<const unsigned char*>(
                    package.data() + ciphertextOffset);
                const auto* tag = reinterpret_cast<const unsigned char*>(
                    package.data() + ciphertextOffset + ciphertextLen);

                auto rsaKey = readPrivateKey(privateKeyPem);
                PkeyCtxPtr rsaCtx(EVP_PKEY_CTX_new(rsaKey.get(), nullptr),
                                  EVP_PKEY_CTX_free);
                if (!rsaCtx || EVP_PKEY_decrypt_init(rsaCtx.get()) <= 0)
                    fail("Could not initialize RSA-OAEP decryption");
                configureOaep(rsaCtx.get());

                std::size_t aesKeyLen = 0;
                if (EVP_PKEY_decrypt(rsaCtx.get(), nullptr, &aesKeyLen,
                    wrappedKey, wrappedLen) <= 0)
                    fail("RSA-OAEP sizing failed");

                std::vector<unsigned char> aesKey(aesKeyLen);
                if (EVP_PKEY_decrypt(rsaCtx.get(), aesKey.data(), &aesKeyLen,
                    wrappedKey, wrappedLen) <= 0 ||
                    aesKeyLen != kAesKeySize) {
                    OPENSSL_cleanse(aesKey.data(), aesKey.size());
                fail("RSA-OAEP decryption failed");
                    }

                    EVP_CIPHER_CTX* rawCipherCtx = EVP_CIPHER_CTX_new();
                    if (!rawCipherCtx) {
                        OPENSSL_cleanse(aesKey.data(), aesKey.size());
                        fail("Could not create AES-GCM context");
                    }
                    std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)>
                    cipherCtx(rawCipherCtx, EVP_CIPHER_CTX_free);

                    if (EVP_DecryptInit_ex(cipherCtx.get(), EVP_aes_256_gcm(), nullptr,
                        nullptr, nullptr) != 1 ||
                        EVP_CIPHER_CTX_ctrl(cipherCtx.get(), EVP_CTRL_GCM_SET_IVLEN,
                                            static_cast<int>(kGcmNonceSize), nullptr) != 1 ||
                                            EVP_DecryptInit_ex(cipherCtx.get(), nullptr, nullptr,
                                                               aesKey.data(), nonce) != 1) {
                        OPENSSL_cleanse(aesKey.data(), aesKey.size());
                    fail("Could not initialize AES-GCM decryption");
                                                               }

                                                               std::string plaintext(ciphertextLen + 16, '\0');
                                                               std::size_t inputOffset = 0;
                                                               std::size_t outputOffset = 0;

                                                               while (inputOffset < ciphertextLen) {
                                                                   const int chunk = static_cast<int>(std::min<std::size_t>(
                                                                       ciphertextLen - inputOffset, static_cast<std::size_t>(INT_MAX)));
                                                                   int produced = 0;
                                                                   if (EVP_DecryptUpdate(
                                                                       cipherCtx.get(),
                                                                                         reinterpret_cast<unsigned char*>(plaintext.data() + outputOffset),
                                                                                         &produced, ciphertext + inputOffset, chunk) != 1) {
                                                                       OPENSSL_cleanse(aesKey.data(), aesKey.size());
                                                                   fail("AES-GCM decryption failed");
                                                                                         }
                                                                                         inputOffset += static_cast<std::size_t>(chunk);
                                                                                         outputOffset += static_cast<std::size_t>(produced);
                                                               }

                                                               if (EVP_CIPHER_CTX_ctrl(cipherCtx.get(), EVP_CTRL_GCM_SET_TAG,
                                                                   static_cast<int>(kGcmTagSize),
                                                                                       const_cast<unsigned char*>(tag)) != 1) {
                                                                   OPENSSL_cleanse(aesKey.data(), aesKey.size());
                                                               fail("Could not set AES-GCM tag");
                                                                                       }

                                                                                       int finalBytes = 0;
                                                                                       const int authenticated = EVP_DecryptFinal_ex(
                                                                                           cipherCtx.get(),
                                                                                                                                     reinterpret_cast<unsigned char*>(plaintext.data() + outputOffset),
                                                                                                                                     &finalBytes);

                                                                                       OPENSSL_cleanse(aesKey.data(), aesKey.size());

                                                                                       // GCM authenticates at finalization. Never use plaintext unless this passes.
                                                                                       if (authenticated != 1)
                                                                                           fail("Authentication failed: corrupted data or wrong key");

                outputOffset += static_cast<std::size_t>(finalBytes);
                plaintext.resize(outputOffset);
                return plaintext;
                }
    }



    cbu::CryptoKeypair genererate_keypair(unsigned int bits) {
        if (bits < 2048) fail("RSA key size must be at least 2048 bits");

        PkeyCtxPtr ctx(EVP_PKEY_CTX_new_id(EVP_PKEY_RSA, nullptr),
                       EVP_PKEY_CTX_free);
        if (!ctx || EVP_PKEY_keygen_init(ctx.get()) <= 0 ||
            EVP_PKEY_CTX_set_rsa_keygen_bits(ctx.get(), static_cast<int>(bits)) <= 0)
            fail("Could not initialize RSA key generation");

        EVP_PKEY* rawKey = nullptr;
        if (EVP_PKEY_keygen(ctx.get(), &rawKey) <= 0)
            fail("RSA key generation failed");
        PkeyPtr key(rawKey, EVP_PKEY_free);

        BioPtr pubBio(BIO_new(BIO_s_mem()), BIO_free);
        BioPtr privBio(BIO_new(BIO_s_mem()), BIO_free);
        if (!pubBio || !privBio ||
            PEM_write_bio_PUBKEY(pubBio.get(), key.get()) != 1 ||
            PEM_write_bio_PrivateKey(privBio.get(), key.get(),
                                     nullptr, nullptr, 0, nullptr, nullptr) != 1)
            fail("Could not serialize RSA key pair");

        return {bioContents(pubBio.get()), bioContents(privBio.get())};
    }



    std::string crypto::encrypt(
        std::string_view plaintext,
        std::string_view publicKeyPem) {
            try {
                return detail::encryptWithPublicKey(plaintext,publicKeyPem);
            } catch (std::runtime_error &err) {
                cbu::log_error(false,std::format("Failed to encrypt: {}",err.what()));
                return "";
            }
        }

    std::string crypto::decrypt(
        std::string_view ciphertext,
        std::string_view privateKeyPem) {
        try {
            return detail::decryptWithPrivateKey(ciphertext,privateKeyPem);
        } catch (std::runtime_error &err) {
            cbu::log_error(false,std::format("Failed to decrypt: {}",err.what()));
            return "";
        }
        }


            std::string crypto::sign(
                std::string_view message, std::string_view privateKeyPem) {
                auto key = readPrivateKey(privateKeyPem);
                MdCtxPtr md(EVP_MD_CTX_new(), EVP_MD_CTX_free);
                EVP_PKEY_CTX* pctx = nullptr;

                if (!md || EVP_DigestSignInit(md.get(), &pctx, EVP_sha256(),
                    nullptr, key.get()) <= 0)
                    fail("Could not initialize signing");
                configurePss(pctx);

                if (EVP_DigestSignUpdate(md.get(), message.data(), message.size()) <= 0)
                    fail("Signing update failed");

                std::size_t len = 0;
                if (EVP_DigestSignFinal(md.get(), nullptr, &len) <= 0)
                    fail("Signature sizing failed");

                std::string signature(len, '\0');
                if (EVP_DigestSignFinal(
                    md.get(), reinterpret_cast<unsigned char*>(signature.data()), &len) <= 0)
                    fail("Signing failed");
                signature.resize(len);
                return signature; // Binary signature; encode as Base64 for text transport.
                }

                bool crypto::verify(
                    std::string_view message, std::string_view signature,
                    std::string_view publicKeyPem) {
                    auto key = readPublicKey(publicKeyPem);
                    MdCtxPtr md(EVP_MD_CTX_new(), EVP_MD_CTX_free);
                    EVP_PKEY_CTX* pctx = nullptr;

                    if (!md || EVP_DigestVerifyInit(md.get(), &pctx, EVP_sha256(),
                        nullptr, key.get()) <= 0)
                        fail("Could not initialize signature verification");
                    configurePss(pctx);

                    if (EVP_DigestVerifyUpdate(md.get(), message.data(), message.size()) <= 0)
                        fail("Signature verification update failed");

                    int result = EVP_DigestVerifyFinal(
                        md.get(), reinterpret_cast<const unsigned char*>(signature.data()),
                                                       signature.size());

                    if (result == 1) return true;
                    if (result == 0) return false;
                    fail("Signature verification error");
                    }

                    std::string crypto::sha256Hex(std::string_view input) {
                        std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
                        unsigned int digestLen = 0;

                        if (EVP_Digest(input.data(), input.size(), digest.data(), &digestLen,
                            EVP_sha256(), nullptr) != 1)
                            fail("SHA-256 failed");

                        static constexpr char hex[] = "0123456789abcdef";
                        std::string out;
                        out.reserve(digestLen * 2);
                        for (unsigned int i = 0; i < digestLen; ++i) {
                            out.push_back(hex[digest[i] >> 4]);
                            out.push_back(hex[digest[i] & 0x0f]);
                        }
                        return out;
                    }

                    std::string crypto::random_tokens(std::size_t n) {
                        static constexpr char alphabet[] = "0123456789abcdef";
                        std::string out;
                        out.reserve(n);

                        // Rejection sampling avoids modulo bias (256 is divisible by 16).
                        std::array<unsigned char, 64> bytes{};
                        while (out.size() < n) {
                            if (RAND_bytes(bytes.data(), static_cast<int>(bytes.size())) != 1)
                                fail("Secure random generation failed");
                            for (unsigned char b : bytes) {
                                out.push_back(alphabet[b & 0x0f]);
                                if (out.size() == n) break;
                            }
                        }
                        return out;
                    }

                    bool crypto::verify_tokens(std::string_view token, std::string_view storedDigest) {
                        if (storedDigest.size() != 64) return false;

                        const std::string actual = sha256Hex(token);
                        return CRYPTO_memcmp(actual.data(), storedDigest.data(), actual.size()) == 0;
                    }

} // namespace crypto_utils

