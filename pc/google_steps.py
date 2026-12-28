"""Lets the Pip-Boy knob ask Google Health for your daily steps.

Usage: python google_steps.py [client file] [--check]

Signs in with the browser, shows the last 7 days and sends the permission to the knob over the USB cable. From then on
the knob asks by itself. With --check nothing is sent. Python 3.8 or later; it needs the pyserial package.
The client file is the JSON downloaded from Google Cloud; without it, the newest client_secret*.json in Downloads or
in this project is used. Its OAuth client must allow the redirect http://localhost:8765/
The permission only reads activity. It is not saved on this computer.
"""
import base64
import datetime
import glob
import hashlib
import http.server
import json
import os
import secrets
import sys
import time
import urllib.error
import urllib.request
import webbrowser
from urllib.parse import parse_qs, urlencode, urlparse

PORT = 8765
REDIRECT = "http://localhost:%d/" % PORT
SCOPE = "https://www.googleapis.com/auth/googlehealth.activity_and_fitness.readonly"
STEPS_URL = "https://health.googleapis.com/v4/users/me/dataTypes/steps/dataPoints:dailyRollUp"
WAIT_S = 1200


def read_client(path):
    with open(path, encoding="utf-8") as f:
        data = json.load(f)
    client = (data.get("web") or data.get("installed")) if isinstance(data, dict) else None
    if not client or not client.get("client_id") or not client.get("client_secret"):
        raise ValueError("this is not an OAuth client file")
    return client["client_id"], client["client_secret"]


def find_client(folders):
    found = [f for folder in folders for f in glob.glob(os.path.join(glob.escape(folder), "client_secret*.json"))]
    return max(found, key=os.path.getmtime, default=None)


def sign_in_url(client_id, state, challenge):
    return "https://accounts.google.com/o/oauth2/v2/auth?" + urlencode({
        "client_id": client_id, "redirect_uri": REDIRECT, "response_type": "code", "scope": SCOPE, "state": state,
        "access_type": "offline", "prompt": "consent",
        "code_challenge": challenge, "code_challenge_method": "S256"})


def code_from(path, state):
    """The code in the address Google sends the browser back to, or None if it is some other request."""
    q = parse_qs(urlparse(path).query)
    if q.get("state") != [state]:
        return None
    if "error" in q:
        raise PermissionError(q["error"][0])
    return q.get("code", [None])[0]


def wait_for_code(server, state):
    got = {}

    class Handler(http.server.BaseHTTPRequestHandler):
        timeout = 5  # browsers open spare connections and send nothing

        def do_GET(self):
            try:
                got["code"] = code_from(self.path, state) or got.get("code")
                text = "Done. You can close this page." if got["code"] else "Waiting for Google."
            except PermissionError as e:
                got["error"] = e
                text = "Google did not give access."
            self.send_response(200)
            self.send_header("Content-Type", "text/plain; charset=utf-8")
            self.end_headers()
            self.wfile.write(text.encode())

        def log_message(self, *args):  # the address holds the code
            pass

    server.RequestHandlerClass = Handler
    server.timeout = 1
    end = time.monotonic() + WAIT_S
    while time.monotonic() < end and not got.get("code") and "error" not in got:
        server.handle_request()
    if "error" in got:
        raise got["error"]
    if not got.get("code"):
        raise TimeoutError("nobody signed in within %d minutes" % (WAIT_S // 60))
    return got["code"]


def steps_request(today, days):
    def midnight(day):
        return {"date": {"year": day.year, "month": day.month, "day": day.day}, "time": {"hours": 0}}
    one = datetime.timedelta(days=1)
    return {"range": {"start": midnight(today - one * (days - 1)), "end": midnight(today + one)}, "windowSizeDays": 1}


def parse_steps(answer):
    days = {}
    for p in answer.get("rollupDataPoints", []):
        d = p["civilStartTime"]["date"]
        days["%04d-%02d-%02d" % (d["year"], d["month"], d["day"])] = int(p.get("steps", {}).get("countSum", 0))
    return days


def post(url, data, headers):
    with urllib.request.urlopen(urllib.request.Request(url, data, headers), timeout=20) as r:
        return json.load(r)


def account_text(client_id, client_secret, refresh_token):
    return "CLIENT_ID=%s\nCLIENT_SECRET=%s\nREFRESH_TOKEN=%s\n" % (client_id, client_secret, refresh_token)


def knob_got_steps(port, seconds):
    """True or False once the knob has asked Google; None if it does not say."""
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        line = port.readline().decode(errors="replace").strip()
        if line.startswith("[steps] http=") or line.startswith("[steps] sign-in FAILED"):
            print("Knob:", line)
            return line.startswith("[steps] http=200 ")
    return None


def knob_tools():
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "firmware", "tools"))
    try:
        from remote import open_port
        from setup_knob import send
    except ImportError:
        sys.exit("To talk to the knob, run this first: python -m pip install pyserial")
    return open_port, send


def send_to_knob(text):
    open_port, send = knob_tools()
    print("Sending the permission to the knob over USB...")
    port = open_port()
    if not send(port, "steps", text):
        sys.exit("The knob did not take it. Is it switched on, with this version of the firmware and not in PC mode?")
    result = knob_got_steps(port, 60)
    if result:
        print("Done: the knob has your steps, in HEALTH.")
    elif result is None:
        print("The knob has the permission but has not asked yet. Check that it is on Wi-Fi and look at HEALTH.")
    else:
        sys.exit("The knob has the permission, but Google did not give it the steps.")


def explain(e):
    try:
        error = json.load(e)
    except ValueError:
        return "HTTP %d" % e.code
    detail = error.get("error")
    if isinstance(detail, dict):
        return "HTTP %d %s: %s" % (e.code, detail.get("status"), detail.get("message"))
    return "HTTP %d %s: %s" % (e.code, detail, error.get("error_description"))


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    args = [a for a in sys.argv[1:] if a != "--check"]
    path = args[0] if args else find_client(
        [os.path.join(os.path.expanduser("~"), "Downloads"), here, os.path.dirname(here)])
    if not path:
        sys.exit("No client_secret*.json in Downloads or in the project folder. Download it from Google Cloud first.")
    try:
        client_id, client_secret = read_client(path)
        # HTTPServer would share the port with another program on Windows
        server = http.server.HTTPServer(("127.0.0.1", PORT), None, bind_and_activate=False)
        server.allow_reuse_address = False
        server.server_bind()
        server.server_activate()
    except (OSError, ValueError) as e:
        sys.exit("Cannot start: %s" % e)
    state, verifier = secrets.token_urlsafe(24), secrets.token_urlsafe(48)
    challenge = base64.urlsafe_b64encode(hashlib.sha256(verifier.encode()).digest()).rstrip(b"=").decode()
    print("Sign in to Google in the browser. Keep this window open: it waits %d minutes." % (WAIT_S // 60))
    webbrowser.open(sign_in_url(client_id, state, challenge))
    try:
        code = wait_for_code(server, state)
        token = post("https://oauth2.googleapis.com/token", urlencode({
            "client_id": client_id, "client_secret": client_secret, "code": code, "code_verifier": verifier,
            "redirect_uri": REDIRECT, "grant_type": "authorization_code"}).encode(), {})
        answer = post(STEPS_URL, json.dumps(steps_request(datetime.date.today(), 7)).encode(),
                      {"Authorization": "Bearer " + token["access_token"], "Content-Type": "application/json"})
    except urllib.error.HTTPError as e:
        sys.exit("Google answered: " + explain(e))
    except (OSError, KeyError, ValueError) as e:
        sys.exit("It did not work: %s" % e)
    finally:
        server.server_close()
    days = parse_steps(answer)
    for day in sorted(days):
        print(day, "%6d steps" % days[day])
    if not days:
        print("Signed in, but Google Health has no steps for the last 7 days.")
    if token.get("refresh_token_expires_in"):
        print("This permission ends in %d days, because the app is in testing. To keep it, publish the app in Google "
              "Cloud (Audience) and run this again." % round(token["refresh_token_expires_in"] / 86400))
    if "--check" in sys.argv:
        return
    if not token.get("refresh_token"):
        sys.exit("Google did not give a lasting permission. Nothing was sent to the knob.")
    send_to_knob(account_text(client_id, client_secret, token["refresh_token"]))


if __name__ == "__main__":
    main()
