#!/usr/bin/env python3
# test_shell.py

import subprocess
import sys
import time

QEMU_CMD = [
    "qemu-system-arm", "-M", "versatilepb", "-nographic", "-serial", "mon:stdio",
    "-device", "loader,file=mini-linux.bin,addr=0x0"
]

CTRL_A_X = b'\x01x'   # Ctrl+A then x  →  QEMU exits immediately


def run_test(name, commands, expected_output):
    """Send commands to QEMU, exit via Ctrl+A x, compare output."""
    input_bytes = "\n".join(commands).encode() + b"\n" + CTRL_A_X

    try:
        result = subprocess.run(
            QEMU_CMD,
            input=input_bytes,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            timeout=15,
        )
    except subprocess.TimeoutExpired:
        print(f"FAIL [{name}]: QEMU timed out")
        return False

    raw = result.stdout.decode(errors="replace")

    # ── clean up the raw output ───────────────────────────────────────────────
    # Serial echo means every typed character comes back, plus prompts like "/$ "
    # Strategy: split into lines, discard prompt lines and blank lines,
    # then strip leading/trailing whitespace from each remaining line.
    actual_lines = []
    for line in raw.splitlines():
        stripped = line.strip()
        # skip empty lines and lines that are just a shell prompt
        if not stripped:
            continue
        if stripped.endswith("$ ") or stripped.endswith("$"):
            # could be a prompt-only line; skip
            # but if there's output after the prompt on the same line (echoed cmd),
            # also skip — we only care about command *output*, not echoed input
            continue
        actual_lines.append(stripped)

    expected_lines = [l.strip() for l in expected_output.strip().splitlines() if l.strip()]

    if actual_lines == expected_lines:
        print(f"PASS [{name}]")
        return True
    else:
        print(f"FAIL [{name}]")
        print(f"  Expected : {expected_lines}")
        print(f"  Actual   : {actual_lines}")
        return False


def run_test_debug(name, commands, expected_output):
    """Same as run_test but also prints raw QEMU output — useful for calibrating."""
    input_bytes = "\n".join(commands).encode() + b"\n" + CTRL_A_X

    try:
        result = subprocess.run(
            QEMU_CMD,
            input=input_bytes,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            timeout=15,
        )
    except subprocess.TimeoutExpired:
        print(f"FAIL [{name}]: QEMU timed out")
        return False

    raw = result.stdout.decode(errors="replace")
    print(f"\n=== RAW OUTPUT for [{name}] ===")
    print(repr(raw))
    print("=== END RAW ===\n")
    return run_test(name, commands, expected_output)


# ── TEST DEFINITIONS ──────────────────────────────────────────────────────────

tests = []

# ── ls ────────────────────────────────────────────────────────────────────────

tests.append(("ls empty dir", [
    "ls",
], ""))

tests.append(("ls after mkdir", [
    "mkdir dir1",
    "ls",
], """
dir1
"""))

tests.append(("ls nonexistent", [
    "ls nosuchfile",
], """
ls: nosuchfile: No such file or directory
"""))

# ── mkdir ─────────────────────────────────────────────────────────────────────

tests.append(("mkdir basic", [
    "mkdir dir1",
    "ls",
], """
dir1
"""))

tests.append(("mkdir duplicate", [
    "mkdir dir1",
    "mkdir dir1",
], """
mkdir: dir1: File exists
"""))

tests.append(("mkdir nested", [
    "mkdir dir1",
    "mkdir dir1/dir2",
    "cd dir1",
    "ls",
], """
dir2
"""))

# ── cd / pwd ──────────────────────────────────────────────────────────────────

tests.append(("cd basic", [
    "mkdir dir1",
    "cd dir1",
    "pwd",
], """
/dir1
"""))

tests.append(("cd nonexistent", [
    "cd nosuchdir",
], """
cd: nosuchdir: No such file or directory
"""))

tests.append(("cd dotdot", [
    "mkdir dir1",
    "cd dir1",
    "cd ..",
    "pwd",
], """
/
"""))

tests.append(("cd dotdot chain from root stays root", [
    "cd ../..",
    "pwd",
], """
/
"""))

tests.append(("cd into nonexistent nested", [
    "cd ../.s",
], """
cd: ../.s: No such file or directory
"""))

tests.append(("cd into file fails", [
    "echo hi > file1",
    "cd file1",
], """
cd: file1: Not a directory
"""))

# ── rm ────────────────────────────────────────────────────────────────────────

tests.append(("rm file works", [
    "echo hi > file1",
    "rm file1",
    "ls",
], ""))

tests.append(("rm nonexistent", [
    "rm nosuchfile",
], """
rm: nosuchfile: No such file or directory
"""))

tests.append(("rm directory fails", [
    "mkdir dir1",
    "rm dir1",
], """
rm: dir1: Is a directory
"""))

tests.append(("rm dot", [
    "rm .",
], """
rm: .: Is a directory
"""))

tests.append(("rm dotdot", [
    "rm ..",
], """
rm: ..: Is a directory
"""))

tests.append(("rm slash", [
    "rm /",
], """
rm: /: Is a directory
"""))

tests.append(("rm dir with dot suffix", [
    "mkdir dir1",
    "rm dir1/.",
], """
rm: dir1/.: Is a directory
"""))

tests.append(("rm triple slash", [
    "rm ///",
], """
rm: ///: Is a directory
"""))

# ── cat ───────────────────────────────────────────────────────────────────────

tests.append(("cat basic", [
    "echo hello > file1",
    "cat file1",
], """
hello
"""))

tests.append(("cat nonexistent", [
    "cat nosuchfile",
], """
cat: nosuchfile: No such file or directory
"""))

tests.append(("cat multiple files", [
    "echo aaa > f1",
    "echo bbb > f2",
    "cat f1 f2",
], """
aaa
bbb
"""))

# ── I/O redirection ───────────────────────────────────────────────────────────

tests.append(("stdout redirect >", [
    "echo hello > file1",
    "cat file1",
], """
hello
"""))

tests.append(("stdout redirect > truncates", [
    "echo first > file1",
    "echo second > file1",
    "cat file1",
], """
second
"""))

tests.append(("stdout append >>", [
    "echo line1 > file1",
    "echo line2 >> file1",
    "cat file1",
], """
line1
line2
"""))

tests.append(("stderr redirect 2>", [
    "ls nosuchfile 2> err.txt",
    "cat err.txt",
], """
ls: nosuchfile: No such file or directory
"""))

tests.append(("stderr append 2>>", [
    "ls nofile1 2> err.txt",
    "ls nofile2 2>> err.txt",
    "cat err.txt",
], """
ls: nofile1: No such file or directory
ls: nofile2: No such file or directory
"""))

tests.append(("stdin redirect <", [
    "echo hello > input.txt",
    "cat < input.txt",
], """
hello
"""))

tests.append(("stdout redirect does not print to terminal", [
    "echo hello > file1",
], ""))

# ── combined ─────────────────────────────────────────────────────────────────

tests.append(("mkdir cd ls rm sequence", [
    "mkdir dir1",
    "cd dir1",
    "echo content > file1",
    "ls",
    "rm file1",
    "ls",
    "cd ..",
    "rm dir1",       # should fail — still a directory
], """
file1
rm: dir1: Is a directory
"""))

tests.append(("nested dirs and paths", [
    "mkdir a",
    "mkdir a/b",
    "echo deep > a/b/file.txt",
    "cat a/b/file.txt",
], """
deep
"""))


# ── RUNNER ────────────────────────────────────────────────────────────────────

if __name__ == "__main__":
    debug_mode = "--debug" in sys.argv

    passed = 0
    for t in tests:
        if debug_mode:
            passed += run_test_debug(*t)
        else:
            passed += run_test(*t)

    total = len(tests)
    print(f"\n{passed}/{total} tests passed")
    sys.exit(0 if passed == total else 1)