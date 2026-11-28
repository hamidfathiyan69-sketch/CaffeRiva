#!/usr/bin/env python3
"""Re-embed native/NuLimitPyStudio.cs into Setup-NuLimitPy.ps1.

Replaces the PowerShell here-string payload that Write-ProjectFile injects for
the native C# window source. The installer keeps every other embedded file and
byte-for-byte identical logic; only the C# payload changes.
"""
import io
import sys

INSTALLER = "Setup-NuLimitPy.ps1"
CS_PATH = "native/NuLimitPyStudio.cs"

START = "Write-ProjectFile 'native/NuLimitPyStudio.cs' @'\r\n"
END = "\r\n'@\r\n"


def main():
    with io.open(INSTALLER, "r", encoding="utf-8", newline="") as f:
        installer = f.read()

    with io.open(CS_PATH, "r", encoding="utf-8", newline="") as f:
        cs = f.read()

    # Safety checks required by the PowerShell single-quoted here-string.
    if any(b > 127 for b in cs.encode("utf-8")):
        sys.exit("FATAL: " + CS_PATH + " is not pure ASCII")
    for line in cs.split("\n"):
        if line.rstrip("\r").startswith("'@"):
            sys.exit("FATAL: " + CS_PATH + " contains a here-string terminator line")

    payload = cs.replace("\r\n", "\n").replace("\n", "\r\n")
    if not payload.endswith("\r\n"):
        payload += "\r\n"

    start_idx = installer.find(START)
    if start_idx < 0:
        sys.exit("FATAL: start marker not found")
    search_from = start_idx + len(START)
    end_idx = installer.find(END, search_from)
    if end_idx < 0:
        sys.exit("FATAL: end marker not found")

    new_installer = installer[:search_from] + payload + installer[end_idx + 2:]

    with io.open(INSTALLER, "w", encoding="utf-8", newline="") as f:
        f.write(new_installer)

    print("OK payload chars:", len(payload))
    print("OK installer bytes:", len(new_installer.encode("utf-8")))


if __name__ == "__main__":
    main()
