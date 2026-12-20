#pragma once

#include "base_types.hpp"
#include "base_string.hpp"
#include "find_config.hpp"
#include "logger.hpp"
#include <cstddef>
#include <cstdint>
#include <format>
#include <fstream>
#include <string>
#include <filesystem>
#include <vector>

#ifdef _WIN32
#include "windows.h"
#include <shlobj.h>
#include <fileapi.h>
#endif


namespace cbu {
    class fpath {
    public:
        fpath() {

        }
        fpath(string s) {
            p = std::string(s);
            copy = s;
        }
        fpath(std::filesystem::path p) {
            this->p = p;
            copy = p.string();
        }
        fpath(std::string str) {
            p = str;
            copy = str;
        }
        fpath(const char *c) {
            p = c;
            copy = c;
        }
        fpath operator/(const fpath &other) const {
            return p / other.p;
        }
        fpath &operator+=(const fpath &other) {
            p += other.p;
            copy = p.string();

            return *this;
        }
        bool operator==(const fpath &other) const {
            return p == other.p;
        }
        bool operator==(const string &other) const {
            return p == other;
        }
        bool operator==(const char *other) const {
            return p == string(other);
        }

        operator const std::filesystem::path&() const {
            return p;
        }
        operator const string&() const {
// #ifdef _WIN32
//             std::wstring ws = p.wstring(); // UTF-16 on Windows
//             if (ws.empty()) return {};
//
//             int needed = WideCharToMultiByte(CP_UTF8, 0,
//                                              ws.data(), (int)ws.size(),
//                                              nullptr, 0, nullptr, nullptr);
//             std::string out(needed, '\0');
//             WideCharToMultiByte(CP_UTF8, 0,
//                                 ws.data(), (int)ws.size(),
//                                 out.data(), needed, nullptr, nullptr);
//             return out;
// #else
//             return copy;
// #endif

            return copy;
        }

#ifdef _WIN32
        operator std::wstring() const {
            return p.wstring();
        }
#endif

        operator const std::string&() const {
            return copy;
        }
        operator const char *() const {
            return copy;
        }
        const char *c_str() const {
            return copy;
        }
        const string &to_string() const {
            return copy;
        }

        bool empty() const {
            return p.empty();
        }
        fpath parent_path() const {
            return p.parent_path();
        }
        fpath extension() const {
            return p.extension();
        }
        bool has_parent_path() const {
            return p.has_parent_path();
        }
        fpath filename() const {
            return p.filename();
        }
        fpath stem() const {
            return p.stem();
        }
        bool is_relative() const {
            return p.is_relative();
        }
        bool is_absolute() const {
            return p.is_absolute();
        }
        bool exists() const {
            return std::filesystem::exists(p);
        }

        fpath relative(fpath base) const {
            return std::filesystem::relative(p,base.p);
        }
        bool is_directory() const {
            return std::filesystem::is_directory(p);
        }
        bool is_file() const {
            return std::filesystem::is_regular_file(p);
        }

        const string &get_err() const {
            return latest_err;
        }

        inline bool read(string *out) {
            assert(out != NULL);
            std::ifstream file{p,std::ios::in};
            if (!file) return set_err(std::format("Failed to open file {}",copy));

            std::ostringstream ss;
            ss << file.rdbuf();
            *out = ss.str();
            return true;
        }
        inline bool read(vector<U8> *out) {
            std::ifstream file(p,std::ios::binary | std::ios::in);
            if (!file) return set_err(std::format("Failed to open file {}",copy));

            file.seekg(0, std::ios::end);
            std::streamsize size = file.tellg();
            if (size < 0) return set_err("Invalid stream size");
            file.seekg(0, std::ios::beg);

            std::vector<unsigned char> data(static_cast<size_t>(size));
            if (size > 0 && !file.read(reinterpret_cast<char*>(data.data()), size)) return set_err("File read failed");

            *out = data;
            return true;
        }

        inline bool write(string data) {
            if (has_parent_path()) {
                std::filesystem::create_directories(parent_path());
            }

            std::ofstream ofs{p, std::ios::binary | std::ios::trunc};
            if (!ofs) return set_err(std::format("Failed to open file {}",copy));
            ofs.write(std::string(data).data(), static_cast<std::streamsize>(data.size()));
            if (!ofs) return set_err("Write error");

            return true;
        }
        inline bool write(const vector<U8> &data) {
            if (has_parent_path()) {
                std::filesystem::create_directories(parent_path());
            }

            std::ofstream ofs(p, std::ios::binary | std::ios::out | std::ios::trunc);
            if (!ofs) return set_err(std::format("Failed to open file {}",copy));
            ofs.write(reinterpret_cast<const char*>(data.data()),
                      static_cast<std::streamsize>(data.size()));
            if (!ofs) return set_err("Write error");

            return true;
        }
    private:
        std::filesystem::path p;
        string copy;

        string latest_err;
        bool set_err(const string &err) {
            latest_err = err;
            return false;
        }
    };
}


using fpath = cbu::fpath;
using BYTEARRAY = std::vector<U8>;

template<>
struct std::formatter<fpath> {
    constexpr auto parse(std::format_parse_context& ctx) {
        return ctx.begin();
    }

    auto format(const fpath& f, std::format_context& ctx) const {
        return std::format_to(ctx.out(),"{}",std::string(f));
    }
};

template<>
struct std::hash<fpath> {
    size_t operator()(const fpath& p) const noexcept {
        return std::hash<stringname>{}(std::string(p));
    }
};

namespace cbu {
    #ifdef _WIN32
    inline fpath knownFolderPath(REFKNOWNFOLDERID folderId) {
        PWSTR rawPath = nullptr;
        const HRESULT hr = SHGetKnownFolderPath(folderId, KF_FLAG_DEFAULT, nullptr, &rawPath);
        if (FAILED(hr)) {
            throw std::runtime_error("Could not locate a Windows known folder");
        }

        fpath path(rawPath);
        CoTaskMemFree(rawPath);
        return path;
    }
    #endif
    inline fpath get_local_install_path(string name) {
        #ifdef _WIN32
        fpath localAppData = knownFolderPath(FOLDERID_LocalAppData);

        return localAppData / "Programs" / name;
        #else
        const char* home = std::getenv("HOME");
        if (!home || !*home) {
            throw std::runtime_error("HOME is not set");
        }

        fpath hpath{home};
        return hpath / "Applications" / name;
        #endif
    }
    inline fpath get_local_lnk_path() {
        #ifdef _WIN32
        return knownFolderPath(FOLDERID_Programs);
        #else

        const char* home = std::getenv("HOME");
        if (!home || !*home) {
            throw std::runtime_error("HOME is not set");
        }

        fpath hpath{home};
        return hpath / ".local/share/applications";
#endif
    }

    static fpath get_userdata_dir() {
        static const fpath k = []() -> fpath {
            #ifdef _WIN32
            wchar_t path[MAX_PATH];
            if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, path))) {
                fpath base(path);
                return base / CMP_NAME / APP_NAME;;
            }
            return fpath(std::getenv("APPDATA") ? std::getenv("APPDATA") : ".") / CMP_NAME / APP_NAME;;

            #elif defined(__APPLE__)
            const char* home = std::getenv("HOME");
            return (home ? fpath(home) : fpath(".")) / "Library" / "Application Support" / CMP_NAME / APP_NAME;

            #else
            const char* xdg = std::getenv("XDG_DATA_HOME");
            if (xdg && *xdg) return fpath(xdg) / CMP_NAME / APP_NAME;

            const char* home = std::getenv("HOME");
            return (home ? fpath(home) : fpath(".")) / ".local/share" / CMP_NAME / APP_NAME;
            #endif
        }();
        return k;
    }
    inline fpath exe_dir() {
        #if defined(_WIN32)
        wchar_t buf[MAX_PATH];
        DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
        return fpath(buf);
        #elif defined(__linux__)
        return std::filesystem::read_symlink("/proc/self/exe");
        #elif defined(__APPLE__)
        // Simple fallback if you don’t want full macOS code:
        // (tell me if you need the exact macOS implementation)
        return std::filesystem::current_path();
        #else
        return std::filesystem::current_path();
        #endif
    }
    inline fpath get_parent_dir() {
        fpath p = exe_dir();

        return p.parent_path();
    }
    inline fpath lang_path() {
        fpath p = get_parent_dir() / "lang";

        return p;
    }
    inline fpath get_user_path() {
        fpath p = get_userdata_dir();

        return p;
    }
    inline fpath cache_path()
    {
        const char* xdg = std::getenv("XDG_CACHE_HOME");
        if (xdg && *xdg) {
            return fpath(xdg) / CMP_NAME / APP_NAME;
        }
        const char* home = std::getenv("HOME");
        if (home && *home) {
            return fpath(home) / ".cache" / CMP_NAME / APP_NAME;;
        }

        cbu::log_error(true,"Cache path not found");
        return "";
    }
    inline fpath temp_path()
    {
        std::error_code ec;
        auto path = std::filesystem::temp_directory_path(ec);

        if (!ec) {
            return fpath(path.string()) / CMP_NAME / APP_NAME;
        }

        cbu::log_error(true, "Temporary path not found");
        return "";
    }

    inline void set_file_hidden(fpath path) {
#ifdef _WIN32
        SetFileAttributesA(path,FILE_ATTRIBUTE_HIDDEN);
#else
      // assume file already begins with a . to make it hidden
#endif
    }

    static fpath get_res_dir() {
        fpath p = get_parent_dir() / "resources";

        return p;
    }
    static fpath get_user_dir() {
        fpath p = get_userdata_dir();

        return p;
    }
    inline fpath resolve_path(string str) {
        fpath path;
        if (str.starts_with("res://")) {
            path = get_res_dir() / str.substr(6);
        }
        else if (str.starts_with("user://")) {
            path = get_user_dir() / str.substr(7);
        }
        else if (str.starts_with("cache://")) {
            path = cache_path() / str.substr(8);
        }
        else if (str.starts_with("tmp://")) {
            path = temp_path() / str.substr(6);
        }
        else path = str;

        return path;
    }
    inline std::string require_file_path(fpath path) {
        std::ifstream file{std::string(path),std::ios::in};
        if (!file) cbu::log_error(true,std::format("Failed to open {}",path));

        std::ostringstream ss;
        ss << file.rdbuf();
        return ss.str();
    }
    inline BYTEARRAY require_file_binary_path(fpath path) {
        std::ifstream file(std::string(path), std::ios::binary | std::ios::in);
        if (!file) cbu::log_error(true,std::format("Failed to open {}",path));

        file.seekg(0, std::ios::end);
        std::streamsize size = file.tellg();
        if (size < 0) cbu::log_error(true,std::format("Failed to read {}",path));
        file.seekg(0, std::ios::beg);

        std::vector<unsigned char> data(static_cast<size_t>(size));
        if (size > 0 && !file.read(reinterpret_cast<char*>(data.data()), size)) cbu::log_error(true,std::format("Failed to read {}",path));

        return data;
    }

    inline std::string require_file(const char *path) {
        return require_file_path(resolve_path(path));
    }
    inline BYTEARRAY require_file_binary(const char *path) {
        return require_file_binary_path(resolve_path(path));
    }
    inline void write_to_file_safe(fpath fpath,string data) {
        cbu::log_debug(std::format("Writing safe to file {}",fpath));
        if (fpath.has_parent_path()) {
            std::filesystem::create_directories(fpath.parent_path());
        }

        std::ofstream ofs{std::string(fpath), std::ios::binary | std::ios::trunc};
        ofs.write(std::string(data).data(), static_cast<std::streamsize>(data.size()));
    }
    inline void write_to_file_safe_binary(fpath fpath,BYTEARRAY &data) {
        cbu::log_debug(std::format("Writing safe to file {}",fpath));
        if (fpath.has_parent_path()) {
            std::filesystem::create_directories(fpath.parent_path());
        }

        std::ofstream ofs(std::string(fpath), std::ios::binary | std::ios::out | std::ios::trunc);
        ofs.write(reinterpret_cast<const char*>(data.data()),
                  static_cast<std::streamsize>(data.size()));
    }
    inline bool write_file_empty(fpath path) {
        std::ofstream file{std::string(path)};
        return file.good();
    }

    inline std::vector<fpath> iterate_dir(fpath dir) {
        std::vector<fpath> l;
        try {
            if (!std::filesystem::exists(dir)) return {};
            if (!std::filesystem::is_directory(dir)) return {};

            for (const auto& entry : std::filesystem::directory_iterator(dir)) {
                l.push_back(entry.path());
            }
            return l;
        } catch (std::filesystem::filesystem_error err) {
            return {};
        }
    }
    inline bool dir_is_empty(fpath dir) {
        for (auto &s : iterate_dir(dir)) {
            return false;
        }

        return true;
    }


    #ifdef EDITOR
    inline fpath get_editor_path() {
        return "/home";
    }
    #endif
    inline fpath get_exe_path() {
        return exe_dir();
    }
}



