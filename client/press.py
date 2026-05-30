#!/usr/bin/env python3
"""
Remote power button client.
Sends HTTP request to ESP8266 + MG90S servo to physically press a laptop power button.

Usage:
    python press.py <ESP8266_IP>           # Send press command
    python press.py <ESP8266_IP> status    # Query device status
    python press.py <ESP8266_IP> watch     # Continuously poll status
"""

import sys
import time
import json
import urllib.request
import urllib.error


def press(host: str, timeout: int = 10) -> int:
    """Send press command. Returns 0 on success, 1 on failure."""
    url = f"http://{host}/press"
    try:
        with urllib.request.urlopen(url, timeout=timeout) as resp:
            data = json.loads(resp.read().decode())
            if data.get("success"):
                print(f"[OK] {data['message']}")
                return 0
            else:
                print(f"[FAIL] {data['message']}")
                return 1
    except urllib.error.HTTPError as e:
        body = json.loads(e.read().decode())
        print(f"[FAIL] HTTP {e.code}: {body.get('message', '')}")
        return 1
    except urllib.error.URLError as e:
        print(f"[ERROR] Cannot reach {host}: {e.reason}")
        return 1


def status(host: str, timeout: int = 5) -> int:
    """Query device status. Returns 0 on success, 1 on failure."""
    url = f"http://{host}/status"
    try:
        with urllib.request.urlopen(url, timeout=timeout) as resp:
            data = json.loads(resp.read().decode())
            print(f"Ready:              {data.get('ready')}")
            print(f"Cooldown remaining: {data.get('cooldown_remaining')}s")
            print(f"WiFi RSSI:          {data.get('rssi')} dBm")
            return 0
    except urllib.error.URLError as e:
        print(f"[ERROR] Cannot reach {host}: {e.reason}")
        return 1


def watch(host: str, interval: int = 5) -> int:
    """Continuously poll status until interrupted."""
    print(f"Watching {host} every {interval}s (Ctrl+C to stop)...\n")
    try:
        while True:
            url = f"http://{host}/status"
            with urllib.request.urlopen(url, timeout=5) as resp:
                data = json.loads(resp.read().decode())
            t = time.strftime("%H:%M:%S")
            state = "READY" if data.get("ready") else f"COOLING ({data.get('cooldown_remaining')}s)"
            print(f"[{t}] {state}  RSSI={data.get('rssi')}dBm")
            time.sleep(interval)
    except KeyboardInterrupt:
        print("\nStopped.")
        return 0
    except urllib.error.URLError as e:
        print(f"[ERROR] Connection lost: {e.reason}")
        return 1


def print_usage():
    print(__doc__)


if __name__ == "__main__":
    if len(sys.argv) < 2:
        print_usage()
        sys.exit(1)

    host = sys.argv[1]
    command = sys.argv[2] if len(sys.argv) > 2 else "press"

    if command == "status":
        sys.exit(status(host))
    elif command == "watch":
        sys.exit(watch(host))
    elif command == "press":
        sys.exit(press(host))
    else:
        print(f"Unknown command: {command}")
        print_usage()
        sys.exit(1)
