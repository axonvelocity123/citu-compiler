import os
import sys

EPS = 'eps'
END = '$'


def load(path):
    rules = {}
    order = []
    with open(path) as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            left, right = line.split('->')
            left = left.strip()
            order.append(left)
            rules[left] = [alt.split() for alt in right.split('|')]
    return rules, order


def first_of_seq(seq, first, rules):
    out = set()
    for sym in seq:
        if sym == EPS:
            continue
        if sym not in rules:
            out.add(sym)
            return out, False
        out |= first[sym] - {EPS}
        if EPS not in first[sym]:
            return out, False
    return out, True


def compute_first(rules):
    first = {n: set() for n in rules}
    changed = True
    while changed:
        changed = False
        for n, alts in rules.items():
            for alt in alts:
                got, nullable = first_of_seq(alt, first, rules)
                if nullable:
                    got = got | {EPS}
                if not got <= first[n]:
                    first[n] |= got
                    changed = True
    return first


def compute_follow(rules, first, start):
    follow = {n: set() for n in rules}
    follow[start].add(END)
    changed = True
    while changed:
        changed = False
        for n, alts in rules.items():
            for alt in alts:
                for i, sym in enumerate(alt):
                    if sym not in rules:
                        continue
                    rest, nullable = first_of_seq(alt[i + 1:], first, rules)
                    new = set(rest)
                    if nullable:
                        new |= follow[n]
                    if not new <= follow[sym]:
                        follow[sym] |= new
                        changed = True
    return follow


def build_table(rules, first, follow):
    table = {}
    conflicts = []
    for n, alts in rules.items():
        for alt in alts:
            got, nullable = first_of_seq(alt, first, rules)
            keys = set(got)
            if nullable:
                keys |= follow[n]
            for t in keys:
                if (n, t) in table and table[(n, t)] != alt:
                    conflicts.append((n, t, table[(n, t)], alt))
                table[(n, t)] = alt
    return table, conflicts


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), 'grammar.txt')
    rules, order = load(path)
    first = compute_first(rules)
    follow = compute_follow(rules, first, order[0])
    table, conflicts = build_table(rules, first, follow)
    print(f"{'non-terminal':<14}{'FIRST':<60}FOLLOW")
    for n in order:
        f = ' '.join(sorted(first[n]))
        g = ' '.join(sorted(follow[n]))
        print(f"{n:<14}{f:<60}{g}")
    print()
    if conflicts:
        print(f"{len(conflicts)} conflict(s), grammar is not LL(1)")
        for n, t, a, b in conflicts:
            print(f"  {n} on {t}: {' '.join(a)}  |  {' '.join(b)}")
        return 1
    print(f"no conflicts, {len(table)} table entries, grammar is LL(1)")
    return 0


if __name__ == '__main__':
    sys.exit(main())
