#!/usr/bin/env python3
# test_shell.py
# Requires: pip install pexpect

import sys
import pexpect

QEMU_CMD = (
    "qemu-system-arm -M versatilepb -nographic -serial mon:stdio "
    "-device loader,file=mini-linux.bin,addr=0x0"
)

PROMPT = r"\$\s"   # matches "$ " at end of any prompt like "/$ " or "/dir1$ "
TIMEOUT = 10


def collect_output(child, commands):
    """Run commands, return list of output lines (no echoed cmds, no prompts)."""
    actual_lines = []
    for cmd in commands:
        child.sendline(cmd)
        child.expect(PROMPT)
        raw = child.before
        for line in raw.splitlines():
            stripped = line.strip()
            if not stripped:
                continue
            if stripped == cmd.strip():
                continue
            actual_lines.append(stripped)
    return actual_lines


def run_test(name, commands, expected_output):
    expected_lines = [l.strip() for l in expected_output.strip().splitlines() if l.strip()]

    try:
        child = pexpect.spawn(QEMU_CMD, encoding="utf-8", timeout=TIMEOUT)
        child.expect(PROMPT)   # wait for initial boot prompt

        actual_lines = collect_output(child, commands)

        child.sendcontrol('a')
        child.send('x')        # Ctrl+A x -> quit QEMU
        child.close()

    except pexpect.TIMEOUT:
        print(f"FAIL [{name}]: timed out waiting for prompt")
        try: child.close(force=True)
        except Exception: pass
        return False
    except pexpect.EOF:
        print(f"FAIL [{name}]: QEMU exited unexpectedly")
        try: child.close(force=True)
        except Exception: pass
        return False

    if actual_lines == expected_lines:
        print(f"PASS [{name}]")
        return True
    else:
        print(f"FAIL [{name}]")
        print(f"  Expected : {expected_lines}")
        print(f"  Actual   : {actual_lines}")
        return False


def run_test_debug(name, commands, expected_output):
    """Like run_test but prints raw pexpect output per command."""
    try:
        child = pexpect.spawn(QEMU_CMD, encoding="utf-8", timeout=TIMEOUT)
        child.expect(PROMPT)
        print(f"\n=== DEBUG [{name}] ===")
        for cmd in commands:
            child.sendline(cmd)
            child.expect(PROMPT)
            print(f"  CMD: {repr(cmd)}")
            print(f"  RAW: {repr(child.before)}")
        child.sendcontrol('a')
        child.send('x')
        child.close()
    except (pexpect.TIMEOUT, pexpect.EOF) as e:
        print(f"  ERROR: {e}")
        try: child.close(force=True)
        except Exception: pass
    print("=== END DEBUG ===\n")
    return run_test(name, commands, expected_output)


# ── TEST DEFINITIONS ──────────────────────────────────────────────────────────

tests = []

# ── ls ───────────────────────────────────────────────────────────────────────

tests.append(("ls empty dir", [
    "ls",
], ""))

tests.append(("ls after mkdir", [
    "mkdir dir1",
    "ls",
], "dir1"))

tests.append(("ls nonexistent", [
    "ls nosuchfile",
], "ls: nosuchfile: No such file or directory"))

# ── mkdir ────────────────────────────────────────────────────────────────────

tests.append(("mkdir basic", [
    "mkdir dir1",
    "ls",
], "dir1"))

tests.append(("mkdir duplicate", [
    "mkdir dir1",
    "mkdir dir1",
], "mkdir: dir1: File exists"))

tests.append(("mkdir nested", [
    "mkdir dir1",
    "mkdir dir1/dir2",
    "cd dir1",
    "ls",
], "dir2"))

# ── cd / pwd ─────────────────────────────────────────────────────────────────

tests.append(("cd basic", [
    "mkdir dir1",
    "cd dir1",
    "pwd",
], "/dir1"))

tests.append(("cd nonexistent", [
    "cd nosuchdir",
], "cd: nosuchdir: No such file or directory"))

tests.append(("cd dotdot", [
    "mkdir dir1",
    "cd dir1",
    "cd ..",
    "pwd",
], "/"))

tests.append(("cd dotdot chain from root stays root", [
    "cd ../..",
    "pwd",
], "/"))

tests.append(("cd into nonexistent nested", [
    "cd ../.s",
], "cd: ../.s: No such file or directory"))

tests.append(("cd into file fails", [
    "echo hi > file1",
    "cd file1",
], "cd: file1: Not a directory"))

# ── rm ───────────────────────────────────────────────────────────────────────

tests.append(("rm file works", [
    "echo hi > file1",
    "rm file1",
    "ls",
], ""))

tests.append(("rm nonexistent", [
    "rm nosuchfile",
], "rm: nosuchfile: No such file or directory"))

tests.append(("rm directory fails", [
    "mkdir dir1",
    "rm dir1",
], "rm: dir1: Is a directory"))

tests.append(("rm dot", [
    "rm .",
], "rm: .: Is a directory"))

tests.append(("rm dotdot", [
    "rm ..",
], "rm: ..: Is a directory"))

tests.append(("rm slash", [
    "rm /",
], "rm: /: Is a directory"))

tests.append(("rm dir with dot suffix", [
    "mkdir dir1",
    "rm dir1/.",
], "rm: dir1/.: Is a directory"))

tests.append(("rm triple slash", [
    "rm ///",
], "rm: ///: Is a directory"))

# ── cat ──────────────────────────────────────────────────────────────────────

tests.append(("cat basic", [
    "echo hello > file1",
    "cat file1",
], "hello"))

tests.append(("cat nonexistent", [
    "cat nosuchfile",
], "cat: nosuchfile: No such file or directory"))

tests.append(("cat multiple files", [
    "echo aaa > f1",
    "echo bbb > f2",
    "cat f1 f2",
], """
aaa
bbb
"""))

# ── I/O redirection ──────────────────────────────────────────────────────────

tests.append(("stdout redirect >", [
    "echo hello > file1",
    "cat file1",
], "hello"))

tests.append(("stdout redirect > truncates", [
    "echo first > file1",
    "echo second > file1",
    "cat file1",
], "second"))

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
], "ls: nosuchfile: No such file or directory"))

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
], "hello"))

tests.append(("stdout redirect silent", [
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
    "rm dir1",
], """
file1
rm: dir1: Is a directory
"""))

tests.append(("nested dirs and paths", [
    "mkdir a",
    "mkdir a/b",
    "echo deep > a/b/file.txt",
    "cat a/b/file.txt",
], "deep"))


# ── RUNNER ────────────────────────────────────────────────────────────────────

if __name__ == "__main__":
    debug_mode = "--debug" in sys.argv

    try:
        import pexpect as _
    except ImportError:
        print("ERROR: pexpect not installed. Run: pip install pexpect")
        sys.exit(1)

    passed = 0
    for t in tests:
        if debug_mode:
            passed += run_test_debug(*t)
        else:
            passed += run_test(*t)

    total = len(tests)
    print(f"\n{passed}/{total} tests passed")
    sys.exit(0 if passed == total else 1)