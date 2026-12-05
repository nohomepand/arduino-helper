# RingBuffer

`RingBuffer<T>`は、生成時に指定した容量を持つFIFOバッファです。格納領域は生成時に確保し、要素オブジェクトは追加時に構築します。コピーはできませんが、ムーブできます。スレッドセーフではありません。

## 使用例

```cpp
#include <memory>
#include "ringbuffer.hpp"

RingBuffer<std::unique_ptr<int>> values(4);

void example() {
  values.emplace_back(new int(42));

  std::unique_ptr<int> value;
  if (values.pop_front(value)) {
    // valueが取り出したintの所有権を持つ
  }

  values.emplace_back(new int(7));
  values.purge(); // 格納中のunique_ptrと、その所有するintを破棄
}
```

`T`にはクラス型やスカラー型を指定できます。必要な型要件は使うAPIによって異なり、`push_back(const T&)`はコピー構築、`push_back(T&&)`はムーブ構築、`pop_front(out)`はムーブ代入を必要とします。`emplace_back()`で構築して`purge()`するだけなら、コピー不能な型も格納できます。生のC配列型は要素として使えないため、固定長配列には`std::array<uint8_t, 10>`などを使ってください。

## API

### `RingBuffer<T>(capacity)`

バッファを作成します。`capacity`は1以上でなければなりません。領域は一度確保され、要素の出し入れでは再確保しません。

### `push_back(value)`

値をコピーまたはムーブして末尾に追加します。満杯なら`false`を返し、バッファを変更しません。

### `emplace_back(args...)`

引数を転送して末尾に要素を直接構築します。満杯なら`false`を返します。要素の構築に失敗した場合、要素数とインデックスは更新されません。

### `pushes_back(in, len)`

`in`が指す初期化済みの`T`配列から、最大`len`要素をコピー構築して末尾へ追加します。空き容量が`len`より少ない場合は、空き分だけ追加します。戻り値は実際に追加した要素数です。`in`が`nullptr`または`len`が0なら何もせず、0を返します。

格納領域は未初期化メモリなので、各要素の生存期間を正しく開始するために要素ごとにコピー構築します。ここでは`memcpy`で格納先へ直接コピーしません。

`pushes_back(const std::vector<T>& in, len)` はvectorを値渡しせず、先頭から最大`len`要素を読み取ります。コピーは実際に追加できる要素だけに対して行われます。イテレーター範囲版 `pushes_back(begin, end)` は入力範囲の終端またはバッファ満杯まで処理します。

### `pop_front(out)`

先頭要素を`out`へムーブ代入し、バッファ内の要素を破棄します。空なら`false`、取り出せた場合は`true`を返します。

### `pops_front(out, len)`

最大`len`要素をFIFO順に、呼び出し側が用意した初期化済みの`T`配列`out`へ移します。格納数が`len`より少なければ、存在する分だけ取り出します。戻り値は実際に取り出した要素数です。`out`が`nullptr`、`len`が0、またはバッファが空なら0を返します。

`T`がtrivially copyableなら、リングの折り返しを考慮して最大2つの連続領域に分け、`memcpy`で出力配列へコピーします。その後、取り出したリング内要素の生存期間を終了します。その他の型では、要素ごとに出力先へムーブ代入してからリング内の要素を破棄します。したがって、`T`がtrivially copyableでない場合、`out`の各要素はムーブ代入可能でなければなりません。

`out`は`len`個以上の書き込み可能な`T`オブジェクトを保持する配列を指す必要があります。リングバッファ内部の領域と重なる出力先を渡してはいけません。

`pops_front(std::vector<T>& out, len)` は `out` の既存要素へ書き込みます。vectorはコピーも拡張もしないため、出力領域として使う要素を事前に `resize()` してください。処理数は `len`、`out.size()`、バッファ内要素数の最小値です。通常のvectorでは連続領域を使い、trivially copyableな型に対して既存の `memcpy` 経路を利用します。`std::vector<bool>` は特殊化されたvectorのためイテレーター経路を使います。イテレーター範囲版 `pops_front(begin, end)` は範囲の終端またはバッファが空になるまで取り出し、出力イテレーターへムーブ代入します。

```cpp
std::vector<int> input{1, 2, 3, 4};
RingBuffer<int> queue(3);

const std::size_t pushed = queue.pushes_back(input, input.size()); // 3

std::vector<int> output(queue.size());
const std::size_t popped = queue.pops_front(output, output.size()); // 3
```

### `size()` / `capacity()` / `operator bool()`

`size()`は現在の要素数、`capacity()`は最大要素数を返します。bool変換はバッファが空でない場合に`true`です。

### `purge()`

格納中の要素をすべて破棄して空にします。各要素のデストラクターが呼ばれ、要素が所有するリソースも解放されます。バッファ領域自体は保持し、再利用します。領域は`RingBuffer`の破棄時に解放されます。

### ムーブ

コピーコンストラクターとコピー代入は無効です。ムーブするとバッファ領域と格納中の要素の所有権が移り、移動元は容量・要素数ともに0になります。
