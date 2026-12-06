// json_parse.test.cpp

#include "base_types.hpp"
#include "base_string.hpp"
#include "unit_test.hpp"
#include "json.hpp"

#include <format>

namespace {
    struct parse_case {
        string input;
        bool should_parse;
    };

    static vector<parse_case> cases = {
        {"null", true},
        {"true", true},
        {"false", true},
        {"0", true},
        {"-12.5", true},
        {"\"hello\"", true},
        {"\"line\\nbreak\"", true},
        {"[]", true},
        {"{}", true},
        {"[null,true,false,0,\"text\"]", true},
        {"{\"enabled\":true}", true},
        {" { \"items\" : [1, 2, null] } ", true},

        {"", false},
        {"nul", false},
        {"True", false},
        {"01", false},
        {"--1", false},
        {"\"unterminated", false},
        {"[1,]", false},
        {"{\"key\":}", false},
        {"{\"key\" 1}", false},
        {"[1 2]", false},
        {"null trailing", false}
    };
}

void cbu::test::test_main(test_result &res, int argc, char **argv) {
    for (const auto &tc : cases) {
        cbu::json obj;
        const bool parsed = obj.from_string(tc.input);

        if (parsed != tc.should_parse) {
            res.set_fail(std::format(
                "json::from_string returned {} for input ({}); expected {}",
                                     parsed ? "true" : "false",
                                     tc.input,
                                     tc.should_parse ? "true" : "false"
            ));
            return;
        }
    }

    // Check that successful parses produce the expected root type and value.
    {
        cbu::json obj;
        if (!obj.from_string("null") || !obj.main.is_null()) {
            res.set_fail("Failed to parse null");
            return;
        }
    }
    {
        cbu::json obj;
        if (!obj.from_string("true") ||
            !obj.main.is_boolean() ||
            !obj.main.get_bool()) {
            res.set_fail("Failed to parse true");
        return;
            }
    }
    {
        cbu::json obj;
        if (!obj.from_string("false") ||
            !obj.main.is_boolean() ||
            obj.main.get_bool()) {
            res.set_fail("Failed to parse false");
        return;
            }
    }
    {
        cbu::json obj;
        if (!obj.from_string("-12.5") ||
            !obj.main.is_number() ||
            obj.main.get_number() != -12.5) {
            res.set_fail("Failed to parse number");
        return;
            }
    }
    {
        cbu::json obj;
        if (!obj.from_string("\"hello\"") ||
            !obj.main.is_string() ||
            obj.main.get_string() != "hello") {
            res.set_fail("Failed to parse string");
        return;
            }
    }
    {
        cbu::json obj;
        if (!obj.from_string("\"line\\nbreak\"") ||
            !obj.main.is_string() ||
            obj.main.get_string() != "line\nbreak") {
            res.set_fail("Failed to decode escaped newline");
        return;
            }
    }
    {
        cbu::json obj;
        if (!obj.from_string("[null,true,3]") ||
            !obj.main.is_array() ||
            obj.main.get_array().size() != 3) {
            res.set_fail("Failed to parse array");
        return;
            }

            const auto &items = obj.main.get_array();
            if (!items[0].is_null() ||
                !items[1].is_boolean() || !items[1].get_bool() ||
                !items[2].is_number() || items[2].get_number() != 3.0) {
                res.set_fail("Parsed array contains incorrect values");
            return;
                }
    }
    {
        cbu::json obj;
        if (!obj.from_string("{\"enabled\":true}") ||
            !obj.main.is_object()) {
            res.set_fail("Failed to parse object");
            return;
            }

            const auto &fields = obj.main.get_object();
            auto it = fields.find("enabled");
            if (it == fields.end() ||
                !it->second.is_boolean() ||
                !it->second.get_bool()) {
                res.set_fail("Parsed object contains incorrect field");
            return;
                }
    }

    res.set_success();
}
