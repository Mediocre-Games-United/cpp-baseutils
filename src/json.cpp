#include "json.hpp"
#include "base_string.hpp"
#include "logger.hpp"
#include <format>

using namespace cbu;

inline bool char_is_whitespace(letter c) { return c == ' ' or c == '\t' or c == '\n' or c == '\r'; }
inline bool char_is_control(letter c) { return c == ':' or c == '{' or c == '}' or c == '[' or c == ']' or c == ','; }
inline bool char_is_quote(letter c) { return c == '"'; }
static const bool parse_single_value(SZ index,const string &raw,json::token &out,SZ &size);


static const bool find_x(SZ index,const string &raw,SZ &size,letter tgt) {
    for (SZ i = index; i < raw.size(); i ++) {
        letter c = raw[i];
        size += 1;
        if (char_is_whitespace(c)) continue;
        if (c == tgt) return true;

        size -= 1;
        return false; // unrecognized character
    }

    return false; // no match
}
static const bool find_comma(SZ index,const string &raw,SZ &size) {
    return find_x(index,raw,size,',');
}
static const bool find_colon(SZ index,const string &raw,SZ &size) {
    return find_x(index,raw,size,':');
}
static const bool parse_string(SZ index,const string &raw,string &out,SZ &size) {

}
static const bool parse_object(SZ index,const string &raw,umap<string,json::token> &out,SZ &size) {
    SZ totalsize = 0;
    SZ valsize = 0;
    bool has_key = false;
    bool should_end = false;
    string key = "";
    json::token tk;
    for (SZ i = index; i < raw.size(); i ++) {
        letter c = raw[i];
        totalsize += 1;
        if (char_is_whitespace(c)) continue;
        if (c == '}') {
            if (out.empty()) return true; // empty object
            if (has_key) return false; // ended with a blank key
            if (!should_end) return false; // extra comma at the end

            size = totalsize;
            return true;
        }
        if (should_end) return false; // no comma, so should have ended

        valsize = 0;
        if (!parse_single_value(i,raw,tk,valsize)) return false; // parse failed

        i += valsize;
        totalsize += valsize - 1;
        if (has_key) {
            out[key] = tk;
            has_key = false;

            valsize = 0;
            if (!find_comma(i,raw,valsize)) should_end = true;
            i += valsize;
            totalsize += valsize;
        } else {
            if (!tk.is_string()) return false; // key is not string

            has_key = true;
            key = tk.get_string();

            valsize = 0;
            if (!find_colon(i,raw,valsize)) return false; // no : after key
        }
    }

    return false; // ended with no matching closings
}
static const bool parse_array(SZ index,const string &raw,vector<json::token> &out,SZ &size) {
    SZ totalsize = 0;
    SZ valsize = 0;
    json::token tk;
    bool should_end = false;

    for (SZ i = index; i < raw.size(); i ++) {
        letter c = raw[i];
        totalsize += 1;
        if (char_is_whitespace(c)) continue;
        if (c == ']') {
            if (out.empty()) return true; // accept empty array
            if (!should_end) return false; // extra comma at the end
            size = totalsize;
            return true;
        }
        if (should_end) return false; // no comma, so should have ended

        valsize = 0;
        if (!parse_single_value(i,raw,tk,valsize)) return false; // parse failed
        out.push_back(tk);
        i += valsize;
        totalsize += valsize - 1;

        valsize = 0;
        if (!find_comma(i,raw,valsize)) should_end = true;
        i += valsize;
        totalsize += valsize;
    }

    return false; // ended with no closing ]
}

static const bool parse_number(SZ index,const string &raw,F64 &out,SZ &size) {
    bool dot = false;
    bool numbers = false;
    string num = "";
    for (SZ i = index; i < raw.size(); i ++) {
        letter c = raw[i];
        if (c == '-') {
            if (!num.empty()) return false; // minus can only be at the front

            num += c;

            continue;
        }
        if (c == '.') {
            if (dot or !numbers) return false; // can only be one dot + dot cannot be before numbers
            dot = true;
            num += c;

            continue;
        } if (c >= '0' and c <= '9') {
            num += c;
            numbers = true;

            continue;
        }

        break;
    }

    size = num.size();
    if (num.empty() or num[size - 1] == '.') return false; // empty number or dot last

    out = std::atof(num);
    return true;
}
static const bool parse_bool(SZ index,const string &raw,bool &out,SZ &size) {
    if (raw.substr(index,4) == "true") {
        out = true;
        size = 4;
        return true;
    }
    if (raw.substr(index,5) == "false") {
        out = false;
        size = 5;
        return true;
    }

    return false;
}

static const bool parse_single_value(SZ index,const string &raw,json::token &out,SZ &size) {
    SZ subsize = 0;
    out.set_null();
    for (SZ i = index; i < raw.size(); i ++) {
        letter c = raw[i];
        size += 1;
        if (char_is_whitespace(c)) continue;

        if (c >= '0' and c <= '9') { // is number
            F64 num;
            if (!parse_number(i,raw,num,subsize)) return false;

            i += subsize - 1;
            size += subsize - 1;
            cbu::log_verbose(std::format("Parsed number: {}",num));
            out.set_number(num);
            return true;
        } if (c == '"') { // is string
            string str;
            i += 1;
            if (!parse_string(i,raw,str,subsize)) return false;

            i += subsize - 1;
            size += subsize;
            cbu::log_verbose(std::format("Parsed string: \"{}\"",str));
            out.set_string(str);
            return true;
        } if (c == 't' or c == 'f') { // true or false
            bool b;
            if (!parse_bool(i,raw,b,subsize)) return false;

            i += subsize - 1;
            size += subsize - 1;
            cbu::log_verbose(std::format("Parsed bool: {}",b));
            out.set_bool(b);
            return true;
        } if (c == 'n') { // null
            if (raw.substr(i,4) != "null") return false;

            i += 3;
            size += 3;
            cbu::log_verbose("Parsed null");
            out.set_null();
            return true;
        } if (c == '{') {
            umap<string,json::token> m;
            i += 1;

            if (!parse_object(i,raw,m,subsize)) return false;
            i += subsize - 1;
            size += subsize;
            cbu::log_verbose("Parsed object");
            out.set_object(m);
            return true;
        } if (c == '[') {
            vector<json::token> v;
            i += 1;

            if (!parse_array(i,raw,v,subsize)) return false;
            i += subsize - 1;
            size += subsize;
            cbu::log_verbose("Parsed array");
            out.set_array(v);
            return true;
        }

        return false;
    }

    return true;
}
const bool json::from_string(const string &raw) {
    json::token n; SZ size = 0;
    if (!parse_single_value(0,raw,n,size)) { return false; }
    // if (size < raw.size()) { return false; }

    set_token(n);
    return true;
}

static const string stringify_key(const json::token &tk);
static const std::string escape(const std::string &raw) {
    std::string out = "";
    constexpr char hex[] = "0123456789abcdef";

    for (char c : raw) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b";  break;
            case '\f': out += "\\f";  break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;

            default:
                if (c < 0x20) {
                    out += "\\u00";
                    out += hex[c >> 4];
                    out += hex[c & 0x0f];
                } else {
                    out += c;
                }
        }
    }

    return std::format("\"{}\"",out);
}

static const string stringify_array(const vector<json::token> &ar) {
    string out = "";
    for (const json::token &tk : ar) {
        if (!out.empty()) out += ',';

        out += stringify_key(tk);
    }

    return std::format("[{}]",out);
}
static const string stringify_object(const umap<string,json::token> &map) {
    string out = "";
    for (auto &[key,tk] : map) {
        if (!out.empty()) out += ',';

        const std::string &strkey = escape(key);
        const string &value = stringify_key(tk);
        out += std::format("{}:{}",strkey,value);
    }

    return std::format("{{{}}}",out);
}

static const string stringify_key(const json::token &tk) {
    switch (tk.get_type()) {
        case json::token::valuetype::string: {
            return escape(tk.get_string());
        } case json::token::valuetype::null: {
            return "null";
        } case json::token::valuetype::boolean: {
            if (tk.get_bool()) return "true";
            return "false";
        } case json::token::valuetype::number: {
            return std::to_string(tk.get_number());
        } case json::token::valuetype::array: {
            return stringify_array(tk.get_array());
        } case json::token::valuetype::object: {
            return stringify_object(tk.get_object());
        }
    }

    return "null";
}
const string json::to_string() const {
    return stringify_key(main);
}
