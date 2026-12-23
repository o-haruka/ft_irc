#!/usr/bin/env python3
"""ft_irc NICK 回帰テスト（Python 3 標準ライブラリのみ）。

先にテスト専用の ircserv を起動する:
    ./ircserv 6667 secret
    python3 test/test_nick.py
    python3 test/test_nick.py --port 6667 --password secret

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
        self.username = nick
        self.eof = False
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
            if self.buffer:
                raise AssertionError(f"{self.nick}: incomplete line at EOF: {self.buffer!r}")
            self.eof = True
            return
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
        self.eof = True


def pump(clients, timeout):
    """select() で読み取り可能な socket のみ recv() する。"""
    clients = [c for c in clients if not c.eof]
    if not clients:
        time.sleep(max(0, timeout))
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
    return code in (b"QUIT", b"NICK", b"ERROR", b"PRIVMSG", b"PONG", b"KICK") or (
        code != b"422" and code.isdigit() and code[:1] in (b"4", b"5")
    )  # 422 = 登録時の MOTD 不在通知


class NickTests(unittest.TestCase):
    def setUp(self):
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
            if client.eof:
                self.fail(f"{client.nick}: EOF before {code!r}")
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                self.fail(f"{client.nick}: missing {code!r}; received {client.lines!r}")
            pump(self.clients, remaining)

    def join(self, client, channel):
        client.send("JOIN " + channel)
        end = self.wait_line(client, b"366")
        self.assertEqual(end.split(b" ", 4)[3], channel.encode())
        # 353 の分割にも対応し、該当チャンネルの NAMES を集める。
        names = set()
        for line in client.lines:
            if command(line) == b"353":
                fields = line[:-2].split(b" ", 5)
                if len(fields) == 6 and fields[4] == channel.encode():
                    names.update(fields[5].lstrip(b":").decode("ascii").split())
        return names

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

    def event(self, sender, body):
        # nickname と username は厳密に照合し、host のみ環境依存を許容。
        return re.compile(
            rb":" + re.escape(sender.nick.encode()) +
            rb"!" + re.escape(sender.username.encode()) + rb"@[^ ]+ " +
            re.escape(body.encode()) + rb"\r\n"
        )

    def pong(self, token):
        return re.compile(rb":[^ ]+ PONG [^ ]+ :" +
                          re.escape(token.encode()) + rb"\r\n")

    def expect(self, expected=None, quiet=None, eof=()):
        """全接続の受信内容・順序・件数を検証し、誤配送も検出する。

        expected は {IRCClient: [正規表現, ...]}。
        指定されなかった Client には対象通知やエラーが届かないこと。
        eof は正常に切断されるべき Client の集合。
        """
        expected = expected or {}
        eof = set(eof)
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
                if client.eof and client not in eof:
                    self.fail(f"{client.nick}: unexpected EOF")

        while True:
            consume()
            if (all(len(observed[c]) == len(expected.get(c, [])) for c in self.clients)
                    and all(c.eof for c in eof)):
                break
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                self.fail(f"missing replies: {[(c.nick, len(observed[c]), len(expected.get(c, []))) for c in self.clients]}; missing EOF: {[c.nick for c in eof if not c.eof]}")
            pump(self.clients, remaining)

        # 期待した最後の行が来た後も監視し、重複や遅れた誤配送を検出。
        end = time.monotonic() + quiet
        while time.monotonic() < end:
            pump(self.clients, end - time.monotonic())
            consume()
        return observed

    def prepare_two_rooms(self):
        self.prepare_room()
        self.join(self.alice, self.second)
        self.join(self.bob, self.second)

    def change_nick(self, client, new_nick, peers=()):
        expected = {c: [self.event(client, "NICK :" + new_nick)]
                    for c in (client, *peers)}
        client.send("NICK " + new_nick)
        self.expect(expected)
        # username はそのまま。今後の照合には変更後の nick を使用する。
        client.nick = new_nick

    def test_01_initial_registration(self):
        """初回 NICK は変更通知を発生させない。001 は setUp で確認済み。"""
        self.expect()

    def test_02_nick_without_channels(self):
        self.change_nick(self.alice, "new" + self.token)

    def test_03_shared_channel(self):
        self.prepare_room()
        self.change_nick(self.alice, "new" + self.token, [self.bob])

    def test_04_shared_channels_once(self):
        """2チャンネルを共有しても受信者ごとに一度だけ配送。"""
        self.prepare_two_rooms()
        self.join(self.charlie, "#other" + self.token)
        self.change_nick(self.alice, "new" + self.token, [self.bob])

    def test_05_union_of_recipients(self):
        """Bob と Charlie が別々の共通チャンネルに所属。"""
        self.prepare_two_rooms()
        third = "#third" + self.token
        self.join(self.charlie, third)
        self.join(self.alice, third)
        self.change_nick(self.bob, "bob-" + self.token, [self.alice])
        self.change_nick(self.alice, "alice-" + self.token,
                         [self.bob, self.charlie])

    def test_06_privmsg_after_change(self):
        a, b = self.alice, self.bob
        self.prepare_room()
        old = a.nick
        self.change_nick(a, "new" + self.token, [b])
        # 変更後の nickname で検索・配送できる。
        b.send(f"PRIVMSG {a.nick} :hello")
        self.expect({a: [self.event(b, f"PRIVMSG {a.nick} :hello")]})
        b.send(f"PRIVMSG {old} :hello")
        self.expect({b: [self.numeric(b, 401, old + " :No such nick/channel")]})
        # 発信する場合も新 nickname と不変の username を使う。
        a.send(f"PRIVMSG {b.nick} :reply")
        self.expect({b: [self.event(a, f"PRIVMSG {b.nick} :reply")]})

    def test_07_duplicate_nickname(self):
        a, b = self.alice, self.bob
        self.prepare_room()
        self.change_nick(a, "new" + self.token, [b])
        for target in (a.nick, a.nick.upper()):
            with self.subTest(target=target):
                b.send("NICK " + target)
                self.expect({b: [self.numeric(b, 433,
                              target + " :Nickname is already in use")]})
        # 拒否後も Bob の nickname は変わらない。
        b.send(f"PRIVMSG {a.nick} :still Bob")
        self.expect({a: [self.event(b, f"PRIVMSG {a.nick} :still Bob")]})

    def test_08_identical_nickname(self):
        a = self.alice
        self.prepare_two_rooms()
        a.send("NICK " + a.nick)
        # 同一 TCP ストリームの PING を同期点にする。
        a.send("PING :nick-check")
        self.expect({a: [self.pong("nick-check")]})

    def test_09_case_only_change(self):
        a, b = self.alice, self.bob
        self.prepare_room()
        self.change_nick(a, a.nick.upper(), [b])

    def test_10_operator_preserved(self):
        a, b = self.alice, self.bob
        self.prepare_room()
        self.change_nick(a, "new" + self.token, [b])
        self.change_nick(a, a.nick.upper(), [b])
        kick = self.event(a, f"KICK {self.room} {b.nick} :test")
        a.send(f"KICK {self.room} {b.nick} :test")
        self.expect({a: [kick], b: [kick]})

    def test_11_nickname_validation(self):
        a = self.alice
        self.prepare_room()
        # 既存の入力検証がチャンネル連携の追加で壊れていない。
        a.send("NICK")
        self.expect({a: [self.numeric(a, 431, ":No nickname given")]})
        for invalid in ("#room", "1bad", "a" * 31):
            with self.subTest(nick=invalid):
                a.send("NICK " + invalid)
                self.expect({a: [self.numeric(a, 432,
                              invalid + " :Erroneus nickname")]})
        self.change_nick(a, "valid" + self.token, [self.bob])


def main():
    global OPTIONS
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--host", default="127.0.0.1", choices=["127.0.0.1", "localhost", "::1"])
    parser.add_argument("--port", type=int, default=6667)
    parser.add_argument("--password", default="secret")
    parser.add_argument("--timeout", type=float, default=3.0)
    parser.add_argument("--quiet", type=float, default=0.25)
    OPTIONS = parser.parse_args()
    if not 1 <= OPTIONS.port <= 65535:
        parser.error("--port must be in 1..65535")
    if OPTIONS.timeout <= 0 or OPTIONS.quiet <= 0:
        parser.error("--timeout and --quiet must be positive")
    suite = unittest.defaultTestLoader.loadTestsFromTestCase(NickTests)
    result = unittest.TextTestRunner(verbosity=2).run(suite)
    failed = {str(getattr(case, "test_case", case))
              for case, _ in result.failures + result.errors}
    print(f"PASS={result.testsRun - len(failed) - len(result.skipped)} "
          f"FAIL={len(failed)} SKIP={len(result.skipped)}")
    return 0 if result.wasSuccessful() else 1


if __name__ == "__main__":
    sys.exit(main())
