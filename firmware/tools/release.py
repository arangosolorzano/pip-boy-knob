"""Signs a firmware so that knobs can install it over Wi-Fi.

    python release.py firmware.bin private-key.pem OUT_FOLDER [VERSION]

Leaves knob.bin and knob.txt in OUT_FOLDER: both go into a GitHub release. The version comes from
lib/core/fw_update.h. Needs openssl. The private key must never be in the repository; its public half is
src/net/update_key.h. To make another pair:
    openssl ecparam -name prime256v1 -genkey -noout -out private-key.pem
"""
import hashlib
import pathlib
import re
import subprocess
import sys


def main():
    if len(sys.argv) not in (4, 5):
        sys.exit(__doc__)
    firmware, key, out = map(pathlib.Path, sys.argv[1:4])
    source = pathlib.Path(__file__).resolve().parents[1] / "lib/core/fw_update.h"
    version = sys.argv[4] if len(sys.argv) == 5 else re.search(r'kFirmwareVersion = "([^"]+)"', source.read_text("utf-8"))[1]
    data = firmware.read_bytes()
    if data[:1] != b"\xe9":
        sys.exit("that is not a firmware")
    if len(sys.argv) == 4 and version.encode() + b"\0" not in data:
        sys.exit(f"that firmware is not version {version}: build it again")
    user = pathlib.Path.home().name.encode()
    if re.search(rb"[\\/]" + re.escape(user) + rb"[\\/]", data):
        sys.exit("that firmware has the name of your user folder inside")
    sha = hashlib.sha256(data).hexdigest()
    text = f"pip-boy-knob {version} {len(data)} {sha}".encode()
    signature = subprocess.run(["openssl", "dgst", "-sha256", "-sign", str(key)], input=text, capture_output=True, check=True).stdout
    out.mkdir(parents=True, exist_ok=True)
    (out / "knob.bin").write_bytes(data)
    (out / "knob.txt").write_bytes(f"VERSION={version}\nSIZE={len(data)}\nSHA256={sha}\nSIGNATURE={signature.hex()}\n".encode())
    print(f"version {version}, {len(data)} bytes, in {out}")


if __name__ == "__main__":
    main()
