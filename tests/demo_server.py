"""Máy chủ FTP cục bộ để demo: python tests/demo_server.py [thư mục gốc] [cổng]

Tài khoản: sinhvien / 123456. Chỉ lắng nghe trên 127.0.0.1.
"""
import sys
from pathlib import Path

from pyftpdlib.authorizers import DummyAuthorizer
from pyftpdlib.handlers import FTPHandler
from pyftpdlib.servers import FTPServer

root = Path(sys.argv[1] if len(sys.argv) > 1 else "build/ftp_root").resolve()
port = int(sys.argv[2]) if len(sys.argv) > 2 else 2121
root.mkdir(parents=True, exist_ok=True)

authorizer = DummyAuthorizer()
authorizer.add_user("sinhvien", "123456", str(root), perm="elradfmw")
FTPHandler.authorizer = authorizer
FTPServer(("127.0.0.1", port), FTPHandler).serve_forever()
