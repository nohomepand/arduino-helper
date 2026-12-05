// require ESP-IDF
#pragma once

#if !__has_include("http_parser.h")
#warning("require ESP-IDF's http_parser.h")

#else
#include <http_parser.h>
#include <Arduino.h>
#include <IPAddress.h>
#include <cstdint>

#define HTTP_PARSER_HELPER_PORT_UNDEFINED (0)

/**
 * @brief ESP-IDF http-parserを使ってURLの主要な構成要素を取得する。
 *
 * 入出力にはArduino Stringを使います。parse()に失敗すると、それまでの解析結果は
 * clear()され、isValid()はfalseになります。
 */
class UrlParser {
public:
    /** @brief 未解析状態のパーサーを作る。 */
    UrlParser() = default;

    /** @brief C文字列を解析して初期化する。 */
    UrlParser(const char* url) {
        parse(String(url));
    }

    /** @brief Arduino Stringを解析して初期化する。 */
    UrlParser(const String& url) {
        parse(url);
    }

    /**
     * @brief URLを解析する。
     * @param url 解析するURL。
     * @param default_port URLにポートがない場合に設定するポート。既定値は HTTP_PARSER_HELPER_PORT_UNDEFINED。
     * @return URLを解析できた場合はtrue。
     * @note 呼び出し時に以前の解析結果を消去します。失敗時は無効状態になります。
     */
    bool parse(const String& url, const uint16_t default_port = HTTP_PARSER_HELPER_PORT_UNDEFINED) {
        clear();

        struct http_parser_url u;
        http_parser_url_init(&u);

        if (http_parser_parse_url(url.c_str(), url.length(), 0, &u) != 0) {
            return false;
        }

        _schema = extract(url, u, UF_SCHEMA);
        _host   = extract(url, u, UF_HOST);
        _port   = (u.field_set & (1 << UF_PORT)) ? u.port : default_port;
        _path   = extract(url, u, UF_PATH);

        // UserInfo の設定と user / pass 分割
        if (u.field_set & (1 << UF_USERINFO)) {
            const String userinfo = extract(url, u, UF_USERINFO);
            const int colon_pos = userinfo.indexOf(':');
            if (colon_pos >= 0) {
                _user = userinfo.substring(0, colon_pos);
                _pass = userinfo.substring(colon_pos + 1);
            } else {
                _user = userinfo;
            }
        }

        _is_valid = true;
        return true;
    }

    /** @brief 有効状態と解析結果を消去する。 */
    void clear() {
        _is_valid = false;
        _schema.clear();
        _user.clear();
        _pass.clear();
        _host.clear();
        _port = HTTP_PARSER_HELPER_PORT_UNDEFINED;
        _path.clear();
    }

    /** @brief 最後のparse()が成功しているかを返す。 */
    bool isValid() const { return _is_valid; }

    /** @brief URLのスキーマ（例: `https`）を返す。 */
    const String& schema() const { return _schema; }

    /** @brief UserInfoのユーザー名を返す。 */
    const String& user()   const { return _user; }

    /** @brief UserInfoのパスワードを返す。 */
    const String& pass()   const { return _pass; }

    /** @brief URLのホスト名を返す。 */
    const String& host()   const { return _host; }

    /** @brief URLのポート、またはparse()で指定した既定ポートを返す。 */
    uint16_t port()        const { return _port; }

    /** @brief URLのパスを先頭の`/`を含めて返す。 */
    const String& path()   const { return _path; }

    /** @brief path()から先頭の`/`を1つ除いた相対パスを返す。 */
    String relpath() const {
        if (!_path.isEmpty() && _path[0] == '/') {
            return _path.substring(1);
        }
        return _path;
    }

private:
    bool _is_valid = false;
    String _schema;
    String _user;
    String _pass;
    String _host;
    uint16_t _port = HTTP_PARSER_HELPER_PORT_UNDEFINED;
    String _path;

    static String extract(const String& url, const struct http_parser_url& u, enum http_parser_url_fields field) {
        if (u.field_set & (1 << field)) {
            const auto& data = u.field_data[field];
            return url.substring(data.off, data.off + data.len);
        }
        return "";
    }
};

/**
 * @brief hostまたはhost:port形式の文字列を分解する。
 *
 * コロンがない場合はdefault_portを使用します。ホストとポートの解析・検証が
 * 成功した場合に限り、指定された出力先を更新します。
 *
 * @param host_port ホスト名または`host:port`形式の文字列。
 * @param out_host ホスト名の出力先。nullptrなら出力しません。
 * @param out_port 1〜65535のポート番号の出力先。nullptrなら出力しません。
 * @param default_port ポート指定を省略した場合に使うポート番号。0は無効です。
 * @return ホストが空でなく、有効なポート番号を得られた場合はtrue。
 * @note 失敗時は出力先を変更しません。
 * @note ポートは10進数の数字のみを受け付けます。IPv6アドレス形式には対応しません。
 */
bool parse_host_port(const String& host_port, String* out_host, uint16_t* out_port, const uint16_t default_port = HTTP_PARSER_HELPER_PORT_UNDEFINED) {
    const int colonIdx = host_port.indexOf(':');
    String host;
    uint32_t port = default_port;

    if (colonIdx < 0) {
        host = host_port;
    } else {
        host = host_port.substring(0, colonIdx);
        const String portText = host_port.substring(colonIdx + 1);
        if (portText.isEmpty()) {
            port = default_port;
        } else {
            port = 0;
            for (std::size_t i = 0; i < portText.length(); ++i) {
                const char digit = portText.charAt(i);
                if (digit < '0' || digit > '9') {
                    return false;
                }
                port = port * 10 + static_cast<uint32_t>(digit - '0');
                if (port > 0xffff) {
                    return false;
                }
            }
        }
    }

    host.trim();
    if (host.isEmpty() || port == 0) {
        return false;
    }

    if (out_host != nullptr) {
        *out_host = host;
    }
    if (out_port != nullptr) {
        *out_port = static_cast<uint16_t>(port);
    }
    return true;
}

/**
 * @brief IPv4アドレスとCIDRプレフィックス長を解析する。
 *
 * `a.b.c.d`または`a.b.c.d/prefix`形式を解析し、要求された出力先へ
 * ホストアドレス、ネットマスク、ブロードキャストアドレス、プレフィックス長を設定します。
 * プレフィックス長を省略した場合は0として扱います。
 *
 * @param ip_net IPv4アドレス。任意で`/0`から`/32`のプレフィックス長を付けます。
 * @param out_hostip ホストIPv4アドレスの出力先。nullptrなら出力しません。
 * @param out_maskip プレフィックスから計算したネットマスクの出力先。nullptrなら出力しません。
 * @param out_bcastip ホストアドレスとネットマスクから計算したブロードキャストアドレスの出力先。
 *                    nullptrなら出力しません。
 * @param out_masklen プレフィックス長の出力先。nullptrなら出力しません。
 * @return IPアドレスとプレフィックス長を解析できた場合はtrue。それ以外はfalse。
 * @note 解析に失敗した場合、出力先は変更されません。
 * @note プレフィックス長はString::toInt()で変換されます。厳密な数値形式の検証は行いません。
 */
bool parse_ip_net(const String& ip_net, IPAddress* out_hostip = nullptr, IPAddress* out_maskip = nullptr, IPAddress* out_bcastip = nullptr, uint32_t* out_masklen = nullptr) {
    auto slashIdx = ip_net.indexOf('/');
    IPAddress localAndGatewayIP;
    int netmaskbitsLen = 0;

    if (slashIdx == -1) {
        if (!localAndGatewayIP.fromString(ip_net)) {
            return false;
        }
    } else {
        if (!localAndGatewayIP.fromString(ip_net.substring(0, slashIdx))) {
            return false;
        }
        // 1. slashIdx + 1 で '/' の次の文字から取得する
        String maskStr = ip_net.substring(slashIdx + 1);
        if (maskStr.length() == 0) {
            return false;
        }
        netmaskbitsLen = maskStr.toInt();
        // 3. 範囲外チェック（0〜32以外、または数値変換失敗時など）
        if (netmaskbitsLen < 0 || netmaskbitsLen > 32) {
            return false;
        }
    }

    if (out_hostip != nullptr)
        *out_hostip = localAndGatewayIP;
    if (out_masklen != nullptr)
        *out_masklen = netmaskbitsLen;

    uint32_t netmaskIPBits = netmaskbitsLen ? 0xffffffffUL << (32 - netmaskbitsLen) : 0UL;
    IPAddress netmask {
        (uint8_t) ((netmaskIPBits >> 24) & 0xff),
        (uint8_t) ((netmaskIPBits >> 16) & 0xff),
        (uint8_t) ((netmaskIPBits >> 8) & 0xff),
        (uint8_t) (netmaskIPBits & 0xff),
    };
    if (out_maskip != nullptr)
        *out_maskip = netmask;
    if (out_bcastip != nullptr)
        *out_bcastip = (uint32_t)localAndGatewayIP | ~(uint32_t)netmask;
    return true;
}

#endif
