#!/usr/bin/env python3
"""Grammar check only: not PowerShell execution or Docker/VM validation."""
from pathlib import Path
import tree_sitter_powershell
from tree_sitter import Language, Parser

root = Path(__file__).resolve().parents[1]
parser = Parser(Language(tree_sitter_powershell.language()))
failed = False


def errors(node):
    if node.type == "ERROR" or node.is_missing:
        yield node
    for child in node.children:
        yield from errors(child)


paths = [root / "shared" / "Manage-VM.ps1", root / "shared" / "Run.ps1", root / "linux" / "Run.ps1", root / "windows" / "Run.ps1", root / "linux" / "Enable-Clipboard.ps1"]
paths += [root / 'native-linux' / 'Native.Common.ps1', root / 'native-linux' / 'Native-Mint.ps1', root / 'native-linux' / 'tests' / 'Test-Native.ps1']
for path in paths:
    data = path.read_bytes()
    found = list(errors(parser.parse(data).root_node))
    print(path.relative_to(root), "FAILED" if found else "OK")
    for node in found:
        print(f"  line {node.start_point.row + 1}: {data[node.start_byte:node.end_byte]!r}")
    failed |= bool(found)
raise SystemExit(1 if failed else 0)
