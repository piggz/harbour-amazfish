#!/usr/bin/env python3
"""Redact sensitive values in a log file using a user-defined rules file.

Rules file format (one rule per line, '#' starts a comment):

    literal:  TEXT    => REPLACEMENT   (case-insensitive plain text, also matched as hex)
    regex:    PATTERN => REPLACEMENT   (case-sensitive regular expression)
    iregex:   PATTERN => REPLACEMENT   (case-insensitive regular expression)

REPLACEMENT may use backreferences (\\1) for regex rules and the placeholder
{n}, which becomes a running number per distinct matched value. This keeps
values distinguishable (<MAC_1>, <MAC_2>) without revealing them.
"""
import argparse
import re
import sys

# Long runs of hex digits, as written by qDebug() << data.toHex()
HEX_RUN = re.compile(r"\b(?:[0-9A-Fa-f]{2}){16,}\b")


class Rule:
    def __init__(self, lineno, kind, pattern, repl):
        self.lineno = lineno
        self.kind = kind
        self.pattern = pattern
        self.repl = repl
        self.count = 0
        self.seen = {}  # matched value -> running number
        if kind == "literal":
            self.regex = re.compile(re.escape(pattern), re.IGNORECASE)
            # Also look for the literal encoded as hex (as in toHex() output)
            hex_form = pattern.encode("utf-8").hex()
            self.hex_regex = re.compile(re.escape(hex_form), re.IGNORECASE)
            self.hex_repl = "00" * len(pattern.encode("utf-8"))
        else:
            flags = re.IGNORECASE if kind == "iregex" else 0
            self.regex = re.compile(pattern, flags)
            self.hex_regex = None

    def _replace(self, match):
        self.count += 1
        # Regex rules may use backreferences, literal rules are used verbatim
        out = match.expand(self.repl) if self.kind != "literal" else self.repl
        if "{n}" in out:
            key = match.group(0).lower()
            number = self.seen.setdefault(key, len(self.seen) + 1)
            out = out.replace("{n}", str(number))
        return out

    def apply(self, line):
        line = self.regex.sub(self._replace, line)
        if self.hex_regex is not None:
            line, n = self.hex_regex.subn(self.hex_repl, line)
            self.count += n
        return line


def load_rules(path):
    rules = []
    with open(path, encoding="utf-8") as f:
        for lineno, raw in enumerate(f, 1):
            line = raw.rstrip("\n")
            if not line.strip() or line.lstrip().startswith("#"):
                continue
            try:
                kind, rest = line.split(":", 1)
                kind = kind.strip().lower()
                pattern, repl = rest.rsplit("=>", 1)
                pattern = pattern.strip()
                repl = repl.strip()
                if kind not in ("literal", "regex", "iregex"):
                    raise ValueError(f"unknown rule type '{kind}'")
                if not pattern:
                    raise ValueError("empty pattern")
                rules.append(Rule(lineno, kind, pattern, repl))
            except (ValueError, re.error) as e:
                sys.exit(f"{path}:{lineno}: invalid rule: {e}")
    return rules


def strip_hex(line):
    # Replace long hex dumps by a placeholder that only keeps the length
    return HEX_RUN.sub(lambda m: f"<HEX {len(m.group(0)) // 2} bytes>", line)


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("logfile", help="input log file")
    ap.add_argument("-r", "--rules", required=True, help="rules file")
    ap.add_argument("-o", "--output", help="output file (default: stdout)")
    ap.add_argument("--strip-hex", action="store_true",
                    help="replace long hex dumps by a length placeholder")
    ap.add_argument("--report", action="store_true",
                    help="print the number of replacements per rule to stderr")
    args = ap.parse_args()

    rules = load_rules(args.rules)
    out = open(args.output, "w", encoding="utf-8") if args.output else sys.stdout

    with open(args.logfile, encoding="utf-8", errors="replace") as f:
        for line in f:
            for rule in rules:
                line = rule.apply(line)
            if args.strip_hex:
                line = strip_hex(line)
            out.write(line)

    if args.output:
        out.close()

    if args.report:
        for rule in rules:
            print(f"{rule.count:6d}  line {rule.lineno}: {rule.kind}: {rule.pattern}",
                  file=sys.stderr)


if __name__ == "__main__":
    main()