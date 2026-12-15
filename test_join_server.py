import concurrent.futures
import pathlib
import socket
import subprocess
import sys
import time
import unittest


BINARY = str(pathlib.Path(sys.argv.pop(1)).resolve())


class Client:
    def __init__(self, port, host="127.0.0.1"):
        self.socket = socket.create_connection((host, port), timeout=3)
        self.stream = self.socket.makefile("rb")

    def close(self):
        self.stream.close()
        self.socket.close()

    def response(self):
        lines = []
        while True:
            line = self.stream.readline()
            if not line:
                raise AssertionError("Server closed connection before response")
            lines.append(line.decode())
            if line == b"OK\n" or line.startswith(b"ERR "):
                return "".join(lines)

    def command(self, command):
        self.socket.sendall((command + "\n").encode())
        return self.response()


class JoinServerTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            cls.port = probe.getsockname()[1]
        cls.server = subprocess.Popen([BINARY, str(cls.port)],
                                      stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        cls.addClassCleanup(cls.stop_server)
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            if cls.server.poll() is not None:
                raise AssertionError(cls.server.communicate()[1].decode())
            try:
                with socket.create_connection(("127.0.0.1", cls.port), timeout=0.1):
                    return
            except OSError:
                time.sleep(0.02)
        raise AssertionError("Server did not start")

    @classmethod
    def stop_server(cls):
        cls.server.terminate()
        try:
            output, errors = cls.server.communicate(timeout=5)
        except subprocess.TimeoutExpired:
            cls.server.kill()
            cls.server.communicate()
            raise AssertionError("Server did not stop")
        if cls.server.returncode != 0 or output or errors:
            raise AssertionError((cls.server.returncode, output, errors))

    def client(self, host="127.0.0.1"):
        client = Client(self.port, host)
        self.addCleanup(client.close)
        return client

    def setUp(self):
        self.connection = self.client()
        self.assertEqual(self.connection.command("TRUNCATE A"), "OK\n")
        self.assertEqual(self.connection.command("TRUNCATE B"), "OK\n")

    def test_example(self):
        a = ["lean", "sweater", "frank", "violation", "quality", "precision"]
        b = ["proposal", "example", "lake", "flour", "wonder", "selection"]
        for i, name in enumerate(a):
            self.assertEqual(self.connection.command(f"INSERT A {i} {name}"), "OK\n")
        self.assertEqual(self.connection.command("INSERT A 0 understand"), "ERR duplicate 0\n")
        for i, name in enumerate(b, 3):
            self.assertEqual(self.connection.command(f"INSERT B {i} {name}"), "OK\n")
        self.assertEqual(self.connection.command("INTERSECTION"),
                         "3,violation,proposal\n4,quality,example\n5,precision,lake\nOK\n")
        self.assertEqual(self.connection.command("SYMMETRIC_DIFFERENCE"),
                         "0,lean,\n1,sweater,\n2,frank,\n6,,flour\n7,,wonder\n8,,selection\nOK\n")

    def test_empty_truncate_and_signed_ids(self):
        self.assertEqual(self.connection.command("INTERSECTION"), "OK\n")
        self.assertEqual(self.connection.command("SYMMETRIC_DIFFERENCE"), "OK\n")
        for table, key, name in [("A", 10, "ten"), ("A", -3, "minus"),
                                 ("B", -3, "other"), ("B", -2147483648, "min"),
                                 ("A", 2147483647, "max")]:
            self.assertEqual(self.connection.command(f"INSERT {table} {key} {name}"), "OK\n")
        self.assertEqual(self.connection.command("INTERSECTION"), "-3,minus,other\nOK\n")
        self.assertEqual(self.connection.command("SYMMETRIC_DIFFERENCE"),
                         "-2147483648,,min\n10,ten,\n2147483647,max,\nOK\n")
        self.assertEqual(self.connection.command("TRUNCATE A"), "OK\n")
        self.assertEqual(self.connection.command("INTERSECTION"), "OK\n")
        self.assertEqual(self.connection.command("SYMMETRIC_DIFFERENCE"),
                         "-2147483648,,min\n-3,,other\nOK\n")

    def test_invalid_commands_do_not_change_tables(self):
        commands = ["", "INSERT", "INSERT A", "INSERT A 1", "INSERT A 1 x extra",
                    "INSERT C 1 x", "INSERT A x name", "INSERT A 1x name",
                    "INSERT A 2147483648 name", "INSERT B -2147483649 name",
                    "INSERT  A 1 x", "INSERT\tA 1 x", "INSERT A 1 x\r",
                    "INSERT A 1 x\x00", " INSERT A 1 x", "INSERT A 1 x ",
                    "TRUNCATE C", "TRUNCATE", "TRUNCATE A extra",
                    "INTERSECTION extra", "SYMMETRIC_DIFFERENCE extra", "intersection"]
        for command in commands:
            with self.subTest(command=command):
                self.assertTrue(self.connection.command(command).startswith("ERR "))
        self.assertEqual(self.connection.command("SYMMETRIC_DIFFERENCE"), "OK\n")
        self.assertEqual(self.connection.command("INSERT A 1 valid"), "OK\n")
        self.assertEqual(self.connection.command("INSERT A 01 replace"), "ERR duplicate 1\n")
        self.assertEqual(self.connection.command("SYMMETRIC_DIFFERENCE"), "1,valid,\nOK\n")

    def test_fragmentation_and_pipeline(self):
        other = self.client()
        self.connection.socket.sendall(b"INSERT A 7 par")
        self.assertEqual(other.command("SYMMETRIC_DIFFERENCE"), "OK\n")
        self.connection.socket.sendall(b"tial\nINTERSECTION\nINSERT B 7 second\nINTERSECTION\n")
        self.assertEqual(self.connection.response(), "OK\n")
        self.assertEqual(self.connection.response(), "OK\n")
        self.assertEqual(self.connection.response(), "OK\n")
        self.assertEqual(self.connection.response(), "7,partial,second\nOK\n")
        self.assertEqual(other.command("INTERSECTION"), "7,partial,second\nOK\n")

    def test_disconnect_discards_unfinished_command(self):
        with socket.create_connection(("127.0.0.1", self.port), timeout=3) as client:
            client.sendall(b"INSERT A 20 unfinished")
        self.assertEqual(self.connection.command("SYMMETRIC_DIFFERENCE"), "OK\n")

    def test_multiple_clients(self):
        def insert(key):
            client = Client(self.port)
            try:
                return client.command(f"INSERT A {key} value{key}")
            finally:
                client.close()
        with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
            self.assertEqual(list(pool.map(insert, range(32))), ["OK\n"] * 32)
        expected = "".join(f"{key},value{key},\n" for key in range(32)) + "OK\n"
        self.assertEqual(self.connection.command("SYMMETRIC_DIFFERENCE"), expected)

    def test_large_response(self):
        count = 1500
        name = "x" * 100
        commands = "".join(f"INSERT A {key} {name}\n" for key in range(count))
        self.connection.socket.sendall(commands.encode())
        for _ in range(count):
            self.assertEqual(self.connection.response(), "OK\n")
        expected = "".join(f"{key},{name},\n" for key in range(count)) + "OK\n"
        self.assertEqual(self.connection.command("SYMMETRIC_DIFFERENCE"), expected)

    def test_ipv6(self):
        connection = self.client("::1")
        self.assertEqual(connection.command("INTERSECTION"), "OK\n")

    def test_invalid_port(self):
        for arguments in [[], ["0"], ["65536"], ["-1"], ["123x"],
                          ["999999999999999999999999"], ["123", "extra"]]:
            result = subprocess.run([BINARY, *arguments], capture_output=True, timeout=3)
            self.assertNotEqual(result.returncode, 0)
            self.assertTrue(result.stderr)


if __name__ == "__main__":
    unittest.main()
