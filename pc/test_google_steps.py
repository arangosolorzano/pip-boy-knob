import datetime
import json
import os
import tempfile
import unittest
from urllib.parse import parse_qs, urlparse

import google_steps as g


class GoogleSteps(unittest.TestCase):
    def test_request_covers_whole_days_up_to_today(self):
        r = g.steps_request(datetime.date(2027, 1, 2), 7)["range"]
        self.assertEqual(r["start"]["date"], {"year": 2026, "month": 12, "day": 27})
        self.assertEqual(r["end"]["date"], {"year": 2027, "month": 1, "day": 3})  # the end is not included

    def test_answer_newest_first_and_day_without_steps(self):
        def point(day, **more):
            return dict(civilStartTime={"date": {"year": 2026, "month": 12, "day": day}, "time": {}}, **more)
        answer = {"rollupDataPoints": [point(28, steps={"countSum": "3822"}), point(27), point(26, steps={})]}
        self.assertEqual(g.parse_steps(answer), {"2026-12-28": 3822, "2026-12-27": 0, "2026-12-26": 0})
        self.assertEqual(g.parse_steps({}), {})

    def test_client_file(self):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "client_secret_x.json")
            for kind in ("web", "installed"):
                with open(path, "w") as f:
                    json.dump({kind: {"client_id": "id", "client_secret": "s"}}, f)
                self.assertEqual(g.read_client(path), ("id", "s"))
            with open(path, "w") as f:
                f.write("[]")
            self.assertRaises(ValueError, g.read_client, path)

    def test_finds_the_newest_client_file_in_any_folder(self):
        with tempfile.TemporaryDirectory() as a, tempfile.TemporaryDirectory() as b:
            self.assertIsNone(g.find_client([a, b]))
            for folder, name, when in ((a, "client_secret_new.json", 2000), (b, "client_secret_old.json", 1000), (b, "other.json", 3000)):
                path = os.path.join(folder, name)
                open(path, "w").close()
                os.utime(path, (when, when))
            self.assertEqual(g.find_client([a, b]), os.path.join(a, "client_secret_new.json"))

    def test_sign_in_asks_only_to_read_activity(self):
        q = parse_qs(urlparse(g.sign_in_url("id", "st", "ch")).query)
        self.assertEqual(q["scope"], ["https://www.googleapis.com/auth/googlehealth.activity_and_fitness.readonly"])
        self.assertEqual((q["access_type"], q["prompt"]), (["offline"], ["consent"]))  # or there is no lasting permission
        self.assertEqual((q["redirect_uri"], q["state"], q["code_challenge"]), (["http://localhost:8765/"], ["st"], ["ch"]))

    def test_account_for_the_knob(self):
        self.assertEqual(g.account_text("id", "s", "1//0g"), "CLIENT_ID=id\nCLIENT_SECRET=s\nREFRESH_TOKEN=1//0g\n")

    def test_long_text_goes_to_the_knob_in_parts(self):
        class Port:
            def __init__(self):
                self.sent = []

            def reset_input_buffer(self):
                pass

            def write(self, data):
                self.sent.append(data)

            def readline(self):
                return b"[remote] config OK\r\n"

        port, text = Port(), "x" * 700
        self.assertTrue(g.knob_tools()[1](port, "steps", text))
        self.assertEqual(b"".join(port.sent), b"@Wsteps 700\n" + text.encode())
        self.assertLessEqual(max(map(len, port.sent)), 128)  # the knob holds 256 bytes at a time

    def test_waits_for_the_steps_of_the_knob(self):
        class Port:
            def __init__(self, *lines):
                self.lines = list(lines)

            def readline(self):
                return self.lines.pop(0) + b"\r\n" if self.lines else b""

        self.assertTrue(g.knob_got_steps(Port(b"display=OK", b"[steps] http=200 days=7"), 1))
        self.assertFalse(g.knob_got_steps(Port(b"[steps] sign-in FAILED http=400", b"[steps] http=200 days=7"), 1))
        self.assertFalse(g.knob_got_steps(Port(b"[steps] http=403 days=0"), 1))
        self.assertIsNone(g.knob_got_steps(Port(b"display=OK"), 0.05))

    def test_code_only_with_our_state(self):
        self.assertEqual(g.code_from("/?state=st&code=abc", "st"), "abc")
        self.assertIsNone(g.code_from("/?state=other&code=abc", "st"))
        self.assertIsNone(g.code_from("/favicon.ico", "st"))
        self.assertRaises(PermissionError, g.code_from, "/?state=st&error=access_denied", "st")


if __name__ == "__main__":
    unittest.main()
