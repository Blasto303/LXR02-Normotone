"""Instructions executed by one call, per case: run with it minus run without."""
import subprocess
import sys


def count(*args):
    run = subprocess.run(["qemu-arm", "-cpu", "max", "-one-insn-per-tb", "-d",
                          "exec,nochain", *args], capture_output=True, text=True)
    if run.returncode:
        sys.exit(run.stderr[-500:])
    return run.stderr.count("Trace ")


for case in sys.argv[2:]:
    print(case, count(sys.argv[1], case) - count(sys.argv[1], case, "0"))
