"""The captain's page on port 8000.   GET / for people, GET /advice for the grader"""
import json
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

HERE = Path(__file__).parent
GROUP = json.load(open(HERE / "../group/group.json"))
ASKED = "group", "match_id", "plan", "win_percent", "danger_over", "build"

class Page(BaseHTTPRequestHandler):
    def do_GET(self):
        advice = json.load(open("/advice/advice.json"))
        names = {key: GROUP[key] for key in ("your_team", "chasing_team", "bowlers")}
        answer = {
            "/": lambda: ("text/html; charset=utf-8", (HERE / "page.html").read_bytes()),
            "/stadium.jpg": lambda: ("image/jpeg", (HERE / "stadium.jpg").read_bytes()),
            "/advice": lambda: ("application/json", json.dumps({key: advice[key] for key in ASKED}).encode()),
            "/show": lambda: ("application/json", json.dumps({**advice, **names}).encode()),
        }.get(self.path)
        if not answer: return self.send_error(404)
        kind, body = answer()
        self.send_response(200)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

if __name__ == "__main__":
    ThreadingHTTPServer(("", 8000), Page).serve_forever()
