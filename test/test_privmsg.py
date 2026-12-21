#!/usr/bin/env python3
"""ft_irc PRIVMSG 回帰テスト（Python 3 標準ライブラリのみ）。

先にテスト専用の ircserv を起動する:
    ./ircserv 6667 secret
    python3 test/test_privmsg.py
    python3 test/test_privmsg.py --port 6667 --password secret

--edge-cases: 未確定の仕様について、現行コードの挙動を追加検証する。
--timeout: 応答待ちの最大秒数。--quiet: 誤配送・重複を監視する秒数。

サーバ本体は起動・停止・変更しない。テストごとに新しい接続と
固有の nickname/channel を使う。公開 IRC サーバでは実行しない。
"""
import argparse
import re
import select
import socket
import sys
import time
import unittest
import uuid

OPTIONS = None


class IRCClient:
    """TCP ストリームから CRLF 区切りの生の IRC 行を取り出す。"""

    def __init__(self, nick):
        self.nick = nick
        self.sock = socket.create_connection(
            (OPTIONS.host, OPTIONS.port), timeout=OPTIONS.timeout
        )
        self.buffer = bytearray()
        self.lines = []

    def send(self, command):
        self.sock.sendall(command.encode("ascii") + b"\r\n")

    def receive(self):
        data = self.sock.recv(65536)
        if not data:
            raise AssertionError(f"{self.nick}: server closed connection")
        self.buffer.extend(data)
        while b"\n" in self.buffer:
            pos = self.buffer.index(b"\n") + 1
            line = bytes(self.buffer[:pos])
            del self.buffer[:pos]
            if not line.endswith(b"\r\n"):
                raise AssertionError(f"{self.nick}: missing CRLF: {line!r}")
            if len(line) > 512:
                raise AssertionError(f"{self.nick}: IRC line is {len(line)} bytes")
            if line.startswith(b"PING "):
                self.sock.sendall(b"PONG " + line[5:])
            else:
                self.lines.append(line)

    def close(self):
        self.sock.close()


def pump(clients, timeout):
    """select() で読み取り可能な socket のみ recv() する。"""
    if not clients:
        return
    ready, _, _ = select.select([c.sock for c in clients], [], [], max(0, timeout))
    for client in clients:
        if client.sock in ready:
            client.receive()


def command(line):
    """prefix を除いたコマンド名または numeric を返す。"""
    fields = line[:-2].split(b" ", 2)
    return fields[1] if fields[0].startswith(b":") and len(fields) > 1 else fields[0]


def relevant(line):
    # JOIN/NAMES/MOTD などの非関連通知は配送の判定に混ぜない。
    code = command(line)
    return code == b"PRIVMSG" or (
        code != b"422" and code.isdigit() and code[:1] in (b"4", b"5")
    )  # 422 = 登録時の MOTD 不在通知


class PrivmsgTests(unittest.TestCase):
    def setUp(self):
        if "_optional_" in self._testMethodName and not OPTIONS.edge_cases:
            self.skipTest("未確定仕様: --edge-cases で現行挙動を検証")
        self.clients = []
        self.token = uuid.uuid4().hex[:8]
        self.addCleanup(self.close_all)
        self.alice = self.connect("a")
        self.bob = self.connect("b")
        self.charlie = self.connect("c")
        self.room = "#r" + self.token
        self.second = "#s" + self.token

    def close_all(self):
        for client in self.clients:
            client.close()

    def connect(self, name, registered=True):
        client = IRCClient(name + self.token)
        self.clients.append(client)
        if registered:
            client.send("PASS " + OPTIONS.password)
            client.send("NICK " + client.nick)
            client.send(f"USER {client.nick} 0 * :{client.nick}")
            self.wait_line(client, b"001")
        return client

    def wait_line(self, client, code):
        deadline = time.monotonic() + OPTIONS.timeout
        while True:
            for i, line in enumerate(client.lines):
                if command(line) == code:
                    return client.lines.pop(i)
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                self.fail(f"{client.nick}: missing {code!r}; received {client.lines!r}")
            pump(self.clients, remaining)

    def join(self, client, channel):
        client.send("JOIN " + channel)
        self.wait_line(client, b"366")

    def prepare_room(self, third=False):
        self.join(self.alice, self.room)
        self.join(self.bob, self.room)
        if third:
            self.join(self.charlie, self.room)

    def numeric(self, client, code, body):
        # 実装で採用した Numeric Reply 文言を厳密に検証する。
        return re.compile(
            rb":[^ ]+ " + str(code).encode() + b" " +
            re.escape(client.nick.encode()) +
            b" " + re.escape(body.encode()) + rb"\r\n"
        )

    def unregistered_numeric(self):
        return re.compile(rb":[^ ]+ 451 \* :You have not registered\r\n")

    def msg(self, sender, target, body):
        # host は接続環境によって異なるため固定しない。
        return re.compile(
            rb":" + re.escape(sender.nick.encode()) +
            rb"![^ @]+@[^ ]+ PRIVMSG " +
            re.escape(target.encode()) + b" :" +
            re.escape(body.encode()) + rb"\r\n"
        )

    def expect(self, expected=None, quiet=None):
        """全接続の受信内容・順序・件数を検証し、誤配送も検出する。

        expected は {IRCClient: [正規表現, ...]}。
        指定されなかった Client には PRIVMSG / エラーが届かないこと。
        戻り値は観測した生の行（境界値テストで利用）。
        """
        expected = expected or {}
        quiet = OPTIONS.quiet if quiet is None else quiet
        observed = {client: [] for client in self.clients}
        deadline = time.monotonic() + OPTIONS.timeout

        def consume():
            for client in self.clients:
                for line in client.lines:
                    if not relevant(line):
                        continue
                    index = len(observed[client])
                    wanted = expected.get(client, [])
                    if index >= len(wanted):
                        self.fail(f"{client.nick}: unexpected line {line!r}")
                    if not wanted[index].fullmatch(line):
                        self.fail(
                            f"{client.nick}: expected {wanted[index].pattern!r}, "
                            f"got {line!r}"
                        )
                    observed[client].append(line)
                client.lines.clear()

        while True:
            consume()
            if all(len(observed[c]) == len(expected.get(c, [])) for c in self.clients):
                break
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                self.fail(f"missing replies: {[(c.nick, len(observed[c]), len(expected.get(c, []))) for c in self.clients]}")
            pump(self.clients, remaining)

        # 期待した最後の行が来た後も監視し、重複や遅れた誤配送を検出。
        end = time.monotonic() + quiet
        while time.monotonic() < end:
            pump(self.clients, end - time.monotonic())
            consume()
        return observed

    def test_01_numeric_replies(self):
        a, b = self.alice, self.bob
        missing = "ghost" + self.token
        unknown = "#missing" + self.token
        cases = [
            ("PRIVMSG", 411, ":No recipient given (PRIVMSG)"),
            (f"PRIVMSG {b.nick}", 412, ":No text to send"),
            (f"PRIVMSG {b.nick} :", 412, ":No text to send"),
            (f"PRIVMSG {missing} :Hello", 401, f"{missing} :No such nick/channel"),
            (f"PRIVMSG {unknown} :Hello", 401, f"{unknown} :No such nick/channel"),
        ]
        for cmd, code, body in cases:
            with self.subTest(command=cmd):
                a.send(cmd)
                self.expect({a: [self.numeric(a, code, body)]})

    def test_02_private_messages(self):
        a, b = self.alice, self.bob
        cases = [
            (b.nick, ":Hello Bob", b, "Hello Bob"),
            (b.nick, ":Hello Bob How are you?", b, "Hello Bob How are you?"),
            (b.nick, "Hello", b, "Hello"),
            (b.nick.upper(), ":Case test", b, "Case test"),
            (a.nick, ":Hello myself", a, "Hello myself"),
            (b.nick, ":Time is 12:20", b, "Time is 12:20"),
        ]
        for target, raw_text, receiver, body in cases:
            with self.subTest(target=target, body=body):
                a.send(f"PRIVMSG {target} {raw_text}")
                self.expect({receiver: [self.msg(a, receiver.nick, body)]})

    def test_03_channel_messages(self):
        a, b, c = self.alice, self.bob, self.charlie
        self.prepare_room()
        c.send(f"PRIVMSG {self.room} :Outside")
        self.expect({c: [self.numeric(c, 404, self.room + " :Cannot send to nick/channel")]})
        a.send(f"PRIVMSG {self.room} :Operator")
        self.expect({b: [self.msg(a, self.room, "Operator")]})
        b.send(f"PRIVMSG {self.room} :Member")
        self.expect({a: [self.msg(b, self.room, "Member")]})
        a.send(f"PRIVMSG {self.room.upper()} :Case test")
        self.expect({b: [self.msg(a, self.room, "Case test")]})
        self.join(c, self.room)
        a.send(f"PRIVMSG {self.room} :All")
        self.expect({b: [self.msg(a, self.room, "All")],
                     c: [self.msg(a, self.room, "All")]})
        alone = "#alone" + self.token
        self.join(a, alone)
        a.send(f"PRIVMSG {alone} :Nobody here")
        self.expect()

    def test_04_multiple_targets(self):
        a, b, c = self.alice, self.bob, self.charlie
        self.prepare_room(third=True)
        self.join(a, self.second)
        self.join(b, self.second)
        a.send(f"PRIVMSG {b.nick},{c.nick} :Both")
        self.expect({b: [self.msg(a, b.nick, "Both")],
                     c: [self.msg(a, c.nick, "Both")]})
        a.send(f"PRIVMSG {self.room},{self.second} :Channels")
        self.expect({b: [self.msg(a, self.room, "Channels"),
                         self.msg(a, self.second, "Channels")],
                     c: [self.msg(a, self.room, "Channels")]})
        a.send(f"PRIVMSG {b.nick},{self.room} :Mixed")
        self.expect({b: [self.msg(a, b.nick, "Mixed"), self.msg(a, self.room, "Mixed")],
                     c: [self.msg(a, self.room, "Mixed")]})
        ghost = "ghost" + self.token
        missing = "#missing" + self.token
        a.send(f"PRIVMSG {ghost},{b.nick},{missing},{c.nick} :Partial")
        self.expect({a: [self.numeric(a, 401, ghost + " :No such nick/channel"),
                         self.numeric(a, 401, missing + " :No such nick/channel")],
                     b: [self.msg(a, b.nick, "Partial")],
                     c: [self.msg(a, c.nick, "Partial")]})
        c.send(f"PRIVMSG {self.second},{b.nick},{self.room} :Permission")
        self.expect({c: [self.numeric(c, 404, self.second + " :Cannot send to nick/channel")],
                     a: [self.msg(c, self.room, "Permission")],
                     b: [self.msg(c, b.nick, "Permission"),
                         self.msg(c, self.room, "Permission")]})

    def test_05_registration_boundary(self):
        a, b = self.alice, self.bob
        d = self.connect("d", registered=False)
        d.send(f"PRIVMSG {b.nick} :Unauthorized")
        self.expect({d: [self.unregistered_numeric()]})
        d.send("PASS " + OPTIONS.password)
        d.send("NICK " + d.nick)
        # NICK の処理が終わってから alice から送るための同期。
        d.send("PING :registration-check")
        self.wait_line(d, b"451")
        a.send(f"PRIVMSG {d.nick} :Before registration")
        self.expect({a: [self.numeric(a, 401, d.nick + " :No such nick/channel")]})
        d.send(f"USER {d.nick} 0 * :{d.nick}")
        self.wait_line(d, b"001")
        a.send(f"PRIVMSG {d.nick} :After registration")
        self.expect({d: [self.msg(a, d.nick, "After registration")]})
        d.sock.shutdown(socket.SHUT_RDWR)
        self.clients.remove(d)
        d.close()
        # TCP close の処理を待つ（別接続間の処理順序は保証されない）。
        self.expect(quiet=max(OPTIONS.quiet, 0.5))
        a.send(f"PRIVMSG {d.nick} :After disconnect")
        self.expect({a: [self.numeric(a, 401, d.nick + " :No such nick/channel")]})

    def test_06_length_and_crlf(self):
        a, b = self.alice, self.bob
        a.send(f"PRIVMSG {b.nick} :Probe")
        probe = self.expect({b: [self.msg(a, b.nick, "Probe")]})[b][0]
        header = probe[:-len(b"Probe\r\n")]
        limit = 512 - len(header) - 2
        self.assertGreater(limit, 5)
        for size in (limit - 1, limit, limit + 1):
            with self.subTest(body_bytes=size):
                body = "A" * (size - 1) + "Z"
                a.send(f"PRIVMSG {b.nick} :{body}")
                want = body[:limit]
                result = self.expect({b: [self.msg(a, b.nick, want)]})[b][0]
                self.assertEqual(result, header + want.encode() + b"\r\n")
                self.assertEqual(len(result), min(512, len(header) + size + 2))
        a.send(f"PRIVMSG {b.nick} :Still working?")
        self.expect({b: [self.msg(a, b.nick, "Still working?")]})

    def test_07_fragmented_command(self):
        a, b = self.alice, self.bob
        for chunk in (b"PRIV", ("MSG " + b.nick + " :Hello").encode(), b" Bob\r"):
            a.sock.sendall(chunk)
            self.expect()  # CRLF 未完成段階では配送・エラーが発生しないこと。
        a.sock.sendall(b"\n")
        self.expect({b: [self.msg(a, b.nick, "Hello Bob")]})

    def test_08_batch_commands(self):
        a, b = self.alice, self.bob
        bodies = [f"Message {i}" for i in range(1, 6)]
        a.sock.sendall("".join(f"PRIVMSG {b.nick} :{s}\r\n" for s in bodies).encode())
        self.expect({b: [self.msg(a, b.nick, s) for s in bodies]})

    def test_09_optional_empty_targets(self):
        a, b, c = self.alice, self.bob, self.charlie
        a.send(f"PRIVMSG {b.nick},,{c.nick} :Empty element")
        self.expect({b: [self.msg(a, b.nick, "Empty element")],
                     c: [self.msg(a, c.nick, "Empty element")]})
        a.send("PRIVMSG ,,, :All empty")
        self.expect()  # 現行コードは全空要素を黙ってスキップ。

    def test_10_optional_duplicate_targets(self):
        a, b = self.alice, self.bob
        a.send(f"PRIVMSG {b.nick},{b.nick.upper()},{b.nick} :Duplicate")
        self.expect({b: [self.msg(a, b.nick, "Duplicate")] * 3})
        self.prepare_room()
        a.send(f"PRIVMSG {self.room},{self.room.upper()},{self.room} :Duplicate")
        self.expect({b: [self.msg(a, self.room, "Duplicate")] * 3})


def main():
    global OPTIONS
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--host", default="127.0.0.1", choices=["127.0.0.1", "localhost", "::1"])
    parser.add_argument("--port", type=int, default=6667)
    parser.add_argument("--password", default="secret")
    parser.add_argument("--timeout", type=float, default=3.0)
    parser.add_argument("--quiet", type=float, default=0.25)
    parser.add_argument("--edge-cases", action="store_true")
    OPTIONS = parser.parse_args()
    if OPTIONS.timeout <= 0 or OPTIONS.quiet <= 0:
        parser.error("--timeout and --quiet must be positive")
    suite = unittest.defaultTestLoader.loadTestsFromTestCase(PrivmsgTests)
    result = unittest.TextTestRunner(verbosity=2).run(suite)
    failed = {str(getattr(case, "test_case", case))
              for case, _ in result.failures + result.errors}
    print(f"PASS={result.testsRun - len(failed) - len(result.skipped)} "
          f"FAIL={len(failed)} SKIP={len(result.skipped)}")
    return 0 if result.wasSuccessful() else 1


if __name__ == "__main__":
    sys.exit(main())
