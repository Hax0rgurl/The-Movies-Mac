import re,subprocess,csv,sys,collections,pathlib
P=pathlib.Path
app=P('/Applications/The Movies - Superstar Edition/The Movies - Superstar.app/Contents')
if '--clone' in sys.argv:app=P('isolated-test/The Movies - Superstar.app/Contents').resolve()
exe=app/'MacOS/The Movies - Superstar'
run=lambda *a:subprocess.check_output(a,stderr=subprocess.STDOUT,text=True)
log=run('mac32/mac32','-v','-L',app/'Frameworks','-L',exe.parent,'--deps',exe)
files={P(p).name:P(p) for p in re.findall(r'^\[mac32\] loaded (.+?) at 0x',log,re.M)}
missing={(P(p).name,s) for s,p in re.findall(r'^\[mac32\] unresolved (\S+) \(needed by (.*)\)$',log,re.M)}
assert len(files)==21 and len([f for f in files.values() if app in f.parents])==17 and len(missing)>0
imports={}
for f,p in files.items():
 for line in run('nm','-arch','i386','-um',p).splitlines():
  if not line.strip():continue
  m=re.search(r'external (\S+)(?: \(from (.*?)\))?',line)
  if not m:raise ValueError(line)
  imports[f,m[1]]=m[2] or 'dynamic'
for k in missing:imports.setdefault(k,'runtime lookup')
stub=set()
for p in P('mac32/src').glob('*'):
 if p.suffix in ('.m','.c','.inc'):stub.update(re.findall(r'[GR]\("([^"]+)",\s*(?:legacy_close_cfm|legacy_pm_count|noFragment32|t_cfm_fail|t_noop\w*|t_zero|t_nothing|t_event_timeout|t_\w*unsupported|denydelete32|isolated_system)\b',p.read_text()))
def group(s,l):
 if l in files:return 'Bundled / '+l
 if l=='QuickTime':return 'QuickTime media'
 for category,rx in [
 ('Apple events and scripting','^_AE|CreateObjSpecifier'),
 ('Power management','^_PMSelectorCount$'),
 ('Printing','^_PM'),
 ('Icons and toolbar','IconRef|IconFamily|HIToolbar|DockTile|^_HIImage'),
 ('Threads and timing','^_OT(Atomic|CompareAndSwap)|^_pthread|^_thread_'),
 ('Audio and MIDI','^_(GetComponentVersion|AUGraph|AudioUnit)'),
 ('Network and internet preferences','^_IC[A-Z]|^_OT|^_kOT'),
 ('Clipboard','Scrap'),
 ('Localization and conversion','^_TEC|StringToNum|NumToString|String$|p2cstr|c2pstr'),
 ('Time and date','DateTime|SecondsToDate|DateToSeconds|DateString|TimeString|GetTime|Delay|DurationToAbsolute'),
 ('File system and resources','^_H(Get|Set|Delete|Rename|Open)|Alias|ResLoad|ResAttrs|CatMove|DirCreate|GetEOF|FPos|UniqueID|Count1Types|Get1IndType'),
 ('Drawing and text','Oval|Arc|^_LineTo|^_MoveTo|Picture|CopyBits|Clip$|^_HI|^_Pen|BackPat|ScreenUpdates'),
 ('Input and navigation','^_Nav|GetKeys|IsCmdChar|GetDblTime|GetCaretTime'),
 ('Memory and data','HandTo|HandAnd|HNoPurge|HGetState|HSetState|MemError|Collection|Munger|MoveHHi'),
 ('OpenGL and displays','^_?(agl|CGL|gl[A-Z]|glu|CGDisplay|DMGet)|GDevice|ScreenDevice|DisplayMode'),
 ('QuickTime media','Movie|Media|QuickTime|^_(QT|GraphicsImport|ImageCodec|ImageDescription|Decompress|CompressImage|Track|GetTrack|SetTrack|ICM|SoundConverter)'),
 ('Audio and MIDI','Audio|MIDI|Sound|^_(Snd|Music|AUGraph)'),
 ('Networking','^_(OT|Inet|TEndpoint|InitOpenTransport|CloseOpenTransport|curl|kOT)|OpenTransport|TCP|UDP|Socket'),
 ('Window and dialog','Window|Dialog|Sheet|Alert|Nib|Drawer|^_FrontWindow'),
 ('Controls and views','Control|HIView|HIObject|DataBrowser|ListBox|TabInfo'),
 ('Menus and commands','Menu|MBar|CommandID'),
 ('Events and input','Event|Mouse|Cursor|Keyboard|KeyMap|KeyTranslate|HID|Drag|HotKey|KeyModifiers|Button|InputSource'),
 ('Drawing and text','Port|Pix|GWorld|Rect|Draw|Theme|Color|Rgn|Graf|Pen|Font|Text|RGB|QD|BitMap|Region|Pattern|^_CG'),
 ('File system and resources','^_(FS|PB|HFS|FN|Nav|Alias)|Resource|File|Folder|Fork|VolInfo|Catalog|ResRef|ResInfo|Directory|Path|Volume'),
 ('Threads and timing','Thread|Mutex|Semaphore|Timer|TickCount|Microsecond|^_MP|Critical|Atomic'),
 ('Objective-C and Cocoa','objc|^_NS'),
 ('C++ runtime','^__Z|__cxa|__gxx|__Unwind'),
 ('Core Foundation','^_k?CF'),
 ('Memory and data','Handle|Ptr|BlockMove|Endian|BlockZero|Memory|Pascal|^_New.*UPP'),
 ('System services','Gestalt|Process|Launch|Bundle|^_LS|^_IO|^_Sec|^_kSec')]:
  if re.search(rx,s):return category
 return 'Other / '+l
def layer(f):return 'Game' if app in files[f].parents else 'Translator'
before=P('baseline-imports.txt')
if '--baseline' in sys.argv:
 with before.open('x') as out:
  for k in sorted(missing):print(*k,sep='\t',file=out)
prior=set(tuple(l.split('\t')) for l in before.read_text().splitlines())
for source in (['Game','Translator'] if __name__=='__main__' else []):
 names={s for f,s in imports if layer(f)==source}
 gap={s:group(s,imports[f,s]) for f,s in sorted(missing) if layer(f)==source}
 print(source,len(names),'names',len(gap),'missing',collections.Counter(gap.values()).most_common())
if __name__=='__main__': print('combined',len(set(s for f,s in missing)),'previously',len(set(s for f,s in prior)),'newly missing',len(missing-prior))
if '--export' in sys.argv:
 out=P.home()/'Downloads/The Movies - Imports.csv'
 rows=[]
 for (f,s),l in imports.items():
  state='Unresolved' if (f,s) in missing else 'Inactive or restricted' if s in stub else 'New binding' if (f,s) in prior else 'No gap reported'
  rows.append([layer(f),group(s,l),state,s,l,f,'Unresolved' if (f,s) in prior else 'No gap reported'])
 with out.open('x',encoding='utf-8-sig',newline='') as file:
  w=csv.writer(file);w.writerow(['Layer','Subsystem','Loader status (not proof of behavior)','Symbol','Provider','Importer','Before batches']);w.writerows(sorted(rows))
 assert len(list(csv.reader(out.open(encoding='utf-8-sig'))))==1+len(imports)
 print(len(rows),'import pairs')
if '--list' in sys.argv:
 print(' '.join(sorted({s[1:] for f,s in missing if group(s,imports[f,s]) in sys.argv})))
