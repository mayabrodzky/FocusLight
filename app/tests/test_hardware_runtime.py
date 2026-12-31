"""Run the physical-mode event loop against an injected GPIO boundary."""
import os
from pathlib import Path
import signal
import tempfile
import time
from test_runtime import Demo, remain

BINARY = "./build/focuslight-hardware-mock"

class HardwareDemo(Demo):
    def __init__(self, config, fifo):
        os.mkfifo(fifo)
        self.fifo = fifo
        super().__init__(config, command=[BINARY, str(fifo), str(config)],
                         ready="FocusLight GPIO runtime")
        self.writer = os.open(fifo, os.O_WRONLY | os.O_NONBLOCK)

    def edge(self, value):
        os.write(self.writer, value.encode())

    def short(self):
        self.edge("d")
        time.sleep(0.1)
        self.edge("u")
        self.wait(r"\[BUTTON\] SHORT_PRESS")

    def stop(self, sig=signal.SIGTERM):
        self.proc.send_signal(sig)
        self.wait(r"\[SIGNAL\]")
        self.wait(r"\[MOCK GPIO\] closed LOW")
        self.wait(r"All GPIO outputs driven LOW")
        assert self.proc.wait(timeout=3) == 0

    def close(self):
        os.close(self.writer)
        super().close()
        self.fifo.unlink()

def cycle(path, fifo):
    d = HardwareDemo(path, fifo)
    try:
        d.short()
        d.wait(r"\| FOCUS \|")
        d.wait(r"\[MOCK GPIO\] red=1 green=0 buzzer=0")
        # Unlike the previous stage, real output updates now switch RED
        # at every PWM edge rather than merely printing a percentage.
        d.wait(r"\| FOCUS \|.*RED=(?!100%)\d+%")
        d.wait(r"\[MOCK GPIO\] red=0 green=0 buzzer=0")
        d.wait(r"\[MOCK GPIO\] red=1 green=0 buzzer=0")
        d.wait(r"two short beeps")
        d.wait(r"\[MOCK GPIO\] red=0 green=1 buzzer=1")
        d.wait(r"\[MOCK GPIO\] red=0 green=1 buzzer=0")
        d.wait(r"\[MOCK GPIO\] red=0 green=1 buzzer=1")
        d.wait(r"\[MOCK GPIO\] red=0 green=1 buzzer=0")
        d.wait(r"one long beep")
        d.wait(r"\[MOCK GPIO\] red=0 green=0 buzzer=1")
        d.wait(r"\[MOCK GPIO\] red=0 green=0 buzzer=0")
        d.stop()
        print("PASS: GPIO runtime period, PWM edges, green and buzzer outputs")
    finally:
        d.close()

def pause_reset(path, fifo):
    d = HardwareDemo(path, fifo)
    try:
        d.short()
        d.wait(r"\| FOCUS \|")
        d.short()
        paused = d.wait(r"\| PAUSED \|")
        for _ in range(3):
            assert remain(d.wait(r"\| PAUSED \|")) == remain(paused)
        d.short()
        resumed = d.wait(r"\| FOCUS \|")
        assert 0 < remain(resumed) <= remain(paused)
        d.edge("d")
        d.wait(r"\[BUTTON\] LONG_PRESS")
        d.wait(r"\| IDLE \|.*RED=0%.*GREEN=OFF.*BUZZER=OFF")
        d.edge("u")
        time.sleep(0.15)
        d.stop()
        assert sum("[BUTTON] SHORT_PRESS" in line for line in d.log) == 3
        assert sum("[BUTTON] LONG_PRESS" in line for line in d.log) == 1
        print("PASS: physical-mode pause/resume, long reset, no release retrigger")
    finally:
        d.close()

def shutdown(path, fifo):
    d = HardwareDemo(path, fifo)
    try:
        d.short()
        d.wait(r"\| FOCUS \|")
        d.wait(r"\[MOCK GPIO\] red=1 green=0 buzzer=0")
        d.stop(signal.SIGINT)
        assert "[MOCK GPIO] red=0 green=0 buzzer=0" in d.log
        print("PASS: SIGINT while output active drives outputs LOW")
    finally:
        d.close()

def error_cleanup(path, fifo):
    d = HardwareDemo(path, fifo)
    try:
        d.short()
        d.wait(r"\[MOCK GPIO\] red=1 green=0 buzzer=0")
        d.edge("x")  # inject a backend read error
        d.wait(r"GPIO events:")
        d.wait(r"\[MOCK GPIO\] closed LOW")
        d.wait(r"stopped with an error")
        assert d.proc.wait(timeout=3) != 0
        assert "[MOCK GPIO] red=0 green=0 buzzer=0" in d.log
        print("PASS: read failure stops process and cleans up outputs")
    finally:
        d.close()

def main():
    template = Path("config/demo.xml").read_text()
    fast = template.replace('focus_s="10" break_s="5"', 'focus_s="2" break_s="1"')
    fast = fast.replace('reset_ms="2000"', 'reset_ms="300"')
    fast = fast.replace('short_ms="200" long_ms="1000" gap_ms="200"',
                        'short_ms="100" long_ms="250" gap_ms="100"')
    fast = fast.replace('update_ms="1000" pause_blink_ms="500"',
                        'update_ms="100" pause_blink_ms="100"')
    with tempfile.TemporaryDirectory(dir="build") as temp:
        path = Path(temp) / "hardware.xml"
        fifo = Path(temp) / "button"
        path.write_text(fast)
        cycle(path, fifo)
        pause_reset(path, fifo)
        shutdown(path, fifo)
        error_cleanup(path, fifo)
    print("4/4 hardware-mode integration scenarios passed (mock GPIO).")

if __name__ == "__main__":
    main()
