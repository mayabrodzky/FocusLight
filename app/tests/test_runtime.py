"""Real-process integration checks, using only the Python standard library."""
import os
from pathlib import Path
import re
import selectors
import signal
import subprocess
import tempfile
import time

BINARY = "./build/focuslight-demo"

class Demo:
    def __init__(self, config, command=None, ready="REAL-TIME"):
        self.proc = subprocess.Popen(
            (command or [BINARY, str(config)]), stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, bufsize=0,
        )
        self.sel = selectors.DefaultSelector()
        self.sel.register(self.proc.stdout, selectors.EVENT_READ)
        self.buf = b""
        self.log = []
        self.wait(ready)
        self.wait("IDLE")

    def line(self, timeout=5):
        deadline = time.monotonic() + timeout
        while b"\n" not in self.buf:
            remaining = deadline - time.monotonic()
            if remaining <= 0 or not self.sel.select(remaining):
                raise AssertionError(f"timed out; output: {self.log}")
            data = os.read(self.proc.stdout.fileno(), 4096)
            if not data:
                raise AssertionError(f"process closed; output: {self.log}")
            self.buf += data
        line, self.buf = self.buf.split(b"\n", 1)
        decoded = line.decode()
        self.log.append(decoded)
        return decoded

    def wait(self, pattern, timeout=5):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            line = self.line(max(0.001, deadline-time.monotonic()))
            if re.search(pattern, line):
                return line
        raise AssertionError(f"missing {pattern}; {self.log}")

    def send(self, command):
        self.proc.stdin.write((command + "\n").encode())
        self.proc.stdin.flush()

    def stop(self, sig=None):
        if sig is None:
            self.send("q")
        else:
            self.proc.send_signal(sig)
            self.wait(r"\[SIGNAL\]")
        self.wait(r"IDLE .*RED=0% .*GREEN=OFF .*BUZZER=OFF")
        self.wait("All logical outputs OFF")
        assert self.proc.wait(timeout=3) == 0

    def close(self):
        if self.proc.poll() is None:
            self.proc.kill()
            self.proc.wait(timeout=2)
        self.sel.close()
        self.proc.stdin.close()
        self.proc.stdout.close()

def stamp(line):
    return int(re.search(r"t=(\d+) ms", line)[1])

def remain(line):
    return int(re.search(r"remaining=(\d+) ms", line)[1])

def cycle(path):
    d = Demo(path)
    try:
        d.send("s")
        focus = d.wait(r"\| FOCUS \|")
        d.wait("two short beeps")
        br = d.wait(r"\| BREAK \|.*GREEN=ON.*BUZZER=ON")
        assert 850 <= stamp(br) - stamp(focus) <= 2200
        d.wait(r"\| BREAK \|.*BUZZER=OFF")
        d.wait(r"\| BREAK \|.*BUZZER=ON")
        d.wait(r"\| BREAK \|.*BUZZER=OFF")
        d.wait("one long beep")
        idle = d.wait(r"\| IDLE \|.*BUZZER=ON")
        assert 850 <= stamp(idle) - stamp(br) <= 2200
        d.wait(r"\| IDLE \|.*BUZZER=OFF")
        assert sum("two short beeps" in s for s in d.log) == 1
        assert sum("one long beep" in s for s in d.log) == 1
        d.stop()
        print(f"PASS: autonomous real-time cycle ({stamp(br)-stamp(focus)} ms focus, "
              f"{stamp(idle)-stamp(br)} ms break)")
    finally:
        d.close()

def pause(path):
    d = Demo(path)
    try:
        d.send("s")
        d.wait(r"\| FOCUS \|")
        d.send("s")
        p = d.wait(r"\| PAUSED \|")
        for _ in range(4):
            line = d.wait(r"\| PAUSED \|")
            assert remain(line) == remain(p)
        d.send("s")
        resumed = d.wait(r"\| FOCUS \|")
        assert 0 < remain(resumed) <= remain(p)
        d.send("l")
        d.wait(r"\| IDLE \|.*RED=0%.*GREEN=OFF.*BUZZER=OFF")
        d.stop()
        print("PASS: pause freezes real remaining time, resume and cancel")
    finally:
        d.close()

def shutdown(path, sig):
    d = Demo(path)
    try:
        d.send("s")
        d.wait(r"\| FOCUS \|")
        d.stop(sig)
        print(f"PASS: {signal.Signals(sig).name} safe logical shutdown")
    finally:
        d.close()

def raw_button(path):
    d = Demo(path)
    try:
        d.send("d")
        d.wait(r"\[RAW BUTTON\] DOWN")
        time.sleep(0.1)
        d.send("u")
        d.wait(r"\[RAW BUTTON\] UP")
        d.wait(r"\[BUTTON\] SHORT_PRESS")
        d.wait(r"\| FOCUS \|")
        d.send("d")
        d.wait(r"\[RAW BUTTON\] DOWN")
        d.wait(r"\[BUTTON\] LONG_PRESS")
        d.wait(r"\| IDLE \|.*RED=0%.*GREEN=OFF.*BUZZER=OFF")
        d.send("u")
        d.wait(r"\[RAW BUTTON\] UP")
        time.sleep(0.15)
        d.stop()
        assert sum("[BUTTON] SHORT_PRESS" in line for line in d.log) == 1
        assert sum("[BUTTON] LONG_PRESS" in line for line in d.log) == 1
        print("PASS: debounced raw button, short press, long hold, release ignored")
    finally:
        d.close()

def main():
    template = Path("config/demo.xml").read_text()
    fast = template.replace('focus_s="10" break_s="5"', 'focus_s="1" break_s="1"')
    fast = fast.replace('short_ms="200" long_ms="1000" gap_ms="200"',
                        'short_ms="100" long_ms="250" gap_ms="100"')
    fast = fast.replace('pause_blink_ms="500"', 'pause_blink_ms="100"')
    with tempfile.TemporaryDirectory(dir="build") as temp:
        path = Path(temp) / "fast.xml"
        path.write_text(fast)
        cycle(path)
        pause(path)
        shutdown(path, signal.SIGINT)
        shutdown(path, signal.SIGTERM)
        raw_path = Path(temp) / "raw.xml"
        raw_path.write_text(template.replace('reset_ms="2000"', 'reset_ms="300"'))
        raw_button(raw_path)
    print("5/5 real-process integration scenarios passed.")

if __name__ == "__main__":
    main()
