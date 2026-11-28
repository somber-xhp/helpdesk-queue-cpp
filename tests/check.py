import subprocess
import sys
import tempfile
from pathlib import Path

binary = str(Path(sys.argv[1]).resolve())
def session(*commands):
    return subprocess.check_output([binary], input="\n".join(commands)+"\n", text=True)

assert session("serve","undo","print") == "Queue is empty\nNothing to undo\nTotal waiting minutes: 0\n"
adds = tuple(f'add Student{i} Wi-Fi {i}' for i in range(1,9))
def ids(output):
    return [line.split(" | ")[0] for line in output.splitlines() if " | " in line]

assert ids(session(adds[0], "print", "serve", "print")) == ["#1"]
for target in (1,4,8):
    assert ids(session(*adds, f"cancel {target}", "print")) == [
        f"#{i}" for i in range(1,9) if i != target
    ]
assert ids(session(*adds,"serve","serve",*adds[:3],"print")) == [f"#{i}" for i in range(3,12)]
assert ids(session(*adds[:3], "add Extra Printer 10", "serve", "cancel 3",
                   "undo", "undo", "undo", "print")) == ["#1","#2","#3"]
assert "position 2, estimated wait 1 min" in session(*adds[:2],"search id 2","search name Student2")
with tempfile.TemporaryDirectory() as tmp:
    snapshot = Path(tmp)/"saved.csv"
    original = session('add "Lee, Sam" "Wi-Fi" 7','add Alex Printer 4','print')
    session('add "Lee, Sam" "Wi-Fi" 7','add Alex Printer 4',f'save "{snapshot}"')
    restored = session(f'load "{snapshot}"','print')
    assert original.splitlines()[2:] == restored.splitlines()[1:]
    snapshot.write_text("invalid header\n")
    assert ids(session(*adds[:2],f'load "{snapshot}"','print')) == ["#1","#2"]
print("PASS: empty/singleton, capacity growth and circular order, three cancellation positions,")
print("      three undos, search ETA, quoted CSV round trip, invalid load preserves queue")
