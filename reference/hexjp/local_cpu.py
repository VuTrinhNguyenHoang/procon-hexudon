"""One shared CPU allowance for all local engines and their children."""
import os
import fcntl
from contextlib import contextmanager
from pathlib import Path


def available():
    cpus = sorted(os.sched_getaffinity(0))
    # A cgroup v2 ancestor can cap CPU even when affinity covers the whole machine.
    root = Path('/sys/fs/cgroup')
    for line in Path('/proc/self/cgroup').read_text().splitlines():
        if not line.startswith('0::'):
            continue
        group = root / line[3:].lstrip('/')
        while group == root or root in group.parents:
            limit = group / 'cpu.max'
            if limit.is_file():
                quota, period = limit.read_text().split()
                if quota != 'max':
                    cpus = cpus[:max(1, (int(quota) + int(period) - 1) // int(period))]
            group = group.parent
    return cpus


def configure():
    cpus = available()
    os.sched_setaffinity(0, cpus)
    for key in ('HEXA4U_REMOTE', 'HEX_M3_URL', 'HEX_M3_THREADS', 'HEX_LOCAL_PARALLEL',
                'HEX_BENCH_AUX_THREADS'):
        os.environ.pop(key, None)
    os.environ['HEX_SINGLE_HOST'] = '1'
    print(f'local CPUs={cpus} threads={len(cpus)}', flush=True)
    return len(cpus)


def shares(total, jobs):
    """Partition integer compute slots among simultaneous jobs."""
    base, extra = divmod(total, jobs)
    if not base:
        raise ValueError('more simultaneous jobs than CPU slots')
    return [base + (i < extra) for i in range(jobs)]


@contextmanager
def exclusive():
    lock_path = Path(__file__).resolve().parents[1] / '.single.lock'
    with lock_path.open('a') as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            raise SystemExit('A single-host run is already using this machine')
        yield configure()
