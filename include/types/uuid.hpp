#pragma once

#include <array>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <vector>
#include "base_types.hpp"

namespace cbu {
    namespace detail {
        template <std::size_t Size = 16>
        class UUID {
        public:
            using Bytes = std::array<U8, Size>;

            UUID() {
                std::random_device rd;
                std::uniform_int_distribution<unsigned int> byte(0, 255);

                for (auto& b : bytes_)
                    b = static_cast<U8>(byte(rd));

                // Set RFC 4122 version 4 and variant bits for a 16-byte UUID.
                if constexpr (Size == 16) {
                    bytes_[6] = static_cast<U8>((bytes_[6] & 0x0F) | 0x40);
                    bytes_[8] = static_cast<U8>((bytes_[8] & 0x3F) | 0x80);
                }
            }

            explicit UUID(const Bytes& bytes) : bytes_(bytes) {}

            explicit UUID(const std::vector<U8>& bytes) {
                if (bytes.size() != Size)
                    throw std::invalid_argument("UUID vector has incorrect size");

                for (std::size_t i = 0; i < Size; ++i)
                    bytes_[i] = bytes[i];
            }

            const Bytes& bytes() const noexcept { return bytes_; }

            std::vector<U8> to_vector() const {
                return {bytes_.begin(), bytes_.end()};
            }

            static UUID from_vector(const std::vector<U8>& bytes) {
                return UUID(bytes);
            }

            std::string to_string() const {
                constexpr char hex[] = "0123456789abcdef";
                std::string result;
                result.reserve(Size * 2 + (Size == 16 ? 4 : 0));

                for (std::size_t i = 0; i < Size; ++i) {
                    if constexpr (Size == 16) {
                        if (i == 4 || i == 6 || i == 8 || i == 10)
                            result += '-';
                    }

                    result += hex[bytes_[i] >> 4];
                    result += hex[bytes_[i] & 0x0F];
                }

                return result;
            }

            static UUID from_string(const std::string& text) {
                std::string hex;

                if constexpr (Size == 16) {
                    if (text.size() == 36) {
                        for (std::size_t i = 0; i < text.size(); ++i) {
                            if (i == 8 || i == 13 || i == 18 || i == 23) {
                                if (text[i] != '-')
                                    throw std::invalid_argument("Invalid UUID string");
                            } else {
                                hex += text[i];
                            }
                        }
                    } else if (text.size() == 32) {
                        hex = text;
                    } else {
                        throw std::invalid_argument("Invalid UUID string length");
                    }
                } else {
                    if (text.size() != Size * 2)
                        throw std::invalid_argument("Invalid UUID string length");
                    hex = text;
                }

                auto hex_value = [](char c) -> int {
                    if (c >= '0' && c <= '9') return c - '0';
                    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                    return -1;
                };

                Bytes bytes{};
                for (std::size_t i = 0; i < Size; ++i) {
                    const int high = hex_value(hex[i * 2]);
                    const int low  = hex_value(hex[i * 2 + 1]);

                    if (high < 0 || low < 0)
                        throw std::invalid_argument("Invalid UUID hex digit");

                    bytes[i] = static_cast<U8>((high << 4) | low);
                }

                return UUID(bytes);
            }

            explicit operator std::string() const {
                return to_string();
            }

        private:
            Bytes bytes_{};
        };
    }

    using UUID = detail::UUID<16>;
}

namespace std {
    template <std::size_t Size>
    struct formatter<cbu::detail::UUID<Size>, char> : formatter<std::string, char> {
        auto format(const cbu::detail::UUID<Size>& uuid, format_context& ctx) const {
            return formatter<std::string, char>::format(uuid.to_string(), ctx);
        }
    };
} // namespace std
