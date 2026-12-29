#!/usr/bin/env python3
"""Servidor para renderizar mockups via shim.html (porta 8731, localhost)."""
import http.server, os

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../docs/design/mockups")

class H(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *a, **kw):
        super().__init__(*a, directory=ROOT, **kw)
    def log_message(self, *a):
        pass

http.server.ThreadingHTTPServer(("0.0.0.0", 8731), H).serve_forever()
