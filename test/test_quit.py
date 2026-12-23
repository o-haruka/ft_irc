#!/usr/bin/env python3
"""ft_irc QUIT 回帰テスト（Python 3 標準ライブラリのみ）。

先にテスト専用の ircserv を起動する:
    ./ircserv 6667 secret
    python3 test/test_quit.py
    python3 test/test_quit.py --port 6667 --password secret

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


class QuitTests(unittest.TestCase):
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

    def disconnect(self, client):
        # QUIT を送らず、TCP 接続そのものを閉じる。
        self.clients.remove(client)
        client.close()


    def quit_client(self, client, raw, reason, peers=()):
        expected = {
            client: [re.compile(re.escape(
                f"ERROR :Closing Link: {client.nick} ({reason})\r\n".encode()
            ))]
        }
        for peer in peers:
            expected[peer] = [self.event(client, "QUIT :" + reason)]
        client.send(raw)
        # ERROR の受信だけでなく TCP の EOF まで確認する。
        self.expect(expected, eof={client})
        self.clients.remove(client)
        client.close()

    def verify_departure(self, sender, departed):
        sender.send(f"PRIVMSG {departed.nick} :Are you there?")
        self.expect({sender: [self.numeric(sender, 401,
                      departed.nick + " :No such nick/channel")]})
        sender.send("PING :alive")
        self.expect({sender: [self.pong("alive")]})

    def test_01_quit_without_reason(self):
        """理由省略時の現行実装の文言と EOF。"""
        self.prepare_room()
        self.quit_client(self.alice, "QUIT", "Quit: ", [self.bob])

    def test_02_quit_with_reason(self):
        """空白を含む終了理由と他メンバーへの配送。"""
        self.prepare_room()
        self.quit_client(self.alice, "QUIT :I have to go !",
                         "Quit: I have to go !", [self.bob])

    def test_03_shared_channels_once(self):
        """複数の共通チャンネル、受信者ごとに一度、無関係な人には配送しない。"""
        a, b, c = self.alice, self.bob, self.charlie
        self.prepare_two_rooms()
        d = self.connect("d")
        self.join(d, self.second)
        self.join(c, "#other" + self.token)
        self.quit_client(a, "QUIT :Goodbye", "Quit: Goodbye", [b, d])
        self.verify_departure(b, a)

    def test_04_quit_without_shared_channels(self):
        """共通チャンネルがない場合は本人だけに ERROR。"""
        self.join(self.alice, self.room)
        self.join(self.bob, self.second)
        self.quit_client(self.alice, "QUIT :Goodbye", "Quit: Goodbye")

    def test_05_unexpected_disconnect(self):
        """TCP 切断でも QUIT 通知を1回だけ配送する。"""
        a, b = self.alice, self.bob
        self.prepare_two_rooms()
        self.disconnect(a)
        self.expect({b: [self.event(a, "QUIT :Remote host closed the connection")]})
        self.verify_departure(b, a)

    def test_06_membership_and_operator_cleanup(self):
        """退出後も両チャンネルが存続し、再接続時に古い権限を得ない。"""
        a, b = self.alice, self.bob
        self.prepare_two_rooms()
        self.quit_client(a, "QUIT :Goodbye", "Quit: Goodbye", [b])
        fresh = self.connect("a")  # 同じ nickname で登録できる。
        for room in (self.room, self.second):
            names = self.join(fresh, room)
            self.assertEqual(names, {fresh.nick, b.nick})
        self.expect()

    def test_07_last_member_quit(self):
        """最後の参加者の退出後、再作成したチャンネルでは最初の人が Operator。"""
        self.join(self.alice, self.room)
        self.quit_client(self.alice, "QUIT :Goodbye", "Quit: Goodbye")
        self.assertEqual(self.join(self.bob, self.room), {"@" + self.bob.nick})
        self.expect()

    def test_08_last_member_disconnect(self):
        """異常切断でも空チャンネルを削除。観測可能な再作成で確認。"""
        a, b = self.alice, self.bob
        self.prepare_room()
        # Bob が先に退出し、Alice が最後のメンバーになる。
        self.quit_client(b, "QUIT :Goodbye", "Quit: Goodbye", [a])
        # 半閉鎖でサーバ側の close (EOF) を待ち、処理順を同期する。
        a.sock.shutdown(socket.SHUT_WR)
        self.expect(eof={a})
        self.clients.remove(a)
        a.close()
        self.assertEqual(self.join(self.charlie, self.room), {"@" + self.charlie.nick})
        self.expect()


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
    suite = unittest.defaultTestLoader.loadTestsFromTestCase(QuitTests)
    result = unittest.TextTestRunner(verbosity=2).run(suite)
    failed = {str(getattr(case, "test_case", case))
              for case, _ in result.failures + result.errors}
    print(f"PASS={result.testsRun - len(failed) - len(result.skipped)} "
          f"FAIL={len(failed)} SKIP={len(result.skipped)}")
    return 0 if result.wasSuccessful() else 1


if __name__ == "__main__":
    sys.exit(main())
