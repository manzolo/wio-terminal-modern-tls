"""Tests of tools/gen_channels.py: transmit frequency from the shift, tone, ASCII output, quoting."""
import importlib.util
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location("gen", ROOT / "tools/gen_channels.py")
gen = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gen)

errors = 0
def check(cond, name):
    global errors
    print(("ok  " if cond else "ERR ") + name)
    errors += not cond

check(abs(gen.tx_freq({"freq": 145.75, "duplex": "-", "offset": 0.6}) - 145.15) < 1e-9, "repeater -600 kHz")
check(abs(gen.tx_freq({"freq": 430.1, "duplex": "+", "offset": 1.6}) - 431.7) < 1e-9, "repeater +1.6 MHz")
check(gen.tx_freq({"freq": 145.5, "duplex": "", "offset": 0}) == 145.5, "simplex")
out = gen.generate([{"n": 7, "name": "X", "freq": 145.7875, "duplex": "-", "offset": 0.6, "tone": 79.7,
                     "where": 'il più "alto"', "confidence": "low"}])
check("145787500L, 145187500L, 797" in out, "Hz values and tone x10")
check(out.isascii(), "output is ASCII")
check('il piu\' \\"alto\\"' in out, "accents and quotes escaped")
print("\nall ok" if not errors else f"\n{errors} FAILED")
sys.exit(1 if errors else 0)
