#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Serve a single Xbox MCP endpoint through the ngrok Python SDK."""
import argparse
import base64
import getpass
import hmac
import http.client
import ipaddress
import os
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlsplit

import ngrok


def secret(variable, prompt):
    return os.environ.get(variable) or getpass.getpass(prompt)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--xbox", required=True, type=ipaddress.IPv4Address)
    parser.add_argument("--port", type=int, default=8080)
    parser.add_argument("--username", default="kodi")
    parser.add_argument("--url", required=True, help="Assigned public ngrok HTTPS origin")
    args = parser.parse_args()
    origin = args.url.rstrip("/")
    url = urlsplit(origin)
    if url.scheme != "https" or not url.hostname or url.netloc != url.hostname or url.path or url.query or url.fragment:
        parser.error("--url must be an HTTPS origin")
    token = secret("NGROK_AUTHTOKEN", "ngrok authtoken: ")
    password = secret("KODI_PASSWORD", "Xbox HTTP password: ")
    bearer = secret("XBOX_MCP_BEARER", "Separate agent bearer token (at least 32 characters): ")
    if not token or not password or len(bearer) < 32 or not bearer.isascii():
        parser.error("Supply the ngrok credential, Xbox password and separate ASCII bearer token")
    expected = ("Bearer " + bearer).encode()
    basic = base64.b64encode(f"{args.username}:{password}".encode()).decode()

    class McpOnly(BaseHTTPRequestHandler):
        def log_message(self, *unused):
            pass

        def setup(self):
            super().setup()
            self.connection.settimeout(15)

        def respond(self, status, body=b"", content_type="text/plain"):
            self.send_response(status)
            self.send_header("Content-Type", content_type)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            if status == 401:
                self.send_header("WWW-Authenticate", 'Bearer realm="Xbox MCP"')
            if status == 405:
                self.send_header("Allow", "POST")
            self.end_headers()
            if body and self.command != "HEAD":
                self.wfile.write(body)

        def handle_mcp(self):
            if self.path != "/mcp":
                return self.respond(404)
            if any(value != origin for value in self.headers.get_all("Origin", [])):
                return self.respond(403)
            supplied = self.headers.get_all("Authorization", [])
            if len(supplied) != 1 or not hmac.compare_digest(supplied[0].encode(), expected):
                return self.respond(401)
            if self.command != "POST":
                return self.respond(405)
            if self.headers.get_content_type() != "application/json":
                return self.respond(415)
            lengths = self.headers.get_all("Content-Length", [])
            if self.headers.get("Transfer-Encoding") or len(lengths) != 1 or not lengths[0].isdecimal():
                return self.respond(400)
            size = int(lengths[0])
            if size > 32768:
                return self.respond(413)
            body = self.rfile.read(size)
            if len(body) != size:
                return self.respond(400)
            headers = {"Authorization": "Basic " + basic, "Content-Type": "application/json"}
            if version := self.headers.get("MCP-Protocol-Version"):
                headers["MCP-Protocol-Version"] = version
            xbox = http.client.HTTPConnection(str(args.xbox), args.port, timeout=90)
            try:
                xbox.request("POST", "/mcp", body, headers)
                response = xbox.getresponse()
                data = response.read()
            except (OSError, http.client.HTTPException):
                return self.respond(502)
            finally:
                xbox.close()
            self.respond(response.status, data, response.getheader("Content-Type", "application/json"))

        do_POST = do_GET = do_DELETE = do_HEAD = do_OPTIONS = handle_mcp

    with ThreadingHTTPServer(("127.0.0.1", 0), McpOnly) as server:
        listener = ngrok.forward(f"127.0.0.1:{server.server_port}", authtoken=token, domain=url.hostname)
        print(f"{listener.url()}/mcp", flush=True)
        try:
            server.serve_forever()
        finally:
            ngrok.disconnect(listener.url())


if __name__ == "__main__":
    main()
