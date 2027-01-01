"""Reads the perf_*.csv files the game writes with perf=1 (see PROFILING.md).

  python tools/perf-report.py logs/perf_X.csv [more.csv ...] [--from S] [--to S]

One file: what the machine is, where a frame's time goes, what made frames late, the
worst ones. Several: the same numbers side by side, for comparing settings.
Only frames with 3D drawing count; --from and --to are seconds since the start.
"""
import argparse, collections, csv

MS = ('frame hold walk starve draw hash upload compile ring zpass trap present game_cpu gate_wait apu_mmio timer_log '
      'gpu_span gpu_tail gpu_opaque gpu_blend gpu_post gpu_small gpu_copy gpu_out').split()
N = ('vblanks interval flips draws d_blend d_wdepth d_post d_small copies stretches shaders textures rt_uploads hash_kb upload_kb '
     'sets sets_same maps discards consts consts_same zreads traps faults_apu faults_gpu kpixels kprims').split()


def load(path, lo, hi):
    notes, lines = [], []
    with open(path, encoding='utf-8', errors='replace') as f:
        for l in f:
            (notes if l.startswith('#') else lines).append(l)
    rows = []
    for r in csv.DictReader(lines):
        try:
            rows.append({k: v if k == 'why' else float(v) for k, v in r.items()})
        except (TypeError, ValueError):
            pass                                    # the last line of a stopped run
    rows = [r for r in rows[1:] if r['draws'] > 0 and lo <= r['at_ms'] / 1000 <= hi]
    return notes, rows


def pct(v, p):
    v = sorted(v)
    return v[min(len(v) - 1, int(len(v) * p))] if v else 0.0


def main():
    a = argparse.ArgumentParser()
    a.add_argument('files', nargs='+')
    a.add_argument('--from', dest='lo', type=float, default=0)
    a.add_argument('--to', dest='hi', type=float, default=1e9)
    a = a.parse_args()
    runs = [(f,) + load(f, a.lo, a.hi) for f in a.files]
    runs = [r for r in runs if r[2] or print(r[0], ': no frames in that range')]
    if not runs:
        return

    if len(runs) > 1:
        print('average per frame' + ''.join(f'{"[%d]" % i:>11}' for i in range(len(runs))))
        for i, (f, _, _) in enumerate(runs):
            print(f'  [{i}] {f}')
        print(f'  {"frames":14}' + ''.join(f'{len(r):11d}' for _, _, r in runs))
        print(f'  {"fps":14}' + ''.join(f'{1000 * len(r) / max(1e-9, sum(x["frame"] for x in r)):11.1f}' for _, _, r in runs))
        print(f'  {"late %":14}' + ''.join(f'{100 * sum(x["frame"] >= 25 for x in r) / len(r):11.2f}' for _, _, r in runs))
        for p in (.99, .999):
            print(f'  {"frame p%g" % (p * 100):14}' + ''.join(f'{pct([x["frame"] for x in r], p):11.2f}' for _, _, r in runs))
        for k in MS + N:
            v = [sum(x[k] for x in r) / len(r) for _, _, r in runs]
            if any(v):
                print(f'  {k:14}' + ''.join(f'{x:11.2f}' for x in v))
        return

    _, notes, rows = runs[0]
    for l in notes:
        if not l.startswith('# threads'):
            print(l.rstrip())
    t = sum(r['frame'] for r in rows)
    late = [r for r in rows if r['frame'] >= 25]
    print(f'\n{len(rows)} frames, {1000 * len(rows) / t:.1f} fps, {len(late)} late ({100 * len(late) / len(rows):.2f}%), '
          f'sound ran dry {sum(r["audio_dry"] for r in rows):.0f} times, '
          f'renderer changed core {sum(x["cpu"] != y["cpu"] for x, y in zip(rows, rows[1:])):d} times')
    print(f'\n{"ms":12}{"average":>9}{"p50":>9}{"p95":>9}{"p99":>9}{"worst":>9}{"when late":>11}')
    for k in MS:
        v = [r[k] for r in rows]
        if any(v):
            print(f'{k:12}{sum(v) / len(v):9.2f}{pct(v, .5):9.2f}{pct(v, .95):9.2f}{pct(v, .99):9.2f}{max(v):9.2f}'
                  f'{sum(r[k] for r in late) / len(late) if late else 0:11.2f}')
    print(f'\n{"a frame":12}{"average":>10}{"p99":>10}{"when late":>11}')
    for k in N:
        v = [r[k] for r in rows]
        if any(v):
            print(f'{k:12}{sum(v) / len(v):10.1f}{pct(v, .99):10.0f}{sum(r[k] for r in late) / len(late) if late else 0:11.1f}')
    print('\nwhat made frames late')
    lost = collections.Counter()
    for r in late:
        lost[r['why'] or '?'] += r['frame'] - 1000 / 60
    for w, ms in lost.most_common():
        print(f'  {w:20}{sum(r["why"] == w for r in late):6} frames {ms:9.0f} ms lost')
    print('\nworst frames')
    for r in sorted(rows, key=lambda r: -r['frame'])[:12]:
        top = sorted(((r[k], k) for k in 'starve draw compile upload hash ring zpass trap present gate_wait apu_mmio timer_log gpu_span'.split()), reverse=True)[:4]
        print(f'  {r["at_ms"] / 1000:8.2f} s {r["frame"]:7.1f} ms  {r["why"] or "-":18}' + '  '.join(f'{k} {v:.1f}' for v, k in top))
    marks = [r for r in rows if r['mark']]
    for r in marks:
        near = [x for x in rows if r['at_ms'] - 3000 <= x['at_ms'] <= r['at_ms']]
        c = collections.Counter(x['why'] for x in near if x['why'])
        print(f'F9 at {r["at_ms"] / 1000:.1f} s: {sum(x["frame"] >= 25 for x in near)} late in the 3 s before, '
              f'worst {max(x["frame"] for x in near):.1f} ms {dict(c)}')
    th = [l for l in notes if l.startswith('# threads')]
    if th:
        print('\nbusy threads, share of one core: ' + th[len(th) // 2].split('|', 1)[-1].strip())


main()
