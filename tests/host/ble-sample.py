"""Offline US HID check. Never connects to a device."""
from pathlib import Path
import re
source = (Path(__file__).resolve().parents[2] / "src/Diagnostics/BleTrial.cpp").read_text()
codes = re.search(r'usage\[\]=\{([^}]+)\}', source).group(1)
def decode(n):
    key = n & 127
    if 4 <= key <= 29:
        return chr((65 if n & 128 else 97) + key - 4)
    return {34:'5', 162:'%', 159:'@', 160:'#', 180:'"', 184:'?'}[n]
assert ''.join(decode(int(n,0)) for n in codes.split(',')) == 'BbZzCcMm%5@#"?'
print("PASS 14 US HID usages, no Enter")
