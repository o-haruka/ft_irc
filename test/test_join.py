import socket

HOST = "127.0.0.1"
PORT = 6667
PASSWORD = "secret"
CHANNEL = "#test512"

clients = []
expected_names = []

try:
    for i in range(20):
        # 30バイトのニックネームを生成
        nick = "user" + str(i).zfill(26)

        sock = socket.create_connection((HOST, PORT))
        clients.append(sock)
        sock.settimeout(5)

        reader = sock.makefile("rb")

        commands = (
            f"PASS {PASSWORD}\r\n"
            f"USER {nick} 0 * :{nick}\r\n"
            f"NICK {nick}\r\n"
            f"JOIN {CHANNEL}\r\n"
        )

        sock.sendall(commands.encode())

        expected_names.append(
            "@" + nick if i == 0 else nick
        )

        names = []
        reply_count = 0

        while True:
            line = reader.readline()

            if not line:
                raise RuntimeError("Connection closed")

            if b" 353 " in line:
                reply_count += 1

                print(f"353: {len(line)} bytes")
                print(line.decode().rstrip())

                assert len(line) <= 512, "512-byte limit exceeded"
                assert line.endswith(b"\r\n"), "Missing CRLF"

                names.extend(
                    line.decode().split(" :", 1)[1].split()
                )

            elif b" 366 " in line:
                break

        reader.close()

        assert sorted(names) == sorted(expected_names), \
            "Missing or duplicated nickname"

        print(f"[OK] Client {i + 1}: {len(names)} members")
        print(f"353 replies: {reply_count}\n")

    assert reply_count > 1, "353 was not split"

    print("ALL TESTS PASSED")

finally:
    for sock in clients:
        sock.close()