import threading
import unittest
from http.server import BaseHTTPRequestHandler, HTTPServer
from urllib.request import ProxyHandler, build_opener

PROXY_HOST, PROXY_PORT = "127.0.0.1", 5555
SERVER_HOST, SERVER_PORT = "127.0.0.1", 8000


class TestHandler(BaseHTTPRequestHandler):
    def do_GET(self):
        body = b"Hello from test server!"

        self.send_response(200)
        self.send_header("Content-Type", "text/plain")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()

        self.wfile.write(body)


class ProxyTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.server = HTTPServer((SERVER_HOST, SERVER_PORT), TestHandler)
        cls.server_thread = threading.Thread(target=cls.server.serve_forever, daemon=True)
        cls.server_thread.start()

        proxy = ProxyHandler({"http": f"http://{PROXY_HOST}:{PROXY_PORT}"})

        cls.opener = build_opener(proxy)

    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown()

    def test_basic_request(self):
        url = f"http://{SERVER_HOST}:{SERVER_PORT}/"
        response = self.opener.open(url)

        self.assertEqual(response.status, 200)
        self.assertEqual(response.read(), b"Hello from test server!")

    def test_multiple_requests(self):
        url = f"http://{SERVER_HOST}:{SERVER_PORT}/"

        for _ in range(5):
            response = self.opener.open(url)

            self.assertEqual(response.status, 200)
            self.assertEqual(response.read(), b"Hello from test server!")


if __name__ == "__main__":
    unittest.main()