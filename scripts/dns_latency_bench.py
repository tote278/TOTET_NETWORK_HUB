"""Paced DNS latency measurements against one explicitly selected LAN Hub."""
import argparse
from collections import Counter
from datetime import datetime
import json
import math
from pathlib import Path
import time

from scripts.blocklist_workflow import lan_ip
from scripts.hardware_smoke import positive, probe


def quantile(ordered, percent):
    return ordered[math.ceil(len(ordered) * percent / 100) - 1] if ordered else None


def describe(rows, requested):
    counts = Counter(row['result'] for row in rows)
    values = sorted(row['latency_ms'] for row in rows if row['result'] == 'ok')
    latency = {f'p{p}': quantile(values, p) for p in (50, 95, 99)}
    return {'requested': requested, 'attempted': len(rows), 'successful': counts.pop('ok', 0),
            'failures': dict(counts), 'latency_ms': latency,
            'meets_target': len(values) == requested and latency['p50'] < 10 and latency['p95'] < 30}


def measure(hub, domain, tcp, blocked, sample_count, warmup_count, interval):
    def request():
        start = time.perf_counter_ns()
        try:
            answer = probe(hub, domain, tcp, time.monotonic() + 2)
            valid = not answer['truncated'] and (answer['rcode'] == 3 if blocked else positive(answer))
            elapsed = round((time.perf_counter_ns() - start) / 1_000_000, 3)
            return {'result': 'ok' if valid else 'unexpected', 'latency_ms': elapsed, 'rcode': answer['rcode']}
        except TimeoutError:
            return {'result': 'timeout'}
        except (OSError, ValueError) as error:
            return {'result': type(error).__name__}

    rows = []
    warm = Counter()
    next_probe = time.perf_counter()
    for i in range(warmup_count + sample_count):
        time.sleep(max(0, next_probe - time.perf_counter()))
        now = time.perf_counter()
        row = request()
        next_probe = now + interval
        if i < warmup_count:
            warm[row['result']] += 1
        else:
            rows.append(row)
        if len(rows) >= 8 and all(recent['result'] != 'ok' for recent in rows[-8:]):
            break
    return {'warmup': dict(warm), 'domain': domain, 'transport': 'tcp' if tcp else 'udp',
            'expected': 'nxdomain' if blocked else 'positive', 'summary': describe(rows, sample_count), 'samples': rows}


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--hub', type=lan_ip, required=True)
    cli.add_argument('--control', type=lan_ip, help='Optional LAN router or upstream control')
    cli.add_argument('--transport', choices=('udp', 'tcp', 'both'), default='both')
    cli.add_argument('--samples', type=int, choices=range(500, 5001), default=500, metavar='500..5000')
    cli.add_argument('--interval-ms', type=int, choices=range(35, 1001), default=40, metavar='35..1000')
    cli.add_argument('--allowed', default='example.com')
    cli.add_argument('--blocked', default='a8.net')
    cli.add_argument('--output', type=Path, required=True)
    args = cli.parse_args()
    if args.control == args.hub:
        cli.error('control must be different from the Hub')
    if args.output.exists():
        cli.error('choose a new output file')
    report = {'started': datetime.now().astimezone().isoformat(timespec='seconds'), 'hub': str(args.hub),
              'control': str(args.control) if args.control else None, 'series': [],
              'minimum_spacing_ms': args.interval_ms, 'measurement': 'one client, one outstanding query, TCP opens per probe'}
    transports = (False, True) if args.transport == 'both' else (args.transport == 'tcp',)
    for tcp in transports:
        workloads = [('hub-allowed', args.hub, args.allowed, False), ('hub-blocked', args.hub, args.blocked, True)]
        if args.control:
            workloads.append(('control-allowed', args.control, args.allowed, False))
        for label, address, domain, blocked in workloads:
            result = measure(address, domain, tcp, blocked, args.samples, 25, args.interval_ms / 1000)
            report['series'].append({'label': label, **result})
            report['updated'] = datetime.now().astimezone().isoformat(timespec='seconds')
            draft = args.output.with_suffix(args.output.suffix + '.tmp')
            draft.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
            draft.replace(args.output)
            print(json.dumps({'label': label, 'transport': result['transport'], **result['summary']}), flush=True)


if __name__ == '__main__':
    main()
