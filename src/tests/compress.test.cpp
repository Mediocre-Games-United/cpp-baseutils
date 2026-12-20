#include "logger.hpp"
#include "unit_test.hpp"
#include "base_string.hpp"
#include "compress.hpp"
#include <format>

static vector<BYTEARRAY> data = {
    string("This is a test string!"),
    string("Hello world!"),
    string("0yu40g2238ht98f2h398g7h2938g79283gwsfiahdy89w8iowrkw")
};

void cbu::test::test_main(test_result &res,int argc,char **argv) {
    for (const BYTEARRAY &bytes : data) {
        string str = bytes;

        for (size_t lvl = 1; lvl <= 9; lvl ++) {
            try {
                BYTEARRAY comp = cbu::compress::gz::compress(bytes,lvl);
                BYTEARRAY rs = cbu::compress::gz::decompress(comp,1000000);

                if (rs != bytes) {
                    cbu::log_error(false,std::format("Output does not match input! Input:\n'{}'\nOutput:\n'{}'",str,string(rs)));
                    res.set_fail(std::format("Gzip compression at lvl {} unsuccesful!",lvl));
                    return;
                }

                cbu::log_success(std::format("Gzip compress at lvl {} succesful!",lvl));
            } catch (cbu::compress::error err) {
                res.set_fail(std::format("Compression error: {}",err.what()));
                return;
            }
        }
        for (size_t lvl = 1; lvl <= 9; lvl ++) {
            try {
                BYTEARRAY comp = cbu::compress::xz::compress(bytes,lvl);
                BYTEARRAY rs = cbu::compress::xz::decompress(comp,1000000);

                if (rs != bytes) {
                    cbu::log_error(false,std::format("Output does not match input! Input:\n'{}'\nOutput:\n'{}'",str,string(rs)));
                    res.set_fail(std::format("XZ compression at lvl {} unsuccesful!",lvl));
                    return;
                }

                cbu::log_success(std::format("XZ compress at lvl {} succesful!",lvl));
            } catch (cbu::compress::error err) {
                res.set_fail(std::format("Compression error: {}",err.what()));
                return;
            }
        }
    }

    res.set_success();
}
