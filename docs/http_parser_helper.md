# HTTP parser helpers

`http_parser_helper.hpp`は、URL解析とIPv4ネットワーク情報の取得を補助します。ESP-IDFの`http_parser.h`とArduinoの`String`、`IPAddress`を使用します。

## `UrlParser`

URLを解析し、スキーマ、UserInfo、ホスト、ポート、パスを取得します。コンストラクターはC文字列またはArduino `String`を受け取り、`parse()`はArduino `String`を受け取ります。

```cpp
#include "http_parser_helper.hpp"

UrlParser url("https://alice:secret@example.com:8443/docs/start");

if (url.isValid()) {
  Serial.println(url.schema());  // https
  Serial.println(url.user());    // alice
  Serial.println(url.pass());    // secret
  Serial.println(url.host());    // example.com
  Serial.println(url.port());    // 8443
  Serial.println(url.path());    // /docs/start
  Serial.println(url.relpath()); // docs/start
}
```

### コンストラクターと解析

- `UrlParser()`は未解析状態のオブジェクトを作ります。
- `UrlParser(const char*)`と`UrlParser(const String&)`は、渡されたURLを構築時に解析します。
- `parse(url, default_port)`はURLを解析します。URLにポートが含まれない場合は`default_port`を使い、既定値は`HTTP_PARSER_URL_PORT_UNDEFINED`（`0`）です。
- `parse()`は呼び出し時に以前の結果を消去します。解析成功時は`true`、失敗時は`false`を返し、失敗後は`isValid()`も`false`になります。
- `clear()`は解析結果と有効状態を消去します。

### 取得できる値

| メンバー | 説明 |
| --- | --- |
| `isValid()` | 直近の解析に成功しているかを返す。 |
| `schema()` | URLのスキーマ。 |
| `user()` / `pass()` | UserInfoのユーザー名とパスワード。UserInfoがない場合は空文字列。 |
| `host()` | URLのホスト名。 |
| `port()` | URLに明示されたポート、または`parse()`に渡した既定ポート。 |
| `path()` | URLのパス。先頭の`/`を含む。 |
| `relpath()` | パスの先頭にある`/`を1つ除いた文字列。 |

このクラスはクエリ文字列とフラグメントを個別のプロパティとして公開しません。取得プロパティはArduino `String`を返します（参照を返すプロパティでは、値は`UrlParser`オブジェクト内に保持されます）。

## `parse_host_port()`

ホスト名と任意のポート番号を分解します。ポートを省略した場合は、引数で指定した既定ポートを使います。

```cpp
#include "http_parser_helper.hpp"

String host;
uint16_t port;

if (parse_host_port("example.local:8080", &host, &port)) {
  Serial.println(host); // example.local
  Serial.println(port); // 8080
}

if (parse_host_port("example.local", &host, &port, 443)) {
  // host == "example.local", port == 443
}
```

### 入力形式・引数

| 引数 | 説明 |
| --- | --- |
| `host_port` | `host`または`host:port`形式。ホスト前後の空白は除去します。 |
| `out_host` | ホスト名の出力先。`nullptr`なら出力しません。 |
| `out_port` | ポート番号の出力先。`nullptr`なら出力しません。 |
| `default_port` | `host_port`にコロンがない場合のポート番号。既定値は`0`ですが、`0`は無効なので、その場合は解析に失敗します。 |

ポートは10進数の数字のみで、`1`から`65535`の範囲にしてください。空のホスト、空のポート、数字以外を含むポート、範囲外のポートは失敗します。失敗時は出力先を変更しません。IPv6アドレス形式には対応しません。

## `parse_ip_net()`

IPv4アドレスを解析し、必要に応じてネットマスク、ブロードキャストアドレス、CIDRプレフィックス長を出力します。

```cpp
#include "http_parser_helper.hpp"

IPAddress host;
IPAddress mask;
IPAddress broadcast;
uint32_t prefixLength;

if (parse_ip_net("192.168.1.25/24",
                 &host, &mask, &broadcast, &prefixLength)) {
  Serial.println(host);           // 192.168.1.25
  Serial.println(mask);           // 255.255.255.0
  Serial.println(broadcast);      // 192.168.1.255
  Serial.println(prefixLength);   // 24
}
```

### 入力形式

- `a.b.c.d` — IPv4アドレス。プレフィックス長を省略した場合は`0`（`/0`）として扱います。
- `a.b.c.d/prefix` — IPv4アドレスと、10進数のプレフィックス長。範囲は`0`から`32`です。

プレフィックス長からネットマスクを作り、ブロードキャストアドレスは`host | ~mask`で計算します。`/31`や`/32`も同じ計算式を使い、ネットワーク固有の例外処理はしません。

### 引数と戻り値

| 引数 | 説明 |
| --- | --- |
| `ip_net` | IPv4アドレス。任意で`/prefix`を付けます。 |
| `out_hostip` | ホストアドレスの出力先。`nullptr`なら出力しません。 |
| `out_maskip` | ネットマスクの出力先。`nullptr`なら出力しません。 |
| `out_bcastip` | ブロードキャストアドレスの出力先。`nullptr`なら出力しません。 |
| `out_masklen` | プレフィックス長の出力先。`nullptr`なら出力しません。 |

IPアドレスの解析に失敗した場合、またはプレフィックス長が空・範囲外の場合は`false`を返します。出力ポインターはそれぞれ独立して省略でき、すべて省略して解析の成否だけを調べることもできます。失敗時は出力先を書き換えません。

プレフィックス長はArduino `String::toInt()`で変換されます。入力は`/24`のような10進数で指定してください。この変換は厳密な形式検証ではありません。たとえば数字で始まらない文字列が`0`として扱われたり、数値の後ろにある余分な文字が無視されたりする可能性があります。厳密な入力検証が必要な場合は、この関数を呼び出す前に形式を確認してください。
