"""Read one local Unreal log and optionally export confirmed initiative rows."""
import argparse
import collections
import csv
import math
from pathlib import Path
import sys


def parse(lines):
    seen = set()
    rows, errors = [], []
    counts = collections.Counter()
    last_time = -1.
    for number, line in enumerate(lines, 1):
        if 'LSClashV1 ' not in line:
            for tag in ('LSClashPlan', 'LSClashProbe', 'LSClashSkip'):
                if tag + ' ' in line:
                    counts[tag] += 1
            continue
        try:
            parts = line.split('LSClashV1 ', 1)[1].split()
            raw = dict(item.split('=', 1) for item in parts if '=' in item)
            row = {'line': number, 't': float(raw['t']), 'swing': int(raw['swing']),
                   'serial': int(raw['serial']), 'outcome': raw['outcome'],
                   'reliable': int(raw['reliable']), 'windowMs': float(raw['windowMs']),
                   'gap': float(raw['gap']), 'dead': float(raw['dead'])}
            for name in ('speedCMs', 'phase', 'mass', 'score', 'recoveryMs', 'kickCM'):
                a, b = map(float, raw[name].split(','))
                row['you_' + name], row['enemy_' + name] = a, b
            if not all(math.isfinite(x) for x in row.values() if isinstance(x, float)):
                raise ValueError('nonfinite')
            key = (raw['player'], row['swing'], raw['enemy'], row['serial'])
            if row['t'] < last_time:
                seen.clear()  # new PIE world
            last_time = row['t']
            if key in seen:
                raise ValueError('duplicate pair')
            seen.add(key)
            a, b = row['you_score'], row['enemy_score']
            if min(a, b) < 0 or abs(a+b-1) > .00002 or abs(a-b-row['gap']) > .00002:
                raise ValueError('invalid scores')
            outcome = row['outcome']
            ra, rb = row['you_recoveryMs'], row['enemy_recoveryMs']
            expected = 'MUTUAL' if ra == rb else 'PLAYER' if ra < rb else 'ENEMY'
            if outcome != expected or min(ra, rb) <= 0:
                raise ValueError('recovery order')
            if not row['reliable'] and outcome != 'MUTUAL':
                raise ValueError('advantage without a usable sample')
            if abs(abs(row['gap']) - row['dead']) > .00051:
                predicted = 'MUTUAL' if abs(row['gap']) <= row['dead'] else 'PLAYER' if a > b else 'ENEMY'
                if outcome != predicted:
                    raise ValueError('margin and result disagree')
            rows.append(row)
            counts[outcome] += 1
            counts['fallback'] += not row['reliable']
        except (ValueError, KeyError, OverflowError) as error:
            errors.append(f'line {number} - {error}')
    return rows, counts, errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    parser.add_argument('--csv', type=Path, help='new output file')
    args = parser.parse_args()
    with args.log.open(encoding='utf-8-sig', errors='replace') as source:
        rows, counts, errors = parse(source)
    print(f'{len(rows)} valid direct clashes | {len(errors)} flagged')
    for name in ('PLAYER', 'MUTUAL', 'ENEMY', 'fallback', 'LSClashPlan', 'LSClashProbe', 'LSClashSkip'):
        print(f'{name:14} {counts[name]}')
    for error in errors:
        print(error, file=sys.stderr)
    if args.csv and rows:
        with args.csv.open('x', encoding='utf-8', newline='') as out:
            writer = csv.DictWriter(out, fieldnames=rows[0])
            writer.writeheader()
            writer.writerows(rows)
    return 1 if errors else 0


if __name__ == '__main__':
    sys.exit(main())
