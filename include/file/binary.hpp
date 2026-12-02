#pragma once

#include "file.hpp"
#include "base_types.hpp"
#include "logger.hpp"
#include "base_string.hpp"
#include <cstdint>
#include <cstring>
#include <format>
#include <type_traits>
#include "other_types.hpp"
#include "compress.hpp"

namespace cbu {
    namespace binary_detail {

        template <typename T>
        concept UnsignedInteger =
        std::is_integral_v<T> &&
        std::is_unsigned_v<T>;

        template <typename T>
        concept SignedInteger =
        std::is_integral_v<T> &&
        std::is_signed_v<T>;

        template <typename T>
        inline bool has_bytes(
            const BYTEARRAY& bytes,
            size_t offset
        )
        {
            return offset <= bytes.size() &&
            sizeof(T) <= bytes.size() - offset;
        }

        template <UnsignedInteger T>
        inline T load_little_endian(
            const BYTEARRAY& bytes,
            size_t offset
        )
        {
            if (!has_bytes<T>(bytes, offset))
                return T{0};

            T value{0};

            for (size_t i = 0; i < sizeof(T); ++i) {
                value |= static_cast<T>(bytes[offset + i]) << (i * 8);
            }

            return value;
        }

        template <UnsignedInteger T>
        inline void store_little_endian(
            BYTEARRAY& bytes,
            T value
        )
        {
            for (size_t i = 0; i < sizeof(T); ++i) {
                bytes.push_back(
                    static_cast<U8>((value >> (i * 8)) & T{0xff})
                );
            }
        }

        template <SignedInteger T>
        inline T load_signed_little_endian(
            const BYTEARRAY& bytes,
            size_t offset
        )
        {
            using U = std::make_unsigned_t<T>;

            // Important: load U, not T.
            const U raw = load_little_endian<U>(bytes, offset);

            T value{};
            std::memcpy(&value, &raw, sizeof(value));
            return value;
        }

        template <SignedInteger T>
        inline void store_signed_little_endian(
            BYTEARRAY& bytes,
            T value
        )
        {
            using U = std::make_unsigned_t<T>;

            U raw{};
            std::memcpy(&raw, &value, sizeof(raw));

            store_little_endian<U>(bytes, raw);
        }

        template <typename Float, typename UInt>
        requires (
            std::is_floating_point_v<Float> &&
            std::is_unsigned_v<UInt> &&
            sizeof(Float) == sizeof(UInt)
        )
        inline Float load_float_little_endian(
            const BYTEARRAY& bytes,
            size_t offset
        )
        {
            const UInt raw = load_little_endian<UInt>(bytes, offset);

            Float value{};
            std::memcpy(&value, &raw, sizeof(value));
            return value;
        }

        template <typename Float, typename UInt>
        requires (
            std::is_floating_point_v<Float> &&
            std::is_unsigned_v<UInt> &&
            sizeof(Float) == sizeof(UInt)
        )
        inline void store_float_little_endian(
            BYTEARRAY& bytes,
            Float value
        )
        {
            UInt raw{};
            std::memcpy(&raw, &value, sizeof(raw));

            store_little_endian<UInt>(bytes, raw);
        }

    } // namespace binary_detail

    // -----------------------------------------------------------------------------
    // Unsigned integers
    // -----------------------------------------------------------------------------

    template<typename X>
    inline X decode_x(const BYTEARRAY &bytes,SZ offset);

    template<>
    inline U8 decode_x<U8>(const BYTEARRAY& bytes, size_t offset)
    {
        return binary_detail::has_bytes<U8>(bytes, offset)
        ? bytes[offset]
        : U8{0};
    }

    template<>
    inline U16 decode_x<U16>(const BYTEARRAY& bytes, size_t offset)
    {
        return binary_detail::load_little_endian<U16>(bytes, offset);
    }

    template<>
    inline U32 decode_x<U32>(const BYTEARRAY& bytes, size_t offset)
    {
        return binary_detail::load_little_endian<U32>(bytes, offset);
    }

    template<>
    inline U64 decode_x<U64>(const BYTEARRAY& bytes, size_t offset)
    {
        return binary_detail::load_little_endian<U64>(bytes, offset);
    }

    // -----------------------------------------------------------------------------
    // Signed integers
    // -----------------------------------------------------------------------------

    template<>
    inline S8 decode_x<S8>(const BYTEARRAY& bytes, size_t offset)
    {
        return binary_detail::load_signed_little_endian<S8>(bytes, offset);
    }

    template<>
    inline S16 decode_x<S16>(const BYTEARRAY& bytes, size_t offset)
    {
        return binary_detail::load_signed_little_endian<S16>(bytes, offset);
    }

    template<>
    inline S32 decode_x<S32>(const BYTEARRAY& bytes, size_t offset)
    {
        return binary_detail::load_signed_little_endian<S32>(bytes, offset);
    }

    template<>
    inline S64 decode_x<S64>(const BYTEARRAY& bytes, size_t offset)
    {
        return binary_detail::load_signed_little_endian<S64>(bytes, offset);
    }


    #define decode_u8(v,o) decode_x<U8>(v,o)
    #define decode_u16(v,o) decode_x<U16>(v,o)
    #define decode_u32(v,o) decode_x<U32>(v,o)
    #define decode_u64(v,o) decode_x<U64>(v,o)

    #define decode_s8(v,o) decode_x<S8>(v,o)
    #define decode_s16(v,o) decode_x<S16>(v,o)
    #define decode_s32(v,o) decode_x<S32>(v,o)
    #define decode_s64(v,o) decode_x<S64>(v,o)

    // -----------------------------------------------------------------------------
    // Floating-point values
    // -----------------------------------------------------------------------------

    template<>
    inline F32 decode_x<F32>(const BYTEARRAY& bytes, size_t offset)
    {
        return binary_detail::load_float_little_endian<F32,U32>(bytes, offset);
    }

    template<>
    inline F64 decode_x<F64>(const BYTEARRAY& bytes, size_t offset)
    {
        return binary_detail::load_float_little_endian<F64,U64>(bytes, offset);
    }

    #define decode_F32(v,o) decode_x<F32>(v,o)
    #define decode_F64(v,o) decode_x<F64>(v,o)

    // -----------------------------------------------------------------------------
    // Length-prefixed strings and byte arrays
    //
    // Format:
    //   s length
    //   length bytes
    // -----------------------------------------------------------------------------

    template<typename s>
    inline string decode_str(
        const BYTEARRAY& bytes,
        size_t offset,
        size_t* len
    )
    {
        if (len != nullptr)
            *len = 0;

        if (!binary_detail::has_bytes<s>(bytes, offset))
            return {};

        const s size = decode_x<s>(bytes, offset);
        const size_t data_offset = offset + sizeof(s);

        if (data_offset > bytes.size() ||
            static_cast<size_t>(size) > bytes.size() - data_offset)
        {
            if (len != nullptr)
                *len = sizeof(s);

            return {};
        }

        if (len != nullptr)
            *len = sizeof(s) + static_cast<size_t>(size);

        return std::string(
            reinterpret_cast<const char*>(bytes.data() + data_offset),
                           static_cast<size_t>(size)
        );
    }
    #define decode_string(v,o,l) decode_str<U16>(v,o,l)

    inline BYTEARRAY decode_bytearray(
        const BYTEARRAY& bytes,
        size_t offset,
        size_t* len
    )
    {
        if (len != nullptr)
            *len = 0;

        if (!binary_detail::has_bytes<U16>(bytes, offset))
            return {};

        const U16 size = decode_u16(bytes, offset);
        const size_t data_offset = offset + sizeof(U16);

        if (data_offset > bytes.size() ||
            static_cast<size_t>(size) > bytes.size() - data_offset)
        {
            if (len != nullptr)
                *len = sizeof(U16);

            return {};
        }

        if (len != nullptr)
            *len = sizeof(U16) + static_cast<size_t>(size);

        return BYTEARRAY(
            bytes.begin() + static_cast<std::ptrdiff_t>(data_offset),
                         bytes.begin() + static_cast<std::ptrdiff_t>(
                             data_offset + static_cast<size_t>(size)
                         )
        );
    }

    // -----------------------------------------------------------------------------
    // Color
    // -----------------------------------------------------------------------------

    template<>
    inline color_t decode_x<color_t>(
        const BYTEARRAY& bytes,
        size_t offset
    )
    {
        return color_t(
            decode_F32(bytes, offset),
                       decode_F32(bytes, offset + 4),
                       decode_F32(bytes, offset + 8),
                       decode_F32(bytes, offset + 12)
        );
    }
    #define decode_color(v,o) decode_x<color_t>(v,o)

    // -----------------------------------------------------------------------------
    // Encoding
    // -----------------------------------------------------------------------------


    template<typename X>
    inline SZ encode_x(BYTEARRAY &bytes,X value);

    template<>
    inline size_t encode_x<U8>(
        BYTEARRAY& bytes,
        U8 value
    )
    {
        binary_detail::store_little_endian<U8>(bytes, value);
        return sizeof(value);
    }

    template<>
    inline size_t encode_x<S8>(
        BYTEARRAY& bytes,
        S8 value
    )
    {
        binary_detail::store_signed_little_endian<S8>(bytes, value);
        return sizeof(value);
    }

    template<>
    inline size_t encode_x<U16>(
        BYTEARRAY& bytes,
        U16 value
    )
    {
        binary_detail::store_little_endian<U16>(bytes, value);
        return sizeof(value);
    }

    template<>
    inline size_t encode_x<S16>(
        BYTEARRAY& bytes,
        S16 value
    )
    {
        binary_detail::store_signed_little_endian<S16>(bytes, value);
        return sizeof(value);
    }

    template<>
    inline size_t encode_x<U32>(
        BYTEARRAY& bytes,
        U32 value
    )
    {
        binary_detail::store_little_endian<U32>(bytes, value);
        return sizeof(value);
    }

    template<>
    inline size_t encode_x<S32>(
        BYTEARRAY& bytes,
        S32 value
    )
    {
        binary_detail::store_signed_little_endian<S32>(bytes, value);
        return sizeof(value);
    }

    template<>
    inline size_t encode_x<U64>(
        BYTEARRAY& bytes,
        U64 value
    )
    {
        binary_detail::store_little_endian<U64>(bytes, value);
        return sizeof(value);
    }

    template<>
    inline size_t encode_x<S64>(
        BYTEARRAY& bytes,
        S64 value
    )
    {
        binary_detail::store_signed_little_endian<S64>(bytes, value);
        return sizeof(value);
    }

    template<>
    inline size_t encode_x<F32>(
        BYTEARRAY& bytes,
        F32 value
    )
    {
        binary_detail::store_float_little_endian<F32, U32>(
            bytes,
            value
        );

        return sizeof(value);
    }

    template<>
    inline size_t encode_x<F64>(
        BYTEARRAY& bytes,
        F64 value
    )
    {
        binary_detail::store_float_little_endian<F64, U64>(
            bytes,
            value
        );

        return sizeof(value);
    }


    #define encode_u8(b,v) encode_x<U8>(b,v)
    #define encode_u16(b,v) encode_x<U16>(b,v)
    #define encode_u32(b,v) encode_x<U32>(b,v)
    #define encode_u64(b,v) encode_x<U64>(b,v)

    #define encode_s8(b,v) encode_x<S8>(b,v)
    #define encode_s16(b,v) encode_x<S16>(b,v)
    #define encode_s32(b,v) encode_x<S32>(b,v)
    #define encode_s64(b,v) encode_x<S64>(b,v)

    #define encode_F32(b,v) encode_x<F32>(b,v)
    #define encode_F64(b,v) encode_x<F64>(b,v)

    template<typename s>
    inline SZ encode_str(
        BYTEARRAY& bytes,
        const std::string& value
    )
    {
        constexpr size_t max_length = std::numeric_limits<s>::max();

        const size_t length = value.size() > max_length
        ? max_length
        : value.size();

        encode_x<s>(bytes, static_cast<s>(length));
        bytes.insert(
            bytes.end(),
                     reinterpret_cast<const U8*>(value.data()),
                     reinterpret_cast<const U8*>(value.data()) + length
        );

        return sizeof(s) + length;
    }
    #define encode_string(b,v) encode_str<U16>(b,v)

    inline size_t encode_bytearray(
        BYTEARRAY& bytes,
        const BYTEARRAY& value
    )
    {
        constexpr size_t max_length = std::numeric_limits<U16>::max();

        const size_t length = value.size() > max_length
        ? max_length
        : value.size();

        encode_u16(bytes, static_cast<U16>(length));

        bytes.insert(
            bytes.end(),
                     value.begin(),
                     value.begin() + static_cast<std::ptrdiff_t>(length)
        );

        return sizeof(U16) + length;
    }

    inline size_t encode_color(
        BYTEARRAY& bytes,
        const color_t& value
    )
    {
        encode_F32(bytes, value.r);
        encode_F32(bytes, value.g);
        encode_F32(bytes, value.b);
        encode_F32(bytes, value.a);

        return sizeof(F32) * 4;
    }



    inline string bytes_to_string_logger(void *b,size_t len) {
        std::string txt = "0000: ";
        txt.reserve(len * 5);
        size_t row = 0;
        size_t row_index = 0;
        U8 byte;
        char bfr[5];
        for (size_t i = 0; i < len; i ++) {
            memcpy(&byte,((U8*) b) + i,1);
            sprintf(bfr,"%02X ",byte);
            txt = txt + bfr;

            row_index += 1;
            if (row_index < 16) continue;
            row_index -= 16;
            row += 1;
            sprintf(bfr,"%04X",U32(row));
            txt = std::format("{}\n{}: ",txt,bfr);
        }
        return txt;
    }
    inline string bytes_to_string(void *b,size_t len) {
        std::string txt;
        txt.reserve(len * 2);
        U8 byte;
        char bfr[5];
        for (size_t i = 0; i < len; i ++) {
            memcpy(&byte,((U8*) b) + i,1);
            sprintf(bfr,"%02X",byte);
            txt = txt + bfr;
        }

        return txt;
    }
    inline BYTEARRAY string_to_bytes(string hex) {
        BYTEARRAY bytes;
        for (size_t i = 0; i < hex.size(); i += 2) {
            std::string byte = hex.substr(i,2);

            bytes.push_back(static_cast<U8>(stoi(byte,NULL,16)));
        }

        return bytes;
    }

    class BinaryFileSection {
    public:
        BinaryFileSection(std::vector<BinaryFileSection*> sub) : sub_sections(sub) {};
        virtual ~BinaryFileSection() {
            for (BinaryFileSection *s : sub_sections) {
                delete s;
            }
        }

        std::vector<BinaryFileSection*> sub_sections;
        virtual bool sub_sections_enabled() { return true; }
        virtual bool data_is_valid(BYTEARRAY &data) { return true; };
        virtual size_t read_from_buffer(void *obj,BYTEARRAY &data,size_t offset) { return 0; };
        virtual void write_to_buffer(void *obj,BYTEARRAY &data) {};
    };
    class MainBinaryFileSection : public BinaryFileSection {
    public:
        MainBinaryFileSection(vector<BinaryFileSection*> sub,size_t ms = 0) : BinaryFileSection(sub), min_size(ms) {};

        bool data_is_valid(BYTEARRAY &data) override { return data.size() >= min_size; };
        size_t min_size;
    };
    class GroupBinaryFileSection : public BinaryFileSection {
    public:
        GroupBinaryFileSection(vector<BinaryFileSection*> sub) : BinaryFileSection(sub) {}
    };
    class PadUntilBinaryFileSection : public BinaryFileSection {
    public:
        PadUntilBinaryFileSection(U64 pad_bytes) : BinaryFileSection({}), pad(pad_bytes) {}

        U64 pad;
        SZ read_from_buffer(void *obj,BYTEARRAY &data,SZ offset) override {
            if (offset > pad) return 0;
            return pad - offset;
        }
        void write_to_buffer(void *obj,BYTEARRAY &data) override {
            if (data.size() >= pad) return;
            data.resize(pad,67);
        };
    };

    class RepeatingBinarySection : public BinaryFileSection {
    public:
        using WriteCB = func<void *(void *obj,SZ *size,SZ *len)>;
        using WriteDestructorCB = func<void(void *blocks)>;

        RepeatingBinarySection(WriteCB w,WriteDestructorCB wd,std::vector<BinaryFileSection*> sub,bool unlimited = true) : BinaryFileSection(sub), infinite(unlimited), write_callback(w), write_del(wd) {};

        bool infinite;
        WriteCB write_callback;
        WriteDestructorCB write_del;
        bool sub_sections_enabled() override { return false; }
        size_t read_from_buffer(void *obj,BYTEARRAY &data,size_t offset) override {
            size_t total = 0;
            size_t index = 0;
            size_t count = 0;
            if (!infinite) {
                U16 v = decode_u16(data,offset);
                count = v;
                // log_debug(std::format("Limited repeating section: found {} entries",v));

                total += 2;
                offset += 2;
            }

            while (offset < data.size()) {
                if (!infinite && index >= count) break;
                index += 1;
                for (BinaryFileSection *s : sub_sections) {
                    size_t size = s->read_from_buffer(obj,data,offset);

                    total += size;
                    offset += size;
                }
            }

            return total;
        }
        void write_to_buffer(void *obj,BYTEARRAY &data) override {
            size_t len = 0;
            size_t size = 0;

            void *list = write_callback(obj,&size,&len);
            // cbu::log_debug(std::format("Repeating at page {}",list));
            void *og = list;

            if (!infinite) {
                encode_u16(data,len);
            }
            if (!list) {
                for (size_t i = 0; i < len; i ++) {
                    for (auto s : sub_sections) {
                        s->write_to_buffer(obj,data);
                    }
                }
                write_del(og);
                return;
            }

            // cbu::log_debug(std::format("Repeating at len {}, size {}",len,size));
            for (size_t i = 0; i < len; i ++) {
                // log_debug(std::format("Repeating page {}",list));
                for (auto s : sub_sections) {
                    s->write_to_buffer(list,data);
                }
                list = (void*) ((char*) list + size);
            }
            // cbu::log_debug("Repeating done");
            write_del(og);
            // cbu::log_debug("Del done");
        }
    };
    class DataBinarySection : public BinaryFileSection {
    public:
        using ReadCB = func<void(void *obj,void *data)>;
        using WriteCB = func<void(void *obj,void *data)>;
        using FactoryCB = func<void *()>;
        using DestroyCB = func<void(void *factory)>;

        DataBinarySection(ReadCB r,FactoryCB f,DestroyCB ff,std::vector<BinaryFileSection*> sub) : BinaryFileSection(sub), write_callback(NULL), read_callback(r), factory(f), factory_free(ff) {};
        DataBinarySection(ReadCB r,FactoryCB f,DestroyCB ff,WriteCB w,std::vector<BinaryFileSection*> sub) : BinaryFileSection(sub), write_callback(w), read_callback(r), factory(f), factory_free(ff) {};

        WriteCB write_callback;
        ReadCB read_callback;
        FactoryCB factory;
        DestroyCB factory_free;
        bool sub_sections_enabled() override { return false; }
        size_t read_from_buffer(void *obj,BYTEARRAY &data,size_t offset) override {
            size_t size = 0;
            void *f = factory();
            for (BinaryFileSection *s : sub_sections) {
                size += s->read_from_buffer(f,data,offset + size);
            }
            read_callback(obj,f);
            factory_free(f);

            return size;
        }
        void write_to_buffer(void *obj,BYTEARRAY &data) override {
            if (write_callback) {
                void *f = factory();
                write_callback(obj,f);
                for (auto &s : sub_sections) {
                    s->write_to_buffer(f,data);
                }
                factory_free(f);

                return;
            }
            for (auto s : sub_sections) {
                s->write_to_buffer(obj,data);
            }
        }
    };

    class StringBinarySection : public BinaryFileSection {
    public:
        using WriteCB = func<string (void *obj)>;
        using ReadCB = func<void (void *obj,const char *value)>;

        StringBinarySection(ReadCB r,WriteCB w) : BinaryFileSection({}), read_callback(r), write_callback(w) {};

        ReadCB read_callback;
        WriteCB write_callback;
        size_t read_from_buffer(void *obj,BYTEARRAY &data,size_t offset) override {
            size_t len;
            std::string value = decode_string(data,offset,&len);
            read_callback(obj,value.c_str());

            return len;
        }
        void write_to_buffer(void *obj,BYTEARRAY &data) override {
            std::string str = write_callback(obj);

            encode_string(data,str);
        }
    };
    class BytearrayBinarySection : public BinaryFileSection {
    public:
        using WriteCB = func<BYTEARRAY (void *obj)>;
        using ReadCB = func<void (void *obj,BYTEARRAY value)>;

        BytearrayBinarySection(ReadCB r,WriteCB w) : BinaryFileSection({}), read_callback(r), write_callback(w) {};

        ReadCB read_callback;
        WriteCB write_callback;
        size_t read_from_buffer(void *obj,BYTEARRAY &data,size_t offset) override {
            size_t len;
            BYTEARRAY value = decode_bytearray(data,offset,&len);
            read_callback(obj,value);

            return len;
        }
        void write_to_buffer(void *obj,BYTEARRAY &data) override {
            BYTEARRAY bytes = write_callback(obj);
            encode_bytearray(data,bytes);
        }
    };
    class ColorBinarySection : public BinaryFileSection {
    public:
        using WriteCB = func<color_t (void *obj)>;
        using ReadCB = func<void (void *obj,color_t value)>;

        ColorBinarySection(ReadCB r,WriteCB w) : BinaryFileSection({}), read_callback(r), write_callback(w) {};

        ReadCB read_callback;
        WriteCB write_callback;
        size_t read_from_buffer(void *obj,BYTEARRAY &data,size_t offset) override {
            color_t value = decode_color(data,offset);
            read_callback(obj,value);

            return 16;
        }
        void write_to_buffer(void *obj,BYTEARRAY &data) override {
            color_t bytes = write_callback(obj);
            encode_color(data,bytes);
        }
    };
    template<typename num>
    class NumBinarySection : public BinaryFileSection {
    public:
        using WriteCB = func<num (void *obj)>;
        using ReadCB = func<void (void *obj,num value)>;

        NumBinarySection(ReadCB r,WriteCB w) : BinaryFileSection({}), read_callback(r), write_callback(w) {};

        ReadCB read_callback;
        WriteCB write_callback;
        size_t read_from_buffer(void *obj,BYTEARRAY &data,size_t offset) override {
            num value = decode_x<num>(data,offset);
            read_callback(obj,value);

            return sizeof(num);
        }
        void write_to_buffer(void *obj,BYTEARRAY &data) override {
            num i = write_callback(obj);

            encode_x<num>(data,i);
        }
    };
    using U8BinarySection = NumBinarySection<U8>;
    using U16BinarySection = NumBinarySection<U16>;
    using U32BinarySection = NumBinarySection<U32>;
    using U64BinarySection = NumBinarySection<U64>;
    using S8BinarySection = NumBinarySection<S8>;
    using S16BinarySection = NumBinarySection<S16>;
    using S32BinarySection = NumBinarySection<S32>;
    using S64BinarySection = NumBinarySection<S64>;

    using F32BinarySection = NumBinarySection<F32>;
    using F64BinarySection = NumBinarySection<F64>;

    class BinaryFileVersion {
    public:
        virtual ~BinaryFileVersion() = default;
        size_t offset = 0;
        inline void buffer_to_object_recurse(BYTEARRAY &bfr,void *obj,BinaryFileSection *s) {
            if (!s) return;
            offset += s->read_from_buffer(obj,bfr,offset);

            if (!s->sub_sections_enabled()) return;
            for (BinaryFileSection *n : s->sub_sections) {
                buffer_to_object_recurse(bfr,obj,n);
            }
        }
        inline void object_to_buffer_recurse(BYTEARRAY &bfr,void *obj,BinaryFileSection *s) {
            if (!s) return;
            s->write_to_buffer(obj,bfr);

            if (!s->sub_sections_enabled()) return;
            for (BinaryFileSection *n : s->sub_sections) {
                object_to_buffer_recurse(bfr,obj,n);
            }
        }

        virtual BinaryFileSection *get_sections() = 0;
    };
    enum class BinaryCompressionFormat : U8 {
        FORMAT_NONE = 0,
        FORMAT_GZ = 1,
        FORMAT_XZ_MID = 2,
        FORMAT_XZ_MAX = 3
    };
    class BinaryFileFormat {
    public:
        BinaryFileFormat(std::vector<BinaryFileVersion*> v,string e,
                         BinaryCompressionFormat file_compression = BinaryCompressionFormat::FORMAT_NONE
        ) : versions(v), latest_version(v.size() - 1), ext(cbu::StringName(e.to_uppercase())), file_compression(file_compression) {};
        ~BinaryFileFormat() {
            for (size_t i = 0; i < versions.size(); i ++) {
                delete versions[i];
            }
        }

        std::vector<BinaryFileVersion*> versions;
        U8 latest_version;
        // throws string on error
        inline void load_buffer_to_object(void *obj) {
            U8 version = decode_u8(obj_data,0);

            if (version > latest_version) version = 0;
            BinaryFileVersion *ver = versions[version];
            BinaryFileSection *sections = ver->get_sections();

            ver->offset = 1;
            if (!sections->data_is_valid(obj_data)) throw -1;
            ver->buffer_to_object_recurse(obj_data,obj,sections);

            delete sections;
        }
        inline void load_object_to_buffer(void *obj) {
            BinaryFileVersion *ver = versions[latest_version];
            BinaryFileSection *sections = ver->get_sections();

            obj_data.clear();
            encode_u8(obj_data,latest_version);

            ver->object_to_buffer_recurse(obj_data,obj,sections);

            delete sections;
        }
        inline int load_file_to_buffer(fpath fpath,SZ compression_buffer_size = 1024 * 1024) {
            BYTEARRAY stream;
            try {
                stream = require_file_binary_path(fpath);
            } catch (...) {
                return 1;
            }

            try {
                switch (file_compression) {
                    case cbu::BinaryCompressionFormat::FORMAT_NONE: {
                        obj_data = stream;

                        break;
                    }
                    case cbu::BinaryCompressionFormat::FORMAT_GZ: {
                        obj_data = compress::gz::decompress(stream,compression_buffer_size);

                        break;
                    }
                    case cbu::BinaryCompressionFormat::FORMAT_XZ_MID:
                    case cbu::BinaryCompressionFormat::FORMAT_XZ_MAX: {
                        obj_data = compress::xz::decompress(stream,compression_buffer_size);

                        break;
                    }
                }
            } catch (compress::error &err) {
                cbu::log_error(false,err.what());
                return 1;
            }

            return 0;
        }
        inline int save_buffer_to_file(fpath fpath) {
            BYTEARRAY stream{};

            try {
                switch (file_compression) {
                    case cbu::BinaryCompressionFormat::FORMAT_NONE: {
                        stream = obj_data;

                        break;
                    }
                    case cbu::BinaryCompressionFormat::FORMAT_GZ: {
                        stream = compress::gz::compress(obj_data);

                        break;
                    }
                    case cbu::BinaryCompressionFormat::FORMAT_XZ_MID: {
                        stream = compress::xz::compress(obj_data);

                        break;
                    }
                    case cbu::BinaryCompressionFormat::FORMAT_XZ_MAX: {
                        stream = compress::xz::compress(obj_data,9);

                        break;
                    }
                }
            } catch (compress::error &err) {
                cbu::log_error(false,err.what());
                return 1;
            }
            write_to_file_safe_binary(fpath,stream);

            return 0;
        }
        cbu::StringName ext;

        BYTEARRAY obj_data;

    private:
        BinaryCompressionFormat file_compression;
    };
}
