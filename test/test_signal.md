# Signal handling --- 手動テスト

実施日: 2026-12-22

## 概要

`src/main.cpp` のシグナル登録処理を `signal()` から `sigaction()` に変更した。 SIGINT / SIGTERM では終了フラグを変更し、通常のイベントループを抜けてリソースを解放する。SIGPIPE は無視する。

## 事前準備

リポジトリのルートで実行する。

``` bash
make
./ircserv 6667 secret
```

必要に応じて別々のターミナルで Alice と Bob を接続する。

``` bash
nc -C 127.0.0.1 6667
```

Alice:

``` irc
PASS secret
NICK alice
USER alice * 0 :alice
JOIN #room
```

Bob:

``` irc
PASS secret
NICK bob
USER bob * 0 :bob
JOIN #room
```

## TEST 1: SIGINT

クライアント接続中にサーバ側のターミナルで Ctrl+C を押す。 終了直後に以下を実行する。

``` bash
echo $?
```

期待結果: サーバが終了し、終了ステータスが 0 になる。クライアントの TCP 接続も終了する（nc 自体は環境によってすぐ終了しない場合がある）。

## TEST 2: SIGPIPE

サーバを再起動し、別のターミナルで PID を確認する。

``` bash
pgrep -x ircserv
```

対象の PID を確認してから、以下の PID を実際の番号に置き換えて実行する。

``` bash
kill -PIPE PID
```

期待結果: サーバが終了しない。認証済みクライアントから `PING :hello` を送信すると PONG が返る。

## TEST 3: SIGTERM

稼働中のサーバの PID を確認して実行する。

``` bash
kill -TERM PID
```

サーバ側のターミナルで終了直後に実行する。

``` bash
echo $?
```

期待結果: サーバが終了し、終了ステータスが 0 になる。

## TEST 4: メモリリーク・fdリーク

Valgrind が利用可能な Linux 環境で実行する。既存のサーバは先に停止する。

``` bash
valgrind --leak-check=full --show-leak-kinds=all --track-fds=yes ./ircserv 6667 secret
```

Alice と Bob を接続し、チャンネルに参加させた状態でサーバ側の Ctrl+C を押す。

期待結果: 終了時のヒープ残存量が 0 bytes、メモリエラーが 0、サーバが生成したソケットの fd が残っていないこと。

### 実測結果（2026-12-22）

``` text
==123148== FILE DESCRIPTORS: 3 open (3 std) at exit.
==123148==
==123148== HEAP SUMMARY:
==123148==     in use at exit: 0 bytes in 0 blocks
==123148==   total heap usage: 261 allocs, 261 frees, 92,673 bytes allocated
==123148==
==123148== All heap blocks were freed -- no leaks are possible
==123148==
==123148== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
```

## TEST 5: 再起動

サーバ終了後、同じポートで起動する。

``` bash
./ircserv 6667 secret
```

期待結果: 正常に起動し、クライアントが接続できる。

## 検証結果と範囲

-   コンパイル成功。
-   SIGINT による終了と Valgrind の検証結果を確認済み。
-   SIGPIPE / SIGTERM の手動テストは実施者から成功報告あり（個別ログは未保存）。
-   SIGINT の終了コード、クライアント側の EOF、PING 応答、再起動については個別の実測ログを保存していないため、上記手順で再確認可能とする。
-   SIGPIPE の直接送信はシグナルの無視を確認するテストであり、実際の切断済みソケットへの send() 失敗経路の検証とは異なる。
-   Valgrind の結果は今回実行した経路に限る。
