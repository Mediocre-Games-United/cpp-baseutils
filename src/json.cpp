#include "json.hpp"
#include "base_string.hpp"
#include "json_validator.hpp"
#include "logger.hpp"

#include <cstdlib>
#include <format>
#include <string>
#include <utility>

using namespace cbu;

namespace {

    using Cursor = SZ;

    // JSON whitespace is limited to these four characters.
    static void skip_whitespace(Cursor &pos, const string &raw) {
        while (pos < raw.size()) {
            letter c = raw[pos];
            if (c != U' ' && c != U'\t' && c != U'\n' && c != U'\r')
                break;
            ++pos;
        }
    }

    static int hex_value(letter c) {
        if (c >= U'0' && c <= U'9') return static_cast<int>(c - U'0');
        if (c >= U'a' && c <= U'f') return static_cast<int>(c - U'a') + 10;
        if (c >= U'A' && c <= U'F') return static_cast<int>(c - U'A') + 10;
        return -1;
    }

    static bool append_utf8(std::string &out, U32 cp) {
        if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
            return false;

        if (cp <= 0x7F) {
            out.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FF) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }

        return true;
    }

    static bool read_u16(Cursor &pos, const string &raw, U16 &value) {
        if (pos > raw.size() || raw.size() - pos < 4)
            return false;

        value = 0;
        for (int n = 0; n < 4; ++n) {
            int digit = hex_value(raw[pos++]);
            if (digit < 0)
                return false;
            value = static_cast<U16>((value << 4) | digit);
        }

        return true;
    }

    // pos must point at the opening quote. The decoded result is UTF-8,
    // then converted to cbu::string.
    static bool parse_string(Cursor &pos, const string &raw, string &out) {
        if (pos >= raw.size() || raw[pos] != U'"')
            return false;

        ++pos;
        std::string decoded;

        while (pos < raw.size()) {
            letter c = raw[pos++];

            if (c == U'"') {
                out = string(decoded);
                return true;
            }

            // Unescaped JSON control characters are invalid.
            if (c < 0x20)
                return false;

            if (c != U'\\') {
                if (!append_utf8(decoded, static_cast<U32>(c)))
                    return false;
                continue;
            }

            if (pos >= raw.size())
                return false;

            letter escape = raw[pos++];

            switch (escape) {
                case U'"':  decoded.push_back('"');  break;
                case U'\\': decoded.push_back('\\'); break;
                case U'/':  decoded.push_back('/');  break;
                case U'b':  decoded.push_back('\b'); break;
                case U'f':  decoded.push_back('\f'); break;
                case U'n':  decoded.push_back('\n'); break;
                case U'r':  decoded.push_back('\r'); break;
                case U't':  decoded.push_back('\t'); break;

                case U'u': {
                    U16 first;
                    if (!read_u16(pos, raw, first))
                        return false;

                    U32 cp = first;

                    if (first >= 0xD800 && first <= 0xDBFF) {
                        // A high surrogate must be followed by a low surrogate.
                        if (raw.size() - pos < 2 ||
                            raw[pos] != U'\\' || raw[pos + 1] != U'u') {
                            return false;
                            }

                            pos += 2;

                        U16 second;
                        if (!read_u16(pos, raw, second) ||
                            second < 0xDC00 || second > 0xDFFF) {
                            return false;
                            }

                            cp = 0x10000u
                            + ((static_cast<U32>(first) - 0xD800u) << 10)
                            + (static_cast<U32>(second) - 0xDC00u);
                    } else if (first >= 0xDC00 && first <= 0xDFFF) {
                        // A low surrogate cannot appear by itself.
                        return false;
                    }

                    if (!append_utf8(decoded, cp))
                        return false;
                    break;
                }

                default:
                    return false;
            }
        }

        return false; // Missing closing quote.
    }

    static bool parse_value(Cursor &pos, const string &raw, json::token &out);

    static bool parse_number(Cursor &pos, const string &raw, F64 &out) {
        Cursor start = pos;

        if (pos < raw.size() && raw[pos] == U'-')
            ++pos;

        if (pos >= raw.size())
            return false;

        if (raw[pos] == U'0') {
            ++pos;
            // JSON numbers cannot have leading zeroes.
            if (pos < raw.size() && raw[pos] >= U'0' && raw[pos] <= U'9')
                return false;
        } else if (raw[pos] >= U'1' && raw[pos] <= U'9') {
            do {
                ++pos;
            } while (pos < raw.size() &&
            raw[pos] >= U'0' && raw[pos] <= U'9');
        } else {
            return false;
        }

        if (pos < raw.size() && raw[pos] == U'.') {
            ++pos;
            if (pos >= raw.size() || raw[pos] < U'0' || raw[pos] > U'9')
                return false;

            do {
                ++pos;
            } while (pos < raw.size() &&
            raw[pos] >= U'0' && raw[pos] <= U'9');
        }

        if (pos < raw.size() && (raw[pos] == U'e' || raw[pos] == U'E')) {
            ++pos;

            if (pos < raw.size() && (raw[pos] == U'+' || raw[pos] == U'-'))
                ++pos;

            if (pos >= raw.size() || raw[pos] < U'0' || raw[pos] > U'9')
                return false;

            do {
                ++pos;
            } while (pos < raw.size() &&
            raw[pos] >= U'0' && raw[pos] <= U'9');
        }

        std::string ascii;
        ascii.reserve(pos - start);

        for (Cursor i = start; i < pos; ++i)
            ascii.push_back(static_cast<char>(raw[i]));

        char *end = nullptr;
        out = std::strtod(ascii.c_str(), &end);
        return end == ascii.c_str() + ascii.size();
    }

    static bool parse_object(Cursor &pos, const string &raw,
                             umap<string, json::token> &out) {
        if (pos >= raw.size() || raw[pos] != U'{') return false;

        ++pos;
        skip_whitespace(pos, raw);

        if (pos < raw.size() && raw[pos] == U'}') {
            ++pos;
            return true;
        }

        while (pos < raw.size()) {
            string key;
            if (!parse_string(pos, raw, key))
                return false;

            skip_whitespace(pos, raw);
            if (pos >= raw.size() || raw[pos] != U':')
                return false;
            ++pos;

            json::token value;
            if (!parse_value(pos, raw, value))
                return false;

            cbu::log_debug(std::format("Parsed object value with key {}",key));
            out[key] = value;

            skip_whitespace(pos, raw);
            if (pos < raw.size() && raw[pos] == U'}') {
                ++pos;
                return true;
            }

            if (pos >= raw.size() || raw[pos] != U',')
                return false;

            ++pos;
            skip_whitespace(pos, raw);
        }

        return false;
                             }

                             static bool parse_array(Cursor &pos, const string &raw,
                                                     vector<json::token> &out) {
                                 if (pos >= raw.size() || raw[pos] != U'[')
                                     return false;

                                 ++pos;
                                 skip_whitespace(pos, raw);

                                 if (pos < raw.size() && raw[pos] == U']') {
                                     ++pos;
                                     return true;
                                 }

                                 while (pos < raw.size()) {
                                     json::token value;
                                     if (!parse_value(pos, raw, value))
                                         return false;

                                     out.push_back(value);

                                     skip_whitespace(pos, raw);
                                     if (pos < raw.size() && raw[pos] == U']') {
                                         ++pos;
                                         return true;
                                     }

                                     if (pos >= raw.size() || raw[pos] != U',')
                                         return false;

                                     ++pos;
                                     skip_whitespace(pos, raw);
                                 }

                                 return false;
                                                     }

                                                     static bool parse_value(Cursor &pos, const string &raw, json::token &out) {
                                                         skip_whitespace(pos, raw);
                                                         if (pos >= raw.size())
                                                             return false;

                                                         if (raw[pos] == U'"') {
                                                             string value;
                                                             if (!parse_string(pos, raw, value))
                                                                 return false;
                                                             cbu::log_verbose(std::format("Parsed string {}",value));
                                                             out.set_string(value);
                                                             return true;
                                                         }

                                                         if (raw[pos] == U'{') {
                                                             umap<string, json::token> object;
                                                             cbu::log_verbose(std::format("Parsing object"));
                                                             if (!parse_object(pos, raw, object))
                                                                 return false;
                                                             cbu::log_verbose(std::format("Parsed object"));
                                                             out.set_object(object);
                                                             return true;
                                                         }

                                                         if (raw[pos] == U'[') {
                                                             vector<json::token> array;
                                                             cbu::log_verbose(std::format("Parsing array"));
                                                             if (!parse_array(pos, raw, array))
                                                                 return false;
                                                             cbu::log_verbose(std::format("Parsed array"));
                                                             out.set_array(array);
                                                             return true;
                                                         }

                                                         if (raw[pos] == U't' && raw.size() - pos >= 4 &&
                                                             raw[pos + 1] == U'r' && raw[pos + 2] == U'u' &&
                                                             raw[pos + 3] == U'e') {
                                                             pos += 4;
                                                         cbu::log_verbose(std::format("Parsed bool true"));
                                                         out.set_bool(true);
                                                         return true;
                                                             }

                                                             if (raw[pos] == U'f' && raw.size() - pos >= 5 &&
                                                                 raw[pos + 1] == U'a' && raw[pos + 2] == U'l' &&
                                                                 raw[pos + 3] == U's' && raw[pos + 4] == U'e') {
                                                                 pos += 5;
                                                             cbu::log_verbose(std::format("Parsed bool false"));
                                                             out.set_bool(false);
                                                             return true;
                                                                 }

                                                                 if (raw[pos] == U'n' && raw.size() - pos >= 4 &&
                                                                     raw[pos + 1] == U'u' && raw[pos + 2] == U'l' &&
                                                                     raw[pos + 3] == U'l') {
                                                                     pos += 4;
                                                                 cbu::log_verbose(std::format("Parsed null"));
                                                                 out.set_null();
                                                                 return true;
                                                                     }

                                                                     if (raw[pos] == U'-' ||
                                                                         (raw[pos] >= U'0' && raw[pos] <= U'9')) {
                                                                         F64 number;
                                                                     if (!parse_number(pos, raw, number)) return false;
                                                                     cbu::log_verbose(std::format("Parsed number {}",number));
                                                                     out.set_number(number);
                                                                         return true;
                                                                         }

                                                                         return false;
                                                     }

                                                     // Converts a UTF-32 cbu::string to UTF-8.
                                                     static bool to_utf8(const string &input, std::string &out) {
                                                         out.clear();

                                                         for (letter c : input) {
                                                             if (!append_utf8(out, static_cast<U32>(c)))
                                                                 return false;
                                                         }

                                                         return true;
                                                     }

                                                     static std::string escape_json_string(const string &input) {
                                                         std::string utf8;
                                                         if (!to_utf8(input, utf8))
                                                             return "\"\"";

                                                         std::string out;
                                                         out.push_back('"');

                                                         constexpr char hex[] = "0123456789abcdef";

                                                         for (unsigned char c : utf8) {
                                                             switch (c) {
                                                                 case '"':  out += "\\\""; break;
                                                                 case '\\': out += "\\\\"; break;
                                                                 case '\b': out += "\\b";  break;
                                                                 case '\f': out += "\\f";  break;
                                                                 case '\n': out += "\\n";  break;
                                                                 case '\r': out += "\\r";  break;
                                                                 case '\t': out += "\\t";  break;

                                                                 default:
                                                                     if (c < 0x20) {
                                                                         out += "\\u00";
                                                                         out.push_back(hex[c >> 4]);
                                                                         out.push_back(hex[c & 0x0F]);
                                                                     } else {
                                                                         out.push_back(static_cast<char>(c));
                                                                     }
                                                             }
                                                         }

                                                         out.push_back('"');
                                                         return out;
                                                     }

                                                     static std::string stringify_value(const json::token &tk);

                                                     static std::string stringify_array(const vector<json::token> &array) {
                                                         std::string out = "[";

                                                         for (SZ i = 0; i < array.size(); ++i) {
                                                             if (i != 0)
                                                                 out.push_back(',');
                                                             out += stringify_value(array[i]);
                                                         }

                                                         out.push_back(']');
                                                         return out;
                                                     }

                                                     static std::string stringify_object(
                                                         const umap<string, json::token> &object
                                                     ) {
                                                         std::string out = "{";
                                                         bool first = true;

                                                         for (const auto &[key, value] : object) {
                                                             if (!first)
                                                                 out.push_back(',');
                                                             first = false;

                                                             out += escape_json_string(key);
                                                             out.push_back(':');
                                                             out += stringify_value(value);
                                                         }

                                                         out.push_back('}');
                                                         return out;
                                                     }

                                                     static std::string stringify_value(const json::token &tk) {
                                                         switch (tk.get_type()) {
                                                             case json::token::valuetype::string:
                                                                 cbu::log_verbose("Stringifying string");
                                                                 return escape_json_string(tk.get_string());

                                                             case json::token::valuetype::null:
                                                                 cbu::log_verbose("Stringifying null");
                                                                 return "null";

                                                             case json::token::valuetype::boolean:
                                                                 cbu::log_verbose("Stringifying bool");
                                                                 return tk.get_bool() ? "true" : "false";

                                                             case json::token::valuetype::number:
                                                             {
                                                                 cbu::log_verbose("Stringifying number");

                                                                 double value = tk.get_number();

                                                                 if (std::isfinite(value) && std::floor(value) == value)
                                                                     return std::to_string(static_cast<S64>(value));

                                                                 return std::to_string(value);
                                                             }

                                                             case json::token::valuetype::array:
                                                                 cbu::log_verbose("Stringifying array");
                                                                 return stringify_array(tk.get_array());

                                                             case json::token::valuetype::object:
                                                                 cbu::log_verbose("Stringifying object");
                                                                 return stringify_object(tk.get_object());
                                                         }

                                                         return "null";
                                                     }

} // namespace

const bool json::from_string(const string &raw) {
    Cursor pos = 0;
    json::token parsed;

    if (!parse_value(pos, raw, parsed))
        return false;

    skip_whitespace(pos, raw);
    if (pos != raw.size())
        return false;

    set_token(parsed);
    return true;
}

const string json::to_string() const {
    return string(stringify_value(main));
}


JSV::JSV(const json &obj) : JSV(obj.main) {}
JSV::JSV(const umap<string,json::token> &obj) : JSV(json::token(obj)) {}
JSV::JSV(const json::token &tk) : _is_valid(true), _token(tk) {}

static bool fail(string msg) {
    cbu::log_warn(std::format("JSON validator error: {}",msg));
    return false;
}

const JSV &JSV::_invalid() const {
    _is_valid = false;
    return *this;
}
JSV JSV::sub(const string &key) const {
    if (!_is_valid) return *this;
    if (!_token.is_object()) return _invalid();
    if (!_token.get_object().contains(key)) return _invalid();

    return JSV(_token.get_object().at(key));
}
bool JSV::get_object(const string &key,umap<string,cbu::json::token> *map) const {
    if (!_token.is_object()) return fail("token is not an object");
    if (!_token.get_object().contains(key)) return fail(std::format("object doesn't contain '{}'",key));
    if (!_token.get_object().at(key).is_object()) return fail(std::format("'{}' is not an object",key));

    *map = _token.get_object().at(key).get_object();
    return true;
}
bool JSV::get_array(const string &key,vector<cbu::json::token> *vec) const {
    if (!_token.is_object()) return fail("token is not an object");
    if (!_token.get_object().contains(key)) return fail(std::format("object doesn't contain '{}'",key));
    if (!_token.get_object().at(key).is_array()) return fail(std::format("'{}' is not an array",key));

    *vec = _token.get_object().at(key).get_array();
    return true;
}
bool JSV::get_string(const string &key,string *str) const {
    if (!_token.is_object()) return fail("token is not an object");
    if (!_token.get_object().contains(key)) return fail(std::format("object doesn't contain '{}'",key));
    if (!_token.get_object().at(key).is_string()) return fail(std::format("'{}' is not a string",key));

    *str = _token.get_object().at(key).get_string();
    return true;
}
bool JSV::get_number(const string &key,F64 *n) const {
    if (!_token.is_object()) return fail("token is not an object");
    if (!_token.get_object().contains(key)) return fail(std::format("object doesn't contain '{}'",key));
    if (!_token.get_object().at(key).is_number()) return fail(std::format("'{}' is not a number",key));

    *n = _token.get_object().at(key).get_number();
    return true;
}
bool JSV::get_bool(const string &key,bool *b) const {
    if (!_token.is_object()) return fail("token is not an object");
    if (!_token.get_object().contains(key)) return fail(std::format("object doesn't contain '{}'",key));
    if (!_token.get_object().at(key).is_boolean()) return fail(std::format("'{}' is not a boolean",key));

    *b = _token.get_object().at(key).get_bool();
    return true;
}
