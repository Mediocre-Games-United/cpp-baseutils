#pragma once

#include "base_types.hpp"
#include "logger.hpp"
#include <format>
#include <limits>
#include <random>

#define RANDF_FULL rng::range<F64>(-PI,PI)
namespace rng {
    inline std::mt19937_64& engine() {
        thread_local std::mt19937_64 gen{std::random_device{}()};
        return gen;
    }

    template<typename T>
    inline T range(const T &min,const T &max) {
        static_assert(std::is_arithmetic_v<T>,
                      "rng::range<T>() requires an arithmetic type");

        if (min > max) {
            return std::uniform_int_distribution<T>(max,min)(engine());
        } else {
            return std::uniform_int_distribution<T>(min,max)(engine());
        }
    }
    template <>
    inline F64 range(const F64 &min,const F64 &max) {
        if (min > max) {
            return std::uniform_real_distribution<F64>(max,min)(engine());
        } else {
            return std::uniform_real_distribution<F64>(min,max)(engine());
        }
    }

    template<typename T>
    inline T full() {
        static_assert(std::is_arithmetic_v<T>,
                      "rng::full<T>() requires an arithmetic type");
        return range<T>(std::numeric_limits<T>::min(),std::numeric_limits<T>::max());
    }
    // returns between 0-1
    template<>
    inline F64 full<F64>() {
        return rng::range<F64>(0,1);
    }
    template<>
    inline F32 full<F32>() {
        return rng::full<F64>();
    }

    template<typename T>
    inline T vec(vector<T> &v) {
        return v[rng::range(0,v.size() - 1)];
    }

    inline bool percent(F64 odds) {
        F64 n = rng::range<F64>(0,1);
        bool res = odds >= n;
        cbu::log_verbose(std::format("rng::percent odds {}, gen {}, res {}",odds,n,res));
        return res;
    }
    inline S64 sign() {
        return rng::range<S64>(0,1) * 2 - 1;
    }
}

#define UUID_LENGTH 32

struct uuid {
    uuid() = default;
    uuid(std::string);
    U8 len[UUID_LENGTH];
    std::string to_string();

    bool operator==(const uuid &other) const {
        for (size_t i = 0; i < UUID_LENGTH; i ++) {
            if (len[i] == other.len[i]) continue;

            return false;
        }

        return true;
    }
};
uuid rand_uuid();
