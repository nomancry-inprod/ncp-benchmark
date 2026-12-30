"""Compare release executables. No network needed once the tools are installed."""
from pathlib import Path
import tempfile
import argparse, datetime, hashlib, json, math, os, platform, random, shutil, statistics, subprocess, time

ROOT = Path(__file__).resolve().parent
EXPECTED = dict(fib=39088169, primes=17984, collatz=22938602, hashmap=24498425, json_rt=300070000, mt_collatz=131434424)
LANGS = ['release', 'before', 'nc', 'blood']
TOOLS = {'release': 'nc', 'before': os.getenv('NC_BEFORE', 'nc-before'),
         'nc': os.getenv('NC_AFTER', 'nc-after'), 'blood': 'blood', 'clang': 'clang'}
# Each binary occupies each position once per four rounds.
ORDERS = [(0,1,3,2), (1,2,0,3), (2,3,1,0), (3,0,2,1)]
OUT = ROOT / 'bin'
OUT.mkdir(exist_ok=True)

def run(cmd, cwd=ROOT, env=None):
    t=time.perf_counter_ns()
    p=subprocess.run(cmd,cwd=cwd,env=env,stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=180)
    elapsed=(time.perf_counter_ns()-t)/1e6
    if p.returncode:
        raise RuntimeError(f'{cmd}: {p.returncode}\n{(p.stdout+p.stderr).decode("utf-8","replace")[:3000]}')
    return elapsed,p.stdout.decode('utf-8','replace').strip()

def executable(case,lang):
    return OUT / (f'{case}-{lang}' + ('.exe' if os.name == 'nt' else ''))

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def execute(case,lang):
    ms,answer=run([executable(case,lang)])
    if answer!=str(EXPECTED[case]):
        raise ValueError((case,lang,answer,EXPECTED[case]))
    return ms

def build(case,lang,cache):
    folder=ROOT/case
    dest=executable(case,lang)
    cache.mkdir(exist_ok=True,parents=True)
    env=os.environ.copy()
    env['BLOOD_CACHE_DIR']=str(cache/'bcache')
    if lang!='blood':
        env['NC_CACHE_DIR']=str(cache/lang)
        cmd=[TOOLS[lang],'build','--release','--no-cache',f'{case}.nc','-o',str(dest)]
    else:
        cmd=['blood','--db',str(cache/'blood'),'build','--release','--opt','3','bench.main','-o',str(dest)]
    ms,_=run(cmd,folder,env)
    execute(case,lang)
    print(case,lang,'build ms',round(ms,1),'check',EXPECTED[case],flush=True)
    return dict(command=cmd,ms=ms,bytes=dest.stat().st_size,sha256=digest(dest))

def summary(raw):
    def stats(v):
        q=statistics.quantiles(v,n=4,method='inclusive')
        return dict(median=statistics.median(v),q1=q[0],q3=q[2],min=min(v),max=max(v))
    result={}
    for case,pairs in raw.items():
        item={l:stats([p[l] for p in pairs]) for l in LANGS}
        item['blood_ms_over_nc_ms']=item['blood']['median']/item['nc']['median']
        item['before_ms_over_nc_ms']=item['before']['median']/item['nc']['median']
        item['nc_faster_pairs']=sum(p['nc']<p['blood'] for p in pairs)
        result[case]=item
        print(f"{case:12} Release {item['release']['median']:8.3f} Before {item['before']['median']:8.3f} NC {item['nc']['median']:8.3f} Blood {item['blood']['median']:8.3f} ratio {item['blood_ms_over_nc_ms']:.3f} NC wins {item['nc_faster_pairs']}/{len(pairs)}")
    print('Geometric mean Blood ms / NC ms',statistics.geometric_mean([v['blood_ms_over_nc_ms'] for v in result.values()]))
    return result

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--check',choices=LANGS)
    parser.add_argument('--cases',nargs='+',choices=EXPECTED,default=list(EXPECTED))
    parser.add_argument('--pairs',type=int,default=20)
    parser.add_argument('--name',default='results')
    parser.add_argument('--reuse',action='store_true')
    args=parser.parse_args()
    cases=args.cases
    with_cache = tempfile.TemporaryDirectory(prefix="nc-blood-")
    cache_root = Path(with_cache.name)
    if args.check:
        for case in cases:
            try:build(case,args.check,cache_root/case)
            except Exception as e:print(e,flush=True)
        return
    assert args.pairs>=4 and args.pairs%4==0
    stamp=datetime.datetime.now().astimezone()
    data=dict(start=stamp.isoformat(),platform=platform.platform(),cpu=next((l.split(':',1)[1].strip() for l in Path('/proc/cpuinfo').read_text().splitlines() if l.startswith('model name')),platform.processor()) if Path('/proc/cpuinfo').exists() else platform.processor(),cpus=os.cpu_count(),
              versions={l:run([TOOLS[l],'--version'])[1] for l in LANGS+['clang']},
              env={k:os.getenv(k) for k in ('BLOOD_CPU','BLOOD_CC','CC')},
              expected=EXPECTED,builds={},pairs=args.pairs,warmups=2,raw_ms={k:[] for k in cases},
              sources={str(p.relative_to(ROOT)):digest(p) for c in cases for p in (ROOT/c).glob('*') if p.suffix in ['.nc','.blood']})
    print(data['versions'],flush=True)
    for i,c in enumerate(cases):
        data['builds'][c]={}
        for l in LANGS[::(-1 if i%2 else 1)]:
            if args.reuse:
                data['builds'][c][l]={'sha256':digest(executable(c,l))}
            else:
                data['builds'][c][l]=build(c,l,cache_root/c)
    rng=random.Random(1234)
    for k in range(-2,args.pairs):
        order=cases[:]
        rng.shuffle(order)
        for c in order:
            langs=[LANGS[j] for j in ORDERS[(k+cases.index(c))%4]]
            pair={l:execute(c,l) for l in langs}
            if k>=0:data['raw_ms'][c].append(pair)
    data['summary_ms']=summary(data['raw_ms'])
    data['geomean_blood_ms_over_nc_ms']=statistics.geometric_mean([v['blood_ms_over_nc_ms'] for v in data['summary_ms'].values()])
    data['end']=datetime.datetime.now().astimezone().isoformat()
    (ROOT/(args.name+'.json')).write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')

if __name__=='__main__':
    main()
