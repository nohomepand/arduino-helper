// require ESP-IDF
#pragma once

#if !__has_include("http_parser.h")
#warning("require ESP-IDF's http_parser.h")

#else
#include <string>
#include <string_view>
#include <cstdint>
#include <http_parser.h>

#define HTTP_PARSER_URL_PORT_UNDEFINED (0)

class UrlParser {
public:
    UrlParser() = default;
    explicit UrlParser(std::string_view url) { parse(url); }

    bool parse(std::string_view url, const uint16_t default_port = HTTP_PARSER_URL_PORT_UNDEFINED) {
        clear();

        struct http_parser_url u;
        http_parser_url_init(&u);

        if (http_parser_parse_url(url.data(), url.size(), 0, &u) != 0) {
            return false;
        }

        schema_ = extract(url, u, UF_SCHEMA);
        host_   = extract(url, u, UF_HOST);
        port_   = (u.field_set & (1 << UF_PORT)) ? u.port : default_port;
        path_   = extract(url, u, UF_PATH);

        // UserInfo の設定と user / pass 分割
        if (u.field_set & (1 << UF_USERINFO)) {
            std::string userinfo = extract(url, u, UF_USERINFO);
            size_t colon_pos = userinfo.find(':');
            if (colon_pos != std::string::npos) {
                user_ = userinfo.substr(0, colon_pos);
                pass_ = userinfo.substr(colon_pos + 1);
            } else {
                user_ = userinfo;
            }
        }

        is_valid_ = true;
        return true;
    }

    void clear() {
        is_valid_ = false;
        schema_.clear();
        user_.clear();
        pass_.clear();
        host_.clear();
        port_ = HTTP_PARSER_URL_PORT_UNDEFINED;
        path_.clear();
    }

    bool isValid() const { return is_valid_; }

    const std::string& schema() const { return schema_; }
    const std::string& user()   const { return user_; }
    const std::string& pass()   const { return pass_; }
    const std::string& host()   const { return host_; }
    uint16_t port()             const { return port_; }
    const std::string& path()   const { return path_; }

    std::string relpath() const {
        if (!path_.empty() && path_[0] == '/') {
            return path_.substr(1);
        }
        return path_;
    }

private:
    bool is_valid_ = false;
    std::string schema_;
    std::string user_;
    std::string pass_;
    std::string host_;
    uint16_t port_ = HTTP_PARSER_URL_PORT_UNDEFINED;
    std::string path_;

    static std::string extract(std::string_view url, const struct http_parser_url& u, enum http_parser_url_fields field) {
        if (u.field_set & (1 << field)) {
            return std::string(url.substr(u.field_data[field].off, u.field_data[field].len));
        }
        return "";
    }
};

#endif
