#!/usr/bin/env python3
"""ViriDrop factory provisioning: give one controller its remote-access identity.

With the controller on USB (ViriDrop firmware 2.2.1(107) or later), this:
  1. reads its device ID over USB serial;
  2. makes a new remote-access key and device secret;
  3. registers them with the key service on the Droplet (needs the admin token);
  4. writes them into the controller (kept through factory resets), which then restarts
     with ViriDrop Cloud on (cloud.viridrop.com, port 443);
  5. writes a printable QR label (HTML) and adds a line to provisioned.csv.

Run in a VS Code terminal in the ViriDrop-Firmware folder (close the Serial Monitor first):
  & "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" tools\provision_unit.py --note "bench C6"

Files (in %USERPROFILE%\ViriDrop-keys, outside every repository):
  cloud-admin-token.txt   the key service admin token (from `viridrop-admin-token` on the Droplet)
  provisioned.csv         one line per unit: date, device, key, note
  labels\<device>.html    open in a browser and print
"""

import argparse
import csv
import datetime
import html
import json
import os
from pathlib import Path
import secrets
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

try:
    import serial
    import serial.tools.list_ports
except ImportError:
    sys.exit("pyserial is missing: run this with PlatformIO's Python (see the top of this file).")

REPO_ROOT = Path(__file__).resolve().parents[1]
KEYS_DIR = Path(os.path.expanduser("~")) / "ViriDrop-keys"
DEFAULT_SERVER = "https://cloud.viridrop.com"
APP_URL = "https://ui.viridrop.com/"
QR_LIBRARY = REPO_ROOT.parent / "ViriDrop-App" / "www" / "js" / "modules" / "qrcode-generator.js"
ESPRESSIF_USB_VID = 0x303A


def find_port(requested):
    if requested:
        return requested
    ports = [p for p in serial.tools.list_ports.comports() if p.vid == ESPRESSIF_USB_VID]
    if len(ports) == 1:
        return ports[0].device
    names = ", ".join(p.device for p in serial.tools.list_ports.comports()) or "none"
    sys.exit(f"Could not pick the controller's USB port automatically (ports: {names}). Use --port COMx.")


def open_port(name):
    port = serial.Serial()
    port.port = name
    port.baudrate = 115200
    port.timeout = 0.2
    port.write_timeout = 2  # a controller that isn't listening must not hang the script
    port.dtr = False  # do not reset the controller when opening the port
    port.rts = False
    port.open()
    return port


def ask(port, command, answer_prefix, seconds):
    """Send a command and return the first reply line starting with answer_prefix (or an error)."""
    port.reset_input_buffer()
    try:
        port.write((command + "\n").encode("ascii"))
    except serial.SerialTimeoutException:
        return None
    deadline = time.time() + seconds
    while time.time() < deadline:
        line = port.readline().decode("utf-8", "replace").strip()
        if line.startswith(answer_prefix) or line.startswith("VIRIDROP-ERROR"):
            return line
    return None


def read_id(port):
    # A freshly flashed unit may still be starting: keep asking for up to 30 s.
    print("Asking the controller for its ID (up to 30 seconds)...", flush=True)
    deadline = time.time() + 30
    while time.time() < deadline:
        reply = ask(port, "viridrop-id", "VIRIDROP-ID ", 3)
        if reply and reply.startswith("VIRIDROP-ID "):
            parts = reply.split()
            return parts[1], parts[2], (parts[3] if len(parts) > 3 else "")
    sys.exit("The controller did not answer 'viridrop-id'. Is it running ViriDrop firmware 2.2.1(107) or later, "
             "and is the Serial Monitor closed?")


def register(server, token, device, key, secret, note, replace):
    body = json.dumps({"device": device, "key": key, "secret": secret, "note": note, "replace": replace}).encode()
    request = urllib.request.Request(server.rstrip("/") + "/keys/register", data=body, method="POST",
                                     headers={"Content-Type": "application/json", "Authorization": "Bearer " + token})
    try:
        with urllib.request.urlopen(request, timeout=20) as response:
            return json.loads(response.read().decode() or "{}")
    except urllib.error.HTTPError as error:
        try:
            reason = json.loads(error.read().decode()).get("reason", "")
        except Exception:
            reason = ""
        sys.exit(f"The key service refused the registration ({error.code} {reason}).")


def add_link(key, name):
    return APP_URL + "?add=" + urllib.parse.quote(key) + "&name=" + urllib.parse.quote(name)


def write_label(path, device, key, name):
    library = QR_LIBRARY.read_text(encoding="utf-8") if QR_LIBRARY.is_file() else ""
    if not library:
        print(f"Note: {QR_LIBRARY} not found; the label will show the link without a QR code.")
    link = add_link(key, name)
    page = f"""<!DOCTYPE html>
<html><head><meta charset="utf-8"><title>ViriDrop label {html.escape(device)}</title>
<style>
@page {{ size: 2.25in 1.25in; margin: 0; }}
body {{ margin: 0; font-family: Arial, Helvetica, sans-serif; }}
.label {{ width: 2.25in; height: 1.25in; box-sizing: border-box; padding: 0.06in; display: flex; gap: 0.06in; align-items: center; }}
#qr {{ width: 1.1in; height: 1.1in; flex: none; }}
#qr svg {{ width: 100%; height: 100%; }}
.text {{ font-size: 7pt; line-height: 1.25; }}
.brand {{ font-size: 11pt; font-weight: bold; }}
.brand span {{ color: #2e9d48; }}
.id {{ font-family: Consolas, monospace; font-size: 6pt; margin-top: 0.04in; }}
.screen-note {{ font-size: 10pt; color: #555; margin: 0.2in; }}
@media print {{ .screen-note {{ display: none; }} }}
</style></head><body>
<div class="label">
  <div id="qr"></div>
  <div class="text">
    <div class="brand">Viri<span>Drop</span> 16</div>
    <div><b>Remote access</b></div>
    <div>Scan with your phone camera, then enter your device password.</div>
    <div class="id">ID {html.escape(device)}</div>
  </div>
</div>
<p class="screen-note">Print at 100% on a 2.25 x 1.25 inch label. This code lets a phone find this controller
(the device password is still required). Keep it inside the lid.<br>Link: {html.escape(link)}</p>
<script>{library}</script>
<script>
if (typeof qrcode === "function") {{
  var q = qrcode(0, "M"); q.addData({json.dumps(link)}); q.make();
  document.getElementById("qr").innerHTML = q.createSvgTag({{ cellSize: 4, margin: 2, scalable: true }});
}}
</script>
</body></html>
"""
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(page, encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--port", help="USB serial port, e.g. COM5 (found automatically if only one ESP32 is plugged in)")
    parser.add_argument("--note", default="", help="short note stored with the key, e.g. 'unit 3' or 'bench C6'")
    parser.add_argument("--name", default="My ViriDrop", help="name the app gives the controller when added")
    parser.add_argument("--replace", action="store_true", help="give a new key to a controller that already has one")
    parser.add_argument("--server", default=DEFAULT_SERVER)
    parser.add_argument("--token-file", default=str(KEYS_DIR / "cloud-admin-token.txt"))
    args = parser.parse_args()

    token_file = Path(args.token_file)
    if not token_file.is_file():
        sys.exit(f"Admin token not found at {token_file}. On the Droplet run viridrop-admin-token and save its "
                 "output in that file.")
    token = token_file.read_text(encoding="utf-8").strip()

    port = open_port(find_port(args.port))
    try:
        device, firmware, state = read_id(port)
        print(f"Controller {device}, firmware {firmware}, {state or 'state unknown'}.")
        if state == "provisioned" and not args.replace:
            sys.exit("This controller already has a remote-access key. Use --replace to give it a new one "
                     "(its old QR label stops working).")

        key = "OT" + secrets.token_hex(15)
        secret = secrets.token_hex(32)
        register(args.server, token, device, key, secret, args.note, args.replace or state == "new")
        print("Registered with the key service.")

        reply = ask(port, f"viridrop-provision {key} {secret}", "VIRIDROP-PROVISIONED", 10)
        if not reply or not reply.startswith("VIRIDROP-PROVISIONED"):
            sys.exit(f"The controller did not confirm ({reply or 'no answer'}). The key is registered; "
                     "run this again with --replace.")
        print("Written to the controller; it restarts in a few seconds with ViriDrop Cloud on.")
    finally:
        port.close()

    KEYS_DIR.mkdir(parents=True, exist_ok=True)
    log = KEYS_DIR / "provisioned.csv"
    new_file = not log.exists()
    with log.open("a", newline="", encoding="utf-8") as handle:
        writer = csv.writer(handle)
        if new_file:
            writer.writerow(["date", "device", "key", "note"])
        writer.writerow([datetime.date.today().isoformat(), device, key, args.note])
    label = KEYS_DIR / "labels" / f"{device}.html"
    write_label(label, device, key, args.name)
    print(f"Label: {label}")
    print(f"Record: {log}")


if __name__ == "__main__":
    main()
