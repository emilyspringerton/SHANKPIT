#!/usr/bin/env python3
"""level_save_stub.py -- a stand-in for IDUNA's POST /api/v1/shankpit-levels/saves, for make test-level-upload.

Answers like IDUNA does: 201 {"id","name","collection","walls"} for "Bearer good", 401 {"error"} for any other token,
400 for a body without a level. Stores the last body it accepted in <dir>/received.json. Usage: level_save_stub.py PORT DIR
"""
import json
import sys
from http.server import BaseHTTPRequestHandler, HTTPServer

PORT, DIR = int(sys.argv[1]), sys.argv[2]


class H(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def answer(self, code, obj):
        b = json.dumps(obj).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(b)))
        self.end_headers()
        self.wfile.write(b)

    def do_POST(self):
        body = self.rfile.read(int(self.headers.get("Content-Length", "0")))
        if self.headers.get("Authorization") != "Bearer good":
            return self.answer(401, {"error": "sign-in expired: sign in to IDUNA again"})
        try:
            doc = json.loads(body)
            lvl = doc["level"]
            assert isinstance(lvl, dict)
        except Exception:
            return self.answer(400, {"error": "missing level"})
        open(DIR + "/received.json", "wb").write(body)
        self.answer(201, {"id": 42, "name": lvl.get("name", "level") + "_20261219T000000Z",
                          "collection": doc.get("collection"), "walls": len(lvl.get("walls", []))})


HTTPServer(("127.0.0.1", PORT), H).serve_forever()
