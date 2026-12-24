#pragma once

#include "json_types.hpp"

namespace cbu {
    class JSV {
    public:
        JSV(const json &obj);
        JSV(const json::token &tk);
        JSV(const umap<string,json::token> &map);

        JSV sub(const string &key) const;
        bool get_object(const string &key,umap<string,cbu::json::token> *map) const;
        bool get_array(const string &key,vector<cbu::json::token> *vec) const;
        bool get_string(const string &key,string *str) const;
        bool get_number(const string &key,F64 *n) const;
        bool get_bool(const string &key,bool *b) const;

        operator bool() const {
            return _is_valid;
        }
    private:
        const JSV &_invalid() const;
        mutable bool _is_valid = true;
        mutable json::token _token;
    };
}
