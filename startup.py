"""Offline preflight. --deps loads metadata without guest initializers or entry.
python3 -B startup.py [--paths] [--classes] [--check]   (uses the isolated copy)
--video lists the whole Bink batch. --check runs component tests and exits
nonzero on unresolved video lifecycle calls. Neither starts the game.
"""
import collections as c, re, subprocess as sp, sys, os
from pathlib import Path
os.chdir(Path(__file__).resolve().parent)
from concurrent.futures import ThreadPoolExecutor
sys.argv.append('--clone')
from inventory import app, exe, files, missing, imports, group, prior, stub
bundle={k:p for k,p in files.items() if app in p.parents}
assert len(bundle)==17 and exe in bundle.values()
# Stream just direct calls and tail jumps. Preserve the owning image for
# duplicate symbol names. Skip register calls and local numeric branches.
def inspect(item):
    owner,path=item
    edges=c.defaultdict(set)
    with sp.Popen(['otool','-arch','i386','-tvV',path],stdout=sp.PIPE) as proc:
        label=None
        for line in proc.stdout:
            if line.startswith(b'_') and line.endswith(b':\n'):
                label=line[:-2].decode('utf8','replace')
                edges[label]
            elif label and (b'\tcalll\t' in line or b'\tjmp\t' in line):
                t=line.partition(b'symbol stub for: ')[2] or line.split(b'\t',2)[2]
                if t.startswith(b'_'):edges[label].add(t.split()[0].decode('utf8','replace'))
        if proc.wait():raise RuntimeError(owner)
    return owner,edges
with ThreadPoolExecutor(max_workers=3) as pool: graph=dict(pool.map(inspect,bundle.items()))
def walk(roots):
    back=dict.fromkeys(roots);q=c.deque(back);hits={}
    while q:
        f,s=q.popleft()
        if re.search('Authentic|Signature|Licens|SerialNumber|Protect',s):continue
        for v in sorted(graph[f].get(s,())):
            lib=imports.get((f,v),f)
            if (f,v) in missing or (f,v) in prior or v in stub:
                hits.setdefault(v,(f,s))
            child=(lib,v)
            if lib in graph and v in graph[lib] and child not in back:
                back[child]=(f,s);q.append(child)
    return back,hits
stages=[
 ('audio device','RALib',r'^_(?:alutInit|alutExit|alcOpenDevice|alcCloseDevice)$'),
 ('audio engine','RALib',r'^_RAL_(Create|Destroy|Update)$'),
 ('game audio',exe.name,r'^__ZN2MV6CAudio4Open'),
 # Video is reached through a dispatch table that direct calls miss.
 ('video open','Macdoze',r'^__ZN7MacDoze8BinkOpen'),
 ('video lifecycle','Macdoze',r'^__ZN7MacDoze[0-9]+Bink'),
 ('mouse','Macdoze',r'^__ZN8CHWindow[0-9]+(DoEventClassMouse|PostMouseButtonMessage)'),
 ('keyboard','Macdoze',r'^__ZN8CHWindow[0-9]+DoEventClassKeyboard'),
 ('editor timing','Macdoze',r'^_Get(DoubleClickTime|CaretBlinkTime)$'),
 ('editor selection',exe.name,r'^__ZN2TM(7WWindow16WasDoubleClicked|14WAdvMovieMaker15ShotSetSelected)'),
 ('menu',exe.name,r'^__ZN2TM9WFrontEnd[0-9]+(Process|Handle|OnClick|StartGame)'),
 ('profile',exe.name,r'^__ZN2TM14WProfileScreen'),
 ('studio',exe.name,r'^__ZN2TM5CGame[0-9]+(ProcessPlaying|GetPlayerName|Start|Load)'),
 ('intro',exe.name,r'^__ZN2TM19CIntroScreenManager8LogoLoop'),
 ('cursor',exe.name,r'^__ZN2MV10CCursorSys10Initialise'),
 ('game main',exe.name,r'^__Z8GameMain'),
 ('startup',exe.name,r'^__Z7WinMain'),
 ('options',exe.name,r'^__ZNK?18CGameOptionsDialog')]
if '--classes' in sys.argv: stages.append(('controls','ZonicLib',r'^__ZNK?[0-9]+C\w*(?:Control|Button|Pane|TabView|Window|Menu|Slider|StaticText|PopUp|EditText)'))
found=set();by_stage={};overall=set()
print(len(graph),'images,',sum(map(len,graph.values())),'labels. Potential direct paths only. Indirect calls require component tests.')
for stage,owner,rx in stages:
    roots=[(owner,s) for s in graph[owner] if re.search(rx,s)]
    assert roots,stage
    back,hits=walk(roots)
    found.update(hits)
    gaps={s for s,(f,_) in hits.items() if (f,s) in missing}
    by_stage[stage]=gaps
    overall.update(gaps)
    print(stage,len(back),'methods,',len(gaps),'unresolved,',len(set(hits)&stub),'restricted or partial')
    for s in sorted(gaps):
        key=hits[s];route=[]
        while key:route.append(key[1]);key=back[key]
        if '--paths' in sys.argv:print(' ',group(s,imports.get((hits[s][0],s),'dynamic')),':',' > '.join(route[::-1]+[s]))
        elif len(gaps)<=12:print(' ',s)
if '--check' in sys.argv or '--video' in sys.argv:
    video=by_stage['video lifecycle']
    if '--video' in sys.argv:
        print('Video dependencies:', ' '.join(sorted(video)))
        sys.exit(1 if video else 0)
    known={'_GetDblTime','_GetCaretTime','_GetComponentVersion','_QTInstallNextTaskNeededSoonerCallback','_CreateCustomWindow','_GetDiskFragment','_FreeMem','_NewThread','_OTCompareAndSwap8','_OTAtomicClearBit'}
    print('Prior stops covered by retrospective scan:',len(known&found),'of',len(known),'outside direct paths:',sorted(known-found))
    if known-found:sys.exit('Coverage regression')
    required={'_IsShowContextualMenuEvent','_KLGetCurrentKeyboardLayout','_KLGetKeyboardLayoutProperty','_KeyTranslate','_UppercaseText','_GetEventTime','_PtInRect','_PtrToHand','_Button'}
    required.update({'_CSCopyUserName','_CSCopyMachineName','_fgetpos','_fsetpos','_LongSecondsToDate','_ConvertUTCToLocalDateTime','__ZNSt15_List_node_base7reverseEv'})
    regressions=by_stage['editor timing']|by_stage['game audio']|by_stage['audio device']|by_stage['audio engine']|by_stage['cursor']|((known|required)&overall)
    if regressions:sys.exit('Batch blocked: '+str(sorted(regressions)))
    # No game launch. Exercise isolated input methods, sound, cursor and video.
    root=Path(__file__).resolve().parent
    home=root/'home'
    host=root/'mac32/mac32'
    guest=app.parent.resolve()
    if guest.name!='The Movies - Superstar.app' or '/Applications' in [str(v) for v in guest.parents]:
        sys.exit('Use a separate local game copy.')
    if home.is_symlink() or not home.is_dir():sys.exit('Expected a real home directory')
    env=dict({k:v for k,v in os.environ.items() if k in ('PATH','USER','LOGNAME','LANG','LC_CTYPE','__CF_USER_TEXT_ENCODING')}, MOVIES_TEXT_IO='1',MOVIES_TEST_TEMP=str(root/'isolated-test')+'/')
    sp.run([host,'--ui-test'],env=env,stdout=sp.DEVNULL,timeout=15,check=True)
    print('Window, guest memory, input, events, GL and data tests passed',flush=True)
    env.update(HOME=str(home),CFFIXED_USER_HOME=str(home),TMPDIR=str(home)+'/',MOVIES_TEST_TEMP=str(home)+'/')
    policy='''(version 1)(allow default)(deny network*)(deny process-fork)
       (deny file-write* (require-not (subpath (param "TEST"))))
       (deny file-read-data (subpath "/Applications/The Movies - Superstar Edition") (subpath (param "USERROOT")))
       (allow file-read-data (subpath (param "BASE")) (subpath (param "GUEST")))'''
    sp.run(['/usr/bin/sandbox-exec','-D','USERROOT='+str(Path.home()),'-D','GUEST='+str(guest),'-D','TEST='+str(home),'-D','BASE='+str(root),
            '-p',policy,host,'--ral-test',bundle['RALib']],env=env,cwd=home,timeout=15,check=True)
    sp.run(['/usr/bin/sandbox-exec','-D','USERROOT='+str(Path.home()),'-D','GUEST='+str(guest),'-D','TEST='+str(home),'-D','BASE='+str(root),
            '-p',policy,host,'--input-test',exe,app/'Frameworks'],env=env,cwd=home,timeout=15,check=True)
    sp.run(['/usr/bin/sandbox-exec','-D','USERROOT='+str(Path.home()),'-D','GUEST='+str(guest),'-D','TEST='+str(home),'-D','BASE='+str(root),
            '-p',policy,host,'--input-test',exe,app/'Frameworks'],env=dict(env,MOVIES_BANK_CHECK='1'),
            cwd='/Volumes/MoviesData',timeout=15,check=True)
    print('Audio and input passed. Distinct potential gaps across stages:',len(overall),'. No game launched.')
    if video:
        sys.exit('Integration on hold. Video batch: '+' '.join(sorted(video)))
    sp.run(['/usr/bin/sandbox-exec','-D','USERROOT='+str(Path.home()),'-D','GUEST='+str(guest),'-D','TEST='+str(home),'-D','BASE='+str(root),
            '-p',policy,host,'--cursor-test',bundle['BigCursor']],env=env,cwd=home,timeout=15,check=True)
    env['MOVIES_FRAMEWORKS']=str(app/'Frameworks')
    media=sorted(Path('/Volumes/MoviesData/data/intro').glob('*.mov'))
    if len(media)!=4:sys.exit('Expected four mounted introduction movies')
    sp.run(['/usr/bin/sandbox-exec','-D','USERROOT='+str(Path.home()),'-D','GUEST='+str(guest),'-D','TEST='+str(home),'-D','BASE='+str(root),
            '-p',policy,host,'--movies-test',*media],env=env,cwd=home,timeout=55,check=True)
