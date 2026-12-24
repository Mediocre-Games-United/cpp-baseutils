#include "base_string.hpp"

SZ string::to_switch() const {
    return stringname(*this).hash_index;
}
