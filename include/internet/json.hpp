#pragma once // json.hpp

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
            enum class valuetype : U8 {
                null, string, number, boolean, array, object
            };

            token() : val(valuetype::null) {}
            token(bool b) : val(valuetype::boolean), b_value(b) {}
            token(F64 num) : val(valuetype::number), n_value(num) {}
            token(string str) : val(valuetype::string), s_value(str) {}
            token(vector<token> tokens) : val(valuetype::array), array(tokens) {}
            token(umap<string, token> tokens)
            : val(valuetype::object), object(tokens) {}

            bool is_string() const { return val == valuetype::string; }
            bool is_number() const { return val == valuetype::number; }
            bool is_boolean() const { return val == valuetype::boolean; }
            bool is_null() const { return val == valuetype::null; }
            bool is_array() const { return val == valuetype::array; }
            bool is_object() const { return val == valuetype::object; }

            valuetype get_type() const { return val; }

            const string& get_string() const { return s_value; }
            const F64& get_number() const { return n_value; }
            const bool& get_bool() const { return b_value; }
            const umap<string, token>& get_object() const { return object; }
            const vector<token>& get_array() const { return array; }

            void set_null() { reset(); }

            void set_string(string v) {
                reset();
                s_value = v;
                val = valuetype::string;
            }

            void set_number(F64 v) {
                reset();
                n_value = v;
                val = valuetype::number;
            }

            void set_bool(bool v) {
                reset();
                b_value = v;
                val = valuetype::boolean;
            }

            void set_object(umap<string, token> v = {}) {
                reset();
                object = v;
                val = valuetype::object;
            }

            void set_array(vector<token> v = {}) {
                reset();
                array = v;
                val = valuetype::array;
            }

            void set_obj_val(const string &key,const token &tk) {
                object[key] = tk;
            }
            void add_array_val(const token &tk) {
                array.push_back(tk);
            }
        private:
            void reset() {
                val = valuetype::null;
                object.clear();
                array.clear();
                s_value.clear();
            }

            valuetype val;
            umap<string, token> object;
            vector<token> array;
            bool b_value;
            string s_value;
            F64 n_value;
        };

        inline void set_token(token tk) { main = tk; }
        token main;
    };

    template<typename X>
    class jsoninterface {
    public:
        jsoninterface() = default;

        virtual void set_value(X val) = 0;
        virtual X get_value() = 0;

        inline bool is_valid() {
            if (!json_valid) return set_err("parse error");

            return is_valid_x();
        }
        inline void load_string(string str) {
            json_valid = obj.from_string(str);
        }
        inline string to_string() {
            return obj.to_string();
        }
        inline string get_err() { return err; }
    protected:
        inline bool set_err(string er) {
            err = er;
            return false;
        }
        json obj;
        virtual bool is_valid_x() = 0;
    private:
        string err;
        bool json_valid = false;
    };
}
