#include "random.hpp"
#include "binary.hpp"
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>

uuid rand_uuid() {
    uuid uuid;
    for (size_t i = 0; i < UUID_LENGTH; i ++) {
        U8 bt = rng::full<U8>();

        memcpy(uuid.len + i,&bt,1);
    }

    return uuid;
}
uuid::uuid(std::string txt) {
    std::vector<U8> bytes = cbu::string_to_bytes(txt);

    for (size_t i = 0; i < UUID_LENGTH; i ++) {
        memcpy(((U8*) &len) + i,bytes.data() + i,1);
    }
}
std::string uuid::to_string() {
    return cbu::bytes_to_string(len,sizeof(len));
}
