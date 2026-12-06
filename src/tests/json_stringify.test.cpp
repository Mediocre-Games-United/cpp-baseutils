// json_stringify.test.cpp

#include "base_types.hpp"
#include "base_string.hpp"
#include "unit_test.hpp"
#include "json.hpp"

struct example {
    example(string out,func<cbu::json()> get_json) : expected_output(out), getter(get_json) {}

    string expected_output;
    func<cbu::json()> getter;
};
static vector<example> examples = {
    example("true",[]() {
        cbu::json obj;
        obj.main.set_bool(true);
        return obj;
    }),
    example("false",[]() {
        cbu::json obj;
        obj.main.set_bool(false);
        return obj;
    }),
    example("\"\"",[]() {
        cbu::json obj;
        obj.main.set_string("");
        return obj;
    }),
    example("\"quote: \\\" backslash: \\\\\"",[]() {
        cbu::json obj;
        obj.main.set_string("quote: \" backslash: \\");
        return obj;
    }),
    example("\"tab:\\t return:\\r\"",[]() {
        cbu::json obj;
        obj.main.set_string("tab:\t return:\r");
        return obj;
    }),
    example("[]",[]() {
        cbu::json obj;
        obj.main.set_array();
        return obj;
    }),
    example("{}",[]() {
        cbu::json obj;
        obj.main.set_object();
        return obj;
    }),
    example("[null,true,false,\"x\"]",[]() {
        cbu::json obj;
        obj.main.set_array({
            cbu::json::token(),
                           cbu::json::token(true),
                           cbu::json::token(false),
                           cbu::json::token(string("x"))
        });
        return obj;
    }),
    example("{\"enabled\":true}",[]() {
        cbu::json obj;
        umap<string, cbu::json::token> fields;
        fields.emplace("enabled", cbu::json::token(true));
        obj.main.set_object(fields);
        return obj;
    }),
    example("[[],{}]",[]() {
        cbu::json obj;
        cbu::json::token empty_array(vector<cbu::json::token>{});
        cbu::json::token empty_object(umap<string, cbu::json::token>{});
        obj.main.set_array({empty_array, empty_object});
        return obj;
    }),
    example("{\"items\":[\"two\",null]}",[]() {
        cbu::json obj;
        vector<cbu::json::token> items = {
            cbu::json::token(string("two")),
            cbu::json::token()
        };

        umap<string, cbu::json::token> fields;
        fields.emplace("items", cbu::json::token(items));
        obj.main.set_object(fields);
        return obj;
    })

};

void cbu::test::test_main(test_result &res,int argc,char **argv) {
    for (auto ex : examples) {
        auto obj = ex.getter();
        string out = obj.to_string();
        if (out != ex.expected_output) {
            res.set_fail(std::format("json::to_string produced incorrect output. should have been ({}), but was ({})",ex.expected_output,out));
            return;
        }
    }

    res.set_success();
}
