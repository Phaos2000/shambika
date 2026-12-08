"""Cold VST3 SMR4 save/restore; run against an explicitly identified module."""
import argparse
import hashlib
import importlib.metadata
import json
import os
from pathlib import Path
import platform
import subprocess
import sys
import tarfile
import zipfile

import numpy as np

RATE, BLOCK = 48000, 512
DURATION = 32 * BLOCK / RATE
TAPS = {'LP2': (1.0, 'SMR4 2-pole'), 'LP4': (2.0/3.0, 'SMR4')}
CARD = 'voice_1_filter_card'


def sha(path):
    with path.open('rb') as f: return hashlib.file_digest(f,'sha256').hexdigest()


def binary(bundle):
    if bundle.is_file() and bundle.suffix.lower()=='.vst3':
        return bundle
    contents=bundle/'Contents'
    folder={'Windows':'x86_64-win','Linux':'x86_64-linux'}.get(platform.system())
    if folder is None: raise ValueError('This probe locates Windows x64 or Linux x64 package modules.')
    choices=[p for p in (contents/folder).glob('*') if p.is_file() and p.suffix.lower() in ('.so','.vst3')]
    if len(choices)!=1: raise ValueError(f'Expected one native VST3 module in {contents/folder}.')
    return choices[0]


def verify_package(archive, requested_hash, path):
    actual=sha(archive)
    if actual!=requested_hash.lower(): raise ValueError('Exact release archive SHA-256 mismatch.')
    module_hash=sha(path)
    matches=[]
    if zipfile.is_zipfile(archive):
        with zipfile.ZipFile(archive) as z:
            for entry in z.infolist():
                if entry.is_dir() or Path(entry.filename.replace('\\','/')).name.casefold()!=path.name.casefold():
                    continue
                with z.open(entry,'r') as f:
                    if hashlib.file_digest(f,'sha256').hexdigest()==module_hash:
                        matches.append(entry.filename)
    elif tarfile.is_tarfile(archive):
        with tarfile.open(archive,'r:*') as tar:
            for entry in tar:
                if entry.isfile() and Path(entry.name).name.casefold()==path.name.casefold():
                    with tar.extractfile(entry) as f:
                        if hashlib.file_digest(f,'sha256').hexdigest()==module_hash:
                            matches.append(entry.name)
    else:
        raise ValueError('Expected a native ZIP or tar.gz product archive.')
    if len(matches)!=1: raise ValueError('Expected one archive entry matching the loaded module name and bytes.')
    return {'archive_path':str(archive),'archive_sha256':actual,'matching_member':matches[0]}


def write_json(path,data):
    with path.open('x',encoding='utf8') as f: json.dump(data,f,indent=2,allow_nan=False)


def own_card(plugin):
    p=plugin.parameters[CARD]
    return float(p.raw_value),p.string_value


def configure(plugin,tap):
    params=plugin.parameters
    values={'extras':0.0,'p1_cutoff':48/127.,'p1_reso':28/63.,
            'p1_env_2_cutoff':0.0,'p1_lfo_2_cutoff':0.0,CARD:TAPS[tap][0]}
    for v in range(1,7): values[f'voice_{v}_part']=1./6 if v==1 else 0.
    for key,value in values.items():
        params[key].raw_value=value


def tick(plugin):
    plugin.process([],BLOCK/RATE,RATE,num_channels=2,buffer_size=BLOCK,reset=False)


def work(bundle,tap,phase,out,expected_hash):
    from pedalboard import load_plugin
    module=binary(bundle)
    if sha(module)!=expected_hash: raise ValueError('Wrong VST3 module at worker startup.')
    plugin=load_plugin(str(bundle))
    if not plugin.is_instrument or plugin.name!='Shambika': raise ValueError('Unexpected instrument.')
    import ctypes
    from ctypes import wintypes
    dll = ctypes.WinDLL('kernel32', use_last_error=True)
    dll.GetModuleHandleW.argtypes = [wintypes.LPCWSTR]
    dll.GetModuleHandleW.restype = wintypes.HMODULE
    dll.GetModuleFileNameW.argtypes = [wintypes.HMODULE, wintypes.LPWSTR, wintypes.DWORD]
    dll.GetModuleFileNameW.restype = wintypes.DWORD
    handle = dll.GetModuleHandleW(str(module))
    mapped = ctypes.create_unicode_buffer(32768)
    if not handle or not dll.GetModuleFileNameW(handle, mapped, len(mapped)):
        raise OSError(ctypes.get_last_error(), 'Could not establish Windows module identity')
    if not module.samefile(mapped.value) or sha(Path(mapped.value)) != expected_hash:
        raise ValueError('The mapped Windows plug-in does not match the candidate module')
    other='LP4' if tap=='LP2' else 'LP2'
    statefile=out/f'{tap}.state'
    overwrote=None
    if phase=='restore':
        # Deliberately poison the host controller selection before loading the saved
        # state. No DSP is rendered first, so both reference/cold paths start from
        # the same initialization and process exactly the same silent pre-roll.
        q=plugin.parameters[CARD]; q.raw_value=TAPS[other][0]
        overwrote=own_card(plugin)
        if overwrote[1]!=TAPS[other][1]: raise ValueError('Failed to set the opposite pre-restore card.')
        plugin.raw_state=statefile.read_bytes()
    else:
        configure(plugin,tap)
    tick(plugin)
    host=own_card(plugin)
    if abs(host[0]-TAPS[tap][0])>1.e-6 or host[1]!=TAPS[tap][1]:
        raise ValueError(f'Wrong {tap} host card following {phase}: {host}')
    if phase=='donor':
        state=plugin.raw_state
        if not state: raise ValueError('Host returned an empty saved state.')
        with statefile.open('xb') as f: f.write(state)
    else:
        # MIDI times are in seconds from the start of this call; samples are float32.
        note=[(bytes([0x90,64,110]),0.),(bytes([0x80,64,0]),20*BLOCK/RATE)]
        audio=plugin.process(note,DURATION,RATE,num_channels=2,buffer_size=BLOCK,reset=False)
        if audio.dtype!=np.float32 or audio.shape!=(2,32*BLOCK) or not np.isfinite(audio).all():
            raise ValueError(f'Invalid output array {audio.shape}/{audio.dtype}.')
        if np.sqrt(np.mean(audio.astype(np.float64)**2))<1.e-5: raise ValueError('Rendered note was silent.')
        with (out/f'{tap}-{phase}.npy').open('xb') as f: np.save(f,audio,allow_pickle=False)
    write_json(out/f'{tap}-{phase}.json',{'phase':phase,'tap':tap,'pid':os.getpid(),
               'module_sha256':expected_hash,'mapped_module':mapped.value,'host_card':host,'opposite_before_restore':overwrote,
               'state_sha256':sha(statefile) if phase in ('donor','restore') else None,
               'pedalboard_cached_latency_samples_at_readback':plugin.reported_latency_samples})


def run(args):
    out=args.output.resolve(); bundle=args.bundle.resolve(); module=binary(bundle); module_hash=sha(module)
    if module_hash!=args.module_sha256.lower(): raise ValueError('Module SHA-256 does not match expected identity.')
    if bool(args.zip)!=bool(args.zip_sha256): raise ValueError('Supply both archive path and archive SHA-256.')
    package=verify_package(args.zip.resolve(),args.zip_sha256,module) if args.zip else None
    out.mkdir(parents=True,exist_ok=False)
    summary={'bundle':str(bundle),'module':str(module),'module_sha256':module_hash,'package':package,
             'platform':platform.platform(),'host':'Pedalboard '+importlib.metadata.version('pedalboard'),
             'python':sys.version,'rate':RATE,'block':BLOCK,'channels':2,'note_frames':32*BLOCK,'warmup_silent_frames':BLOCK,
             'note':{'midi_channel':1,'number':64,'velocity':110,'off_frame':20*BLOCK},
             'expected_card_labels':TAPS, 'fixtures':{},'comparison':{}}
    for phase in ['donor','reference','restore']:
        for tap in TAPS:
            print(phase,tap,flush=True)
            subprocess.run([sys.executable,str(Path(__file__).resolve()),'--worker',str(bundle),
                            tap,phase,str(out),module_hash],check=True)
            key=f'{tap}-{phase}'
            summary['fixtures'][key]=json.loads((out/f'{key}.json').read_text(encoding='utf8'))
    states=[sha(out/f'{tap}.state') for tap in TAPS]
    if len(set(states))!=2: raise ValueError('The two saved states have identical bytes.')
    audio={k:np.load(out/f'{k}.npy',allow_pickle=False) for k in
           ('LP2-reference','LP4-reference','LP2-restore','LP4-restore')}
    success=True
    for tap in TAPS:
        other='LP4' if tap=='LP2' else 'LP2'
        test=audio[f'{tap}-restore'];own=audio[f'{tap}-reference'];opposite=audio[f'{other}-reference']
        d=test.astype(np.float64)-opposite.astype(np.float64)
        own_d=test.astype(np.float64)-own.astype(np.float64)
        same=bool(np.array_equal(test.view('uint32'),own.view('uint32')))
        drms=float(np.sqrt(np.mean(d*d))); rms=float(np.sqrt(np.mean(own.astype(np.float64)**2)))
        result={'matches_own_reference_bitwise':same,'own_max_abs':float(np.max(np.abs(own_d))),
                'own_unequal_float_words':int(np.count_nonzero(test.view('uint32')!=own.view('uint32'))),
                'opposite_rms_diff':drms,'opposite_rms_diff_over_own_rms':drms/rms,
                'opposite_max_abs':float(np.max(np.abs(d))),'reference_rms':rms,
                'restored_pcm_sha256':hashlib.sha256(test.astype('<f4').tobytes()).hexdigest(),
                'reference_pcm_sha256':hashlib.sha256(own.astype('<f4').tobytes()).hexdigest()}
        result['pass']=bool(same and drms/rms>.01)
        summary['comparison'][tap]=result;success &= result['pass']
    summary['pass']=bool(success)
    write_json(out/'recall-report.json',summary)
    print(json.dumps(summary['comparison'],indent=2),flush=True)
    return 0 if success else 1


if __name__=='__main__':
    if sys.argv[1:2]==['--worker']:
        work(Path(sys.argv[2]),sys.argv[3],sys.argv[4],Path(sys.argv[5]),sys.argv[6]);sys.exit()
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bundle',required=True,type=Path)
    parser.add_argument('--module-sha256',required=True)
    parser.add_argument('--output',required=True,type=Path,help='New, non-existing results directory.')
    parser.add_argument('--zip','--archive',type=Path,help='Actual native product ZIP or tar.gz, inside the CI download wrapper.')
    parser.add_argument('--zip-sha256','--archive-sha256',help='Expected SHA-256 of the actual release archive.')
    try: sys.exit(run(parser.parse_args()))
    except (ValueError,OSError,subprocess.CalledProcessError) as e: parser.exit(2,f'Qualification failed: {e}\n')
