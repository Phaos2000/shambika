"""Build-only timing overlay. Never included in a deployable engine."""
from pathlib import Path
import csv
import math
import os
import statistics
import struct
import subprocess
import sys

def change(src, old, new):
    assert src.count(old) == 1, old
    return src.replace(old, new)

def instrument(root):
    engine = root/'plugin/engine/engine.cc'
    fixture = root/'plugin/tests/perf/realtime_check.cc'
    helper = '''#include <time.h>
#include <cstdint>
#include <cstdlib>
struct Diagnostic {
  uint64_t wall, cpu, analog, calls, ticks;
};
extern Diagnostic current;
namespace ambika { namespace plugin { class Engine; } }
void trace_block(const ambika::plugin::Engine&);
static uint64_t diagnostic_cpu() {
  timespec t{};
  if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t)) std::abort();
  return uint64_t(t.tv_sec) * 1000000000 + t.tv_nsec;
}
'''
    process = '  AnalogVoice::ProcessBatch(analog_, analog_blocks, kNumVoices, kAudioBlockSize, sounding);'
    work = 'kAudioBlockSize'
    if 'AnalogVoice::ProcessSpan(' in engine.read_text():
        work = 'ticks'
        process = '  AnalogVoice::ProcessSpan(analog_, analog_blocks, kNumVoices, ticks,\n                           analog_sounding_, offset ? -1 : kAudioBlockSize);'
    boundary = "if (analog_remaining_ == ticks) " if work=="ticks" else ""
    engine.write_text(helper + change(engine.read_text(),process,
        '  const auto cpu_before = diagnostic_cpu();\n' + process +
        '\n  current.analog += diagnostic_cpu() - cpu_before;\n  ++current.calls; current.ticks += '+work+'; '+boundary+'trace_block(*this);'))
    src = fixture.read_text()
    src = change(src,'const auto start=now();',
        'current = {}; const auto start=wall_ns(); const auto cpu_start=diagnostic_cpu();')
    src = change(src,'const auto elapsed=now()-start;', '''current.cpu=diagnostic_cpu()-cpu_start;
    const auto elapsed=wall_ns()-start;
    current.wall=elapsed;
    records[b]=current;''')
    src = change(src,'std::vector<uint64_t> timings(static_cast<size_t>(count));',
        'std::vector<Diagnostic> records(static_cast<size_t>(count));\n  std::vector<uint64_t> timings(static_cast<size_t>(count));')
    src = change(src,'std::fwrite(timings.data(),sizeof(uint64_t),timings.size(),raw)',
        'std::fwrite(records.data(),sizeof(Diagnostic),records.size(),raw)')
    src += r'''
namespace {
struct History {
  float values[8192][6];
  int n = 0;
  ~History() {
    FILE* f = std::fopen(std::getenv("BLOCK_HISTORY"), "wb");
    if (!f || std::fwrite(values, sizeof(values[0]), n, f) != size_t(n)
        || std::fclose(f)) std::abort();
  }
} history;
}
void trace_block(const ambika::plugin::Engine& engine) {
  using namespace sweep;
  if (history.n >= 8192) std::abort();
  for (int i=0;i<6;++i) {
    const auto& analog=(engine.*read(sweep::Cards{}))[i];
    history.values[history.n][i]=(analog.*read(sweep::VoiceFilter{})).*read(sweep::Resonance{});
  }
  ++history.n;
}
'''
    fixture.write_text(helper + 'Diagnostic current{};\n' + src)

def capture(root):
    root.mkdir()
    cases = {
        'steady32': (4,4,6,48000,32,0,0),
        'steady44': (4,2,6,44100,64,0,0),
        'steady192': (4,4,6,192000,64,0,1),
        'steady': (4,4,6,48000,64,0,0),
        'mixed': (6,4,6,48000,64,1,1),
        'mixed96': (6,4,6,96000,64,1,0),
        'moving2': (3,4,6,96000,64,2,1),
        'moving': (4,4,6,96000,64,2,1),
        'four': (5,4,6,96000,64,1,1),
    }
    reference = {}
    rows = []
    for index,(case,params) in enumerate(cases.items()):
        order = ['source','candidate']
        if index % 2: order.reverse()
        for arm in order:
            trace = root / (case+'-'+arm+'.bin')
            result = subprocess.run([arm+'-build/realtime_check',*map(str,params),'4000',str(trace)],
                                    check=True,capture_output=True,text=True,
                                    env={**os.environ,'BLOCK_HISTORY':str(trace.with_suffix('.rc'))})
            trace.with_suffix('.log').write_text(result.stdout+result.stderr)
            fields=result.stdout.strip().split(',')
            if fields[10:12]!=['0','0'] or reference.setdefault(case,fields[13:])!=fields[13:]:
                raise ValueError((case,arm,fields))
            records=list(struct.iter_unpack('<QQQQQ',trace.read_bytes()))
            assert len(records)==int(fields[9]) and all(t[2]<=t[1] for t in records)
            limit=1e9*params[4]/params[3]
            over=[r for r in records if r[0]>limit]
            assert len(over)==int(fields[12])
            for count in sorted({r[4] for r in records}):
                subset=[r for r in records if r[4]==count]
                def p99(col):
                    return round(sorted(r[col] for r in subset)[math.ceil(.99*len(subset))-1]/1000,2)
                worst=max(subset)
                rows.append(dict(case=case,arm=arm,ticks=count,max_calls=max(r[3] for r in subset),n=len(subset),
                    wall_over=sum(r[0]>limit for r in subset),cpu_over=sum(r[1]>limit for r in subset),
                    wall_only=sum(r[0]>limit and r[1]<=limit for r in subset),
                    wall99=p99(0),cpu99=p99(1),analog99=p99(2),
                    worst_wall=round(worst[0]/1000,2),same_cpu=round(worst[1]/1000,2),
                    same_analog=round(worst[2]/1000,2)))
        orig, sliced = [(root/(case+'-'+arm+'.rc')).read_bytes() for arm in ('source','candidate')]
        assert len(orig)>24*4000 and len(orig)-len(sliced) in (0,24) and orig.startswith(sliced), case
        print(case,'exact completed control blocks',len(sliced)//24)
    with (root/'breakdown.csv').open('w',newline='') as stream:
        out=csv.DictWriter(stream,fieldnames=rows[0])
        out.writeheader()
        out.writerows(rows)
    print((root/'breakdown.csv').read_text())

if sys.argv[1]=='instrument':
    for directory in sys.argv[2:]: instrument(Path(directory))
elif sys.argv[1]=='capture':
    capture(Path(sys.argv[2]))
