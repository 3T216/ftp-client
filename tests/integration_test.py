"""Kiểm thử tích hợp: chạy ftpclient.exe với máy chủ FTP thật (pyftpdlib) và máy chủ giả lập lỗi.

Cách chạy:
    pip install -r tests/requirements.txt
    python tests/integration_test.py [đường dẫn tới ftpclient.exe]
"""
import logging
import os
import socket
import subprocess
import sys
import tempfile
import threading
import unittest
from pathlib import Path

from pyftpdlib.authorizers import DummyAuthorizer
from pyftpdlib.handlers import FTPHandler
from pyftpdlib.servers import ThreadedFTPServer

CLIENT = Path(__file__).resolve().parent.parent / "build" / "ftpclient.exe"
USER, PASSWORD = "sinhvien", "matkhau123"


def run_client(port, *commands, login=True):
    """Gửi các lệnh qua stdin như người dùng gõ và trả về toàn bộ nội dung in ra."""
    lines = [f"open 127.0.0.1 {port}"]
    if login:
        lines += [USER, PASSWORD]
    text = "\n".join([*lines, *commands, "quit", ""])
    result = subprocess.run([str(CLIENT)], input=text.encode("utf-8"), capture_output=True, timeout=40)
    assert result.returncode == 0, result
    return result.stdout.decode("utf-8").replace("\r\n", "\n")


class RealServerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        logging.disable(logging.CRITICAL)
        cls.temp = tempfile.TemporaryDirectory()
        base = Path(cls.temp.name)
        cls.root, cls.local = base / "server", base / "local"
        cls.root.mkdir()
        cls.local.mkdir()
        authorizer = DummyAuthorizer()
        authorizer.add_user(USER, PASSWORD, str(cls.root), perm="elradfmw")
        handler = type("Handler", (FTPHandler,), {"authorizer": authorizer, "auth_failed_timeout": 0.1})
        cls.server = ThreadedFTPServer(("127.0.0.1", 0), handler)
        cls.port = cls.server.address[1]
        threading.Thread(target=cls.server.serve_forever, daemon=True).start()

    @classmethod
    def tearDownClass(cls):
        cls.server.close_all()
        cls.temp.cleanup()

    def upload(self, name, content, *put_arguments):
        path = self.local / name
        path.write_bytes(content)
        return run_client(self.port, " ".join([f'put "{path}"', *put_arguments]))

    def test_login_ok_and_password_hidden(self):
        output = run_client(self.port)
        self.assertIn("Đăng nhập thành công", output)
        self.assertIn("PASS ********", output)
        self.assertNotIn(PASSWORD, output)

    def test_login_wrong_password_then_retry(self):
        output = run_client(self.port, USER, "sai", "ls", f"login {USER}", PASSWORD, "pwd", login=False)
        self.assertIn("530", output)
        self.assertIn("Chưa đăng nhập", output)
        self.assertIn("Thư mục hiện tại: /", output)

    def test_list_uses_passive_mode(self):
        (self.root / "xem.txt").write_text("abc")
        output = run_client(self.port, "ls")
        self.assertIn("---> PASV", output)
        self.assertIn("227 ", output)
        self.assertNotIn("PORT", output)
        self.assertIn("xem.txt", output)

    def test_list_empty_directory(self):
        (self.root / "rong").mkdir()
        self.assertIn("(thư mục rỗng)", run_client(self.port, "cd rong", "ls"))

    def test_list_many_files(self):
        folder = self.root / "nhieu"
        folder.mkdir()
        for i in range(1500):
            (folder / f"tep_{i:04}.txt").touch()
        output = run_client(self.port, "cd nhieu", "ls")
        self.assertEqual(output.count("tep_"), 1500)

    def test_change_directory(self):
        (self.root / "a" / "b").mkdir(parents=True)
        output = run_client(self.port, "cd a/b", "cd ..", "cd khong_co")
        self.assertIn("Thư mục hiện tại: /a/b\n", output)
        self.assertIn("Thư mục hiện tại: /a\n", output)
        self.assertIn("Lỗi: Máy chủ từ chối: 550", output)

    def test_make_directory(self):
        output = run_client(self.port, 'mkdir "tài liệu mới"', 'mkdir "tài liệu mới"')
        self.assertTrue((self.root / "tài liệu mới").is_dir())
        self.assertEqual(output.count("Đã tạo thư mục"), 1)
        self.assertIn("550", output)

    def test_upload_binary(self):
        content = bytes(range(256)) * 20 + b"\r\n\n\r\x1a\x00"
        output = self.upload("nhi phan.bin", content)
        self.assertEqual((self.root / "nhi phan.bin").read_bytes(), content)
        self.assertIn(f"({len(content)} byte)", output)
        self.assertIn("---> TYPE I", output)

    def test_upload_empty_file(self):
        self.upload("rong.txt", b"")
        self.assertEqual((self.root / "rong.txt").read_bytes(), b"")

    def test_upload_large_file(self):
        content = os.urandom(20 * 1024 * 1024)
        self.upload("lon.bin", content)
        self.assertEqual((self.root / "lon.bin").read_bytes(), content)

    def test_upload_vietnamese_name_and_rename(self):
        self.upload("báo cáo.txt", b"1")
        self.upload("goc.txt", b"2", '"đổi tên.txt"')
        self.assertEqual((self.root / "báo cáo.txt").read_bytes(), b"1")
        self.assertEqual((self.root / "đổi tên.txt").read_bytes(), b"2")

    def test_upload_to_current_directory(self):
        (self.root / "dich").mkdir()
        path = self.local / "vao_dich.txt"
        path.write_text("x")
        run_client(self.port, "cd dich", f'put "{path}"')
        self.assertTrue((self.root / "dich" / "vao_dich.txt").is_file())

    def test_upload_missing_local_file(self):
        output = run_client(self.port, "put khong_co.txt")
        self.assertIn("Không tìm thấy tệp", output)
        self.assertNotIn("STOR", output)

    def test_delete(self):
        (self.root / "xoa.txt").touch()
        output = run_client(self.port, "delete xoa.txt", "delete xoa.txt")
        self.assertFalse((self.root / "xoa.txt").exists())
        self.assertEqual(output.count("Đã xóa tệp"), 1)
        self.assertIn("550", output)

    def test_bad_input_and_log_off(self):
        output = run_client(self.port, "abc", "cd", 'cd "x', "", "log off", "pwd", "open 127.0.0.1 99999")
        for text in ('Không có lệnh "abc"', "Cách dùng: cd", "Thiếu dấu nháy", "Cổng phải là số"):
            self.assertIn(text, output)
        self.assertNotIn("---> PWD", output)

    def test_connection_refused(self):
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            port = probe.getsockname()[1]
        self.assertIn("Không kết nối được", run_client(port, login=False))


class ScriptedServer:
    """Máy chủ giả lập một phiên: trả lời theo bảng cho sẵn để tạo ra các tình huống bất thường."""

    def __init__(self, replies, data=b"", read_limit=None, greeting=b"220 Ready\r\n", passive_ip="127,0,0,1"):
        self.replies = {"USER": b"331 Password\r\n", "PASS": b"230 OK\r\n", "TYPE": b"200 OK\r\n",
                        "QUIT": b"221 Bye\r\n", **replies}
        self.data, self.read_limit = data, read_limit
        self.greeting, self.passive_ip = greeting, passive_ip
        self.commands = []
        self.control = socket.create_server(("127.0.0.1", 0))
        self.passive = socket.create_server(("127.0.0.1", 0))
        self.port = self.control.getsockname()[1]
        threading.Thread(target=self.serve, daemon=True).start()

    def serve(self):
        with self.control, self.passive:
            connection, _ = self.control.accept()
            self.serve_session(connection)

    def serve_session(self, connection):
        with connection, connection.makefile("rb") as reader:
            connection.sendall(self.greeting)
            for raw in reader:
                verb = raw.decode().split()[0]
                self.commands.append(raw.decode().strip())
                if verb == "PASV":
                    port = self.passive.getsockname()[1]
                    connection.sendall(b"227 Passive (%s,%d,%d)\r\n" % (
                        self.passive_ip.encode(), port // 256, port % 256))
                    continue
                reply = self.replies.get(verb, b"502 Not implemented\r\n")
                if verb in ("LIST", "STOR") and isinstance(reply, tuple):
                    connection.sendall(reply[0])
                    self.transfer(verb)
                    reply = reply[1]
                if reply is None:
                    return
                connection.sendall(reply)

    def transfer(self, verb):
        channel, _ = self.passive.accept()
        with channel:
            if verb == "LIST":
                channel.sendall(self.data)
            elif self.read_limit is None:
                while channel.recv(65536):
                    pass
            else:
                channel.recv(self.read_limit)


class AbnormalServerTest(unittest.TestCase):
    def test_multiline_replies(self):
        server = ScriptedServer({"PWD": b'257-info\r\n 257 not the end\r\n257 "/x" ok\r\n'},
                                greeting=b"120 Wait\r\n220-Hello\r\n220 Ready\r\n")
        self.assertIn("Thư mục hiện tại: /x", run_client(server.port, "pwd"))

    def test_login_without_password_request(self):
        server = ScriptedServer({"USER": b"230 No password needed\r\n"})
        self.assertIn("Đăng nhập thành công", run_client(server.port))
        self.assertFalse(any(c.startswith("PASS") for c in server.commands))

    def test_passive_reply_with_private_address(self):
        server = ScriptedServer({"LIST": (b"150 Here\r\n", b"226 Done\r\n")}, data=b"tep.txt\r\n",
                                passive_ip="10,255,255,1")
        self.assertIn("tep.txt", run_client(server.port, "ls"))

    def test_list_refused_then_session_continues(self):
        server = ScriptedServer({"LIST": b"450 Busy\r\n", "PWD": b'257 "/ok"\r\n'})
        output = run_client(server.port, "ls", "pwd")
        self.assertIn("Lỗi: Máy chủ từ chối: 450", output)
        self.assertIn("Thư mục hiện tại: /ok", output)

    def test_upload_aborted_by_server_reports_reason(self):
        server = ScriptedServer({"STOR": (b"150 Send\r\n", b"552 Quota exceeded\r\n"), "PWD": b'257 "/ok"\r\n'},
                                read_limit=1000)
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "big.bin"
            path.write_bytes(bytes(8 * 1024 * 1024))
            output = run_client(server.port, f'put "{path}"', "pwd")
        self.assertIn("Lỗi: Máy chủ từ chối: 552 Quota exceeded", output)
        self.assertNotIn("Đã tải lên", output)
        self.assertIn("Thư mục hiện tại: /ok", output)

    def test_server_closes_connection(self):
        for reply in (None, b"421 Timeout\r\n"):
            with self.subTest(reply=reply):
                server = ScriptedServer({"PWD": reply})
                output = run_client(server.port, "pwd", "ls")
                self.assertIn("Đã mất kết nối", output)
                self.assertIn("Chưa đăng nhập", output)

    def test_not_an_ftp_server(self):
        server = ScriptedServer({}, greeting=b"HTTP/1.1 400 Bad Request\r\n")
        self.assertIn("không đúng định dạng FTP", run_client(server.port, login=False))


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1].endswith(".exe"):
        CLIENT = Path(sys.argv.pop(1)).resolve()
    unittest.main(verbosity=2)
