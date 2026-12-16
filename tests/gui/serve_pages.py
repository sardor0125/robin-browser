"""Sinov sahifalari uchun mahalliy server (faqat 127.0.0.1).

Host sarlavhasiga qarab sahifa tanlaydi: www.youtube.com -> youtube.html,
qolganlari -> so'ralgan fayl. Brauzer --proxy-server orqali shu serverga yo'naltiriladi
(so'rov qatorida to'liq manzil keladi, u yo'lga aylantiriladi).
Ishlatish: python3 -I serve_pages.py <papka> <port>
"""
import http.server
import os
import sys
import urllib.parse

ROOT = os.path.abspath(sys.argv[1])
PORT = int(sys.argv[2])


class Handler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *a, **kw):
        super().__init__(*a, directory=ROOT, **kw)

    def _strip_absolute(self):
        if self.path.startswith("http://"):
            parts = urllib.parse.urlsplit(self.path)
            self.path = parts.path + (("?" + parts.query) if parts.query else "")
            if not self.path:
                self.path = "/"

    def do_GET(self):
        self._strip_absolute()
        host = (self.headers.get("Host") or "").split(":")[0]
        if host.endswith("youtube.com") and self.path in ("/", ""):
            self.path = "/youtube.html"
        super().do_GET()

    def do_POST(self):
        self._strip_absolute()
        length = int(self.headers.get("Content-Length") or 0)
        self.rfile.read(length)
        body = ("<!doctype html><meta charset=utf-8><title>Forma yuborildi</title>"
                "<h1>Forma qabul qilindi</h1>").encode("utf-8")
        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *a):
        pass


http.server.ThreadingHTTPServer(("127.0.0.1", PORT), Handler).serve_forever()
