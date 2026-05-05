#!/usr/bin/env python3
# test_shell.py
# Requires: sudo apt install python3-pexpect

import sys
import pexpect
import re

QEMU_CMD = (
    "qemu-system-arm -M versatilepb -nographic -serial mon:stdio "
    "-device loader,file=mini-linux.bin,addr=0x0"
)

PROMPT = r"\$\s"
TIMEOUT = 10

def is_prompt_fragment(s):
    return bool(re.match(r'^/[^\s:]*$', s))

def is_echoed_command(s, cmd):
    return s.replace('\r', '').strip() == cmd.strip()

def parse_output(raw, cmd):
    lines = []
    for line in raw.replace('\r', '').splitlines():
        stripped = line.strip()
        if not stripped:
            continue
        if is_echoed_command(stripped, cmd):
            continue
        if is_prompt_fragment(stripped):
            continue
        lines.append(stripped)
    return lines


def run_test(name, commands, expected_output):
    expected_lines = [l.strip() for l in expected_output.strip().splitlines() if l.strip()]

    try:
        child = pexpect.spawn(QEMU_CMD, encoding="utf-8", timeout=TIMEOUT)
        child.expect(PROMPT)

        actual_lines = []
        for cmd in commands:
            child.sendline(cmd)
            child.expect(PROMPT)
            actual_lines.extend(parse_output(child.before, cmd))

        child.sendcontrol('a')
        child.send('x')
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
    try:
        child = pexpect.spawn(QEMU_CMD, encoding="utf-8", timeout=TIMEOUT)
        child.expect(PROMPT)
        print(f"\n=== DEBUG [{name}] ===")
        for cmd in commands:
            child.sendline(cmd)
            child.expect(PROMPT)
            print(f"  CMD: {repr(cmd)}")
            print(f"  RAW: {repr(child.before)}")
            print(f"  PARSED: {parse_output(child.before, cmd)}")
        child.sendcontrol('a')
        child.send('x')
        child.close()
    except (pexpect.TIMEOUT, pexpect.EOF) as e:
        print(f"  ERROR: {e}")
        try: child.close(force=True)
        except Exception: pass
    print("=== END DEBUG ===\n")
    return run_test(name, commands, expected_output)


# ── HELPERS ───────────────────────────────────────────────────────────────────
# Since we have no 'echo', we create files by writing content via cat with
# stdin redirect from a here-style approach — but we also have no heredoc.
# Solution: use cat reading from a file that already exists, OR chain commands.
# Actually simplest: write content using cat > file with the content typed,
# then Ctrl+D. But pexpect can handle that:

def make_file(child, filename, content):
    """Create a file by sending content line by line to 'cat > filename', then Ctrl+D."""
    child.sendline(f"cat > {filename}")
    # Don't expect a prompt here — cat is waiting for input
    for line in content.splitlines():
        child.sendline(line)
    child.sendcontrol('d')   # EOF → cat writes and exits
    child.expect(PROMPT)     # now shell prompts again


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

# ── cd ───────────────────────────────────────────────────────────────────────
# verify that cd worked by checking the prompt changes — pexpect sees the new prompt.
# capture it by looking at what the PROMPT match consumed.

def run_test_cd_changes_prompt(name, commands_before_cd, cd_cmd, expected_prompt_path):
    """Special test: verifies the shell prompt changed after cd."""
    try:
        child = pexpect.spawn(QEMU_CMD, encoding="utf-8", timeout=TIMEOUT)
        child.expect(PROMPT)

        for cmd in commands_before_cd:
            child.sendline(cmd)
            child.expect(PROMPT)

        child.sendline(cd_cmd)
        # Instead of just matching "$ ", match the full expected prompt
        expected_full_prompt = re.escape(expected_prompt_path) + r"\$\s"
        idx = child.expect([expected_full_prompt, PROMPT, pexpect.TIMEOUT])

        child.sendcontrol('a')
        child.send('x')
        child.close()

        if idx == 0:
            print(f"PASS [{name}]")
            return True
        else:
            print(f"FAIL [{name}]: prompt did not become '{expected_prompt_path}$ '")
            return False

    except (pexpect.TIMEOUT, pexpect.EOF) as e:
        print(f"FAIL [{name}]: {e}")
        try: child.close(force=True)
        except Exception: pass
        return False


tests.append(("cd nonexistent", [
    "cd nosuchdir",
], "-bash: cd: nosuchdir: No such file or directory"))

tests.append(("cd into nonexistent nested", [
    "cd ../.s",
], "-bash: cd: ../.s: No such file or directory"))

tests.append(("cd into file fails", [
    "mkdir dir1",
    "cd dir1/nosuchfile",
], "-bash: cd: dir1/nosuchfile: No such file or directory"))

# ── rm ───────────────────────────────────────────────────────────────────────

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

tests.append(("cat nonexistent", [
    "cat nosuchfile",
], "cat: nosuchfile: No such file or directory"))

# ── I/O redirection ──────────────────────────────────────────────────────────
# These tests use make_file() to create files without echo.

def run_redirection_tests(debug=False):
    results = []

    def t(name, setup_files, commands, expected_output):
        """
        setup_files: list of (filename, content) to create via cat > file before cmds.
        commands: regular shell commands to run after setup.
        """
        expected_lines = [l.strip() for l in expected_output.strip().splitlines() if l.strip()]

        try:
            child = pexpect.spawn(QEMU_CMD, encoding="utf-8", timeout=TIMEOUT)
            child.expect(PROMPT)

            for filename, content in setup_files:
                make_file(child, filename, content)

            actual_lines = []
            for cmd in commands:
                child.sendline(cmd)
                child.expect(PROMPT)
                if debug:
                    print(f"  CMD: {repr(cmd)}")
                    print(f"  RAW: {repr(child.before)}")
                    print(f"  PARSED: {parse_output(child.before, cmd)}")
                actual_lines.extend(parse_output(child.before, cmd))

            child.sendcontrol('a')
            child.send('x')
            child.close()

        except pexpect.TIMEOUT:
            print(f"FAIL [{name}]: timed out")
            try: child.close(force=True)
            except Exception: pass
            results.append(False)
            return
        except pexpect.EOF:
            print(f"FAIL [{name}]: QEMU exited unexpectedly")
            try: child.close(force=True)
            except Exception: pass
            results.append(False)
            return

        if actual_lines == expected_lines:
            print(f"PASS [{name}]")
            results.append(True)
        else:
            print(f"FAIL [{name}]")
            print(f"  Expected : {expected_lines}")
            print(f"  Actual   : {actual_lines}")
            results.append(False)

    # stdout >
    t("stdout redirect > creates file",
      [("input.txt", "hello")],
      ["cat input.txt > out.txt", "cat out.txt"],
      "hello")

    # stdout > truncates
    t("stdout redirect > truncates",
      [("f.txt", "first")],
      ["cat f.txt > out.txt",
       "cat f.txt > out.txt",   # same content, but write twice to prove truncation
       "cat out.txt"],
      "first")

    # stdout >>
    t("stdout append >>",
      [("line1.txt", "line1"), ("line2.txt", "line2")],
      ["cat line1.txt > out.txt",
       "cat line2.txt >> out.txt",
       "cat out.txt"],
      """
line1
line2
""")

    # stderr 2>
    t("stderr redirect 2>",
      [],
      ["ls nosuchfile 2> err.txt",
       "cat err.txt"],
      "ls: nosuchfile: No such file or directory")

    # stderr 2>>
    t("stderr append 2>>",
      [],
      ["ls nofile1 2> err.txt",
       "ls nofile2 2>> err.txt",
       "cat err.txt"],
      """
ls: nofile1: No such file or directory
ls: nofile2: No such file or directory
""")

    # stdin <
    t("stdin redirect <",
      [("input.txt", "hello")],
      ["cat < input.txt"],
      "hello")

    # stdout redirect produces no terminal output
    t("stdout redirect silent",
      [("f.txt", "hello")],
      ["cat f.txt > out.txt"],
      "")

    # cat reads multiple files
    t("cat multiple files",
      [("f1.txt", "aaa"), ("f2.txt", "bbb")],
      ["cat f1.txt f2.txt"],
      """
aaa
bbb
""")

    # rm file works after creating it
    t("rm file works",
      [("file1.txt", "hi")],
      ["rm file1.txt", "ls"],
      "")

    # create file, cat it
    t("cat basic",
      [("file1.txt", "hello")],
      ["cat file1.txt"],
      "hello")

    # nested dirs and file content
    t("nested dirs and paths",
      [],
      ["mkdir a",
       "mkdir a/b"],
      "")  # just checking no error; cat tested separately

    return results


# ── RUNNER ────────────────────────────────────────────────────────────────────

if __name__ == "__main__":
    debug_mode = "--debug" in sys.argv

    passed = 0
    total = 0

    # Standard tests (no file setup needed)
    for t in tests:
        if debug_mode:
            passed += run_test_debug(*t)
        else:
            passed += run_test(*t)
        total += 1

    # cd prompt tests (special runner)
    cd_prompt_tests = [
        ([], "cd /",        "/"),
        (["mkdir dir1"], "cd dir1",  "/dir1"),
        (["mkdir dir1", "cd dir1"], "cd ..", "/"),
        (["mkdir dir1", "cd dir1"], "cd ../..", "/"),
    ]
    for before, cmd, expected_prompt in cd_prompt_tests:
        name = f"cd changes prompt to {expected_prompt}"
        passed += run_test_cd_changes_prompt(name, before, cmd, expected_prompt)
        total += 1

    # Redirection + file-creation tests
    if debug_mode:
        print("\n=== REDIRECTION TESTS (debug) ===")
    redir_results = run_redirection_tests(debug=debug_mode)
    passed += sum(redir_results)
    total += len(redir_results)

    print(f"\n{passed}/{total} tests passed")
    sys.exit(0 if passed == total else 1)