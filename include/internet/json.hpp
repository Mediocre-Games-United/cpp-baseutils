#pragma once

#include "base_string.hpp"
#include "base_types.hpp"
#include <variant>

namespace cbu {
    class json {
    public:
        json() = default;

        // returns true if syntax is valid, false if invalid
        const bool from_string(const string &raw);
        const string to_string() const;
        inline void clear() { main.set_null(); }

        class token {
        public:
            token() : val(valuetype::null) {}
            token(bool b) : val(valuetype::boolean), b_value(b) {}
            token(F64 num) : val(valuetype::number), n_value(num) {}
            token(string str) : val(valuetype::string), s_value(str) {}
            token(vector<token> tokens) : val(valuetype::array), array(tokens) {}
            token(umap<string,token> tokens) : val(valuetype::object), object(tokens) {}

            enum class valuetype : U8 {
                null,string,number,boolean,array,object
            };

            template<typename X>
            const bool is_x() const;
            template<typename X>
            const X &get_x() const;
            template<typename X>
            void set_x(X val);

            template<>
            inline const bool is_x<string>() const { return val == valuetype::string; }
            template<>
            inline const bool is_x<F64>() const { return val == valuetype::number; }
            template<>
            inline const bool is_x<bool>() const { return val == valuetype::boolean; }

            inline const bool is_string() const { return is_x<string>(); }
            inline const bool is_number() const { return is_x<F64>(); }
            inline const bool is_boolean() const { return is_x<bool>(); }

            inline const bool is_null() const { return val == valuetype::null; }
            inline const bool is_array() const { return val == valuetype::array; }
            inline const bool is_object() const { return val == valuetype::object; }

            inline const valuetype get_type() const { return val; }

            template<>
            inline const string &get_x<string>() const { return s_value; }
            template<>
            inline void set_x<string>(string v) { reset(); s_value = v; val = valuetype::string; }

            template<>
            inline const F64 &get_x<F64>() const { return n_value; }
            template<>
            inline void set_x<F64>(F64 v) { reset(); n_value = v; val = valuetype::number; }

            template<>
            inline const bool &get_x<bool>() const { return b_value; }
            template<>
            inline void set_x<bool>(bool v) { reset(); b_value = v; val = valuetype::boolean; }

            inline void set_null() { reset(); }
            inline void set_string(string v) { set_x<string>(v); }
            inline void set_number(F64 v) { set_x<F64>(v); }
            inline void set_bool(bool v) { set_x<bool>(v); }

            inline void set_object(umap<string,token> v = {}) { reset(); object = v; val = valuetype::object; }
            inline void set_array(vector<token> v = {}) { reset(); array = v; val = valuetype::array; }

            inline const string &get_string() const { return get_x<string>(); }
            inline const F64 &get_number() const { return get_x<F64>(); }
            inline const bool &get_bool() const { return get_x<bool>(); }

            inline const umap<string,token> &get_object() const { return object; }
            inline const vector<token> &get_array() const { return array; }
        private:
            inline void reset() {
                val = valuetype::null;
                object.clear();
                array.clear();
                s_value.clear();
            }

            valuetype val;

            umap<string,token> object;
            vector<token> array;
            bool b_value;
            string s_value;
            F64 n_value;
        };

        inline void set_token(token tk) { main = tk; }
    private:
        token main;
    };

    template<typename X>
    class jsoninterface {
    public:
        jsoninterface() = default;

        virtual void set_value(X val) = 0;
        virtual X get_value() = 0;

        inline bool is_valid() {
            if (!json_valid) return false;

            return is_valid_x();
        }
        inline void load_string(string str) {
            json_valid = obj.from_string(str);
        }
        inline string to_string() {
            return obj.to_string();
        }
    protected:
        json obj;
        virtual bool is_valid_x() = 0;
    private:
        bool json_valid = false;
    };
}
