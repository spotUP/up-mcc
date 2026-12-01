#!/usr/bin/env python3
"""Fail when a quoted string in an Installer script is longer than the real C:Installer accepts.

The real Installer aborts with "Symbol or String too long" on a 644-char help string (up-mcc f3f84ab); a 250-char string
works. The exact cap is unverified, so 250 (largest measured good) is the limit. Split long help text into several
quoted parts: Installer concatenates them.
"""
import re
import sys

LIMIT = 250
STRING = re.compile(r'"((?:[^"\\]|\\.)*)"', re.S)


def long_strings(text):
    # Skip ';' comments so quotes inside them are not read as strings.
    code = re.sub(r'("(?:[^"\\]|\\.)*")|;[^\n]*', lambda m: m.group(1) or '', text)
    return [(code.count('\n', 0, m.start()) + 1, len(m.group(1))) for m in STRING.finditer(code) if len(m.group(1)) > LIMIT]


def main(paths):
    bad = 0
    for path in paths:
        with open(path, encoding='latin-1') as f:
            for line, n in long_strings(f.read()):
                print(f'{path}:{line}: string of {n} chars, Installer limit {LIMIT}')
                bad += 1
    return 1 if bad else 0


if __name__ == '__main__':
    assert long_strings('(help "' + 'x' * (LIMIT + 1) + '")') and not long_strings('(help "a" "b") ; "' + 'x' * 300)
    sys.exit(main(sys.argv[1:]))
