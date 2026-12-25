"""Translates the game with sanyokkua's GPL-3.0-or-later NFS Classics PC kit.
https://github.com/sanyokkua/nfs-classics-pc-recompile
For development; the launcher uses Launcher/build_game.py.
"""
from pathlib import Path
import subprocess as sp,sys,zlib,struct,hashlib
from concurrent.futures import ThreadPoolExecutor
kit=Path('/Applications/Need for Speed Classics PC Installer.app/Contents/Resources/kit')
disc=Path('work/native-disc')
out=Path('work/recomp');out.mkdir(parents=True,exist_ok=True)
disc.mkdir(parents=True,exist_ok=True)
if hashlib.sha256(Path('Deer Avenger 3.iso').read_bytes()).hexdigest()!='c7fc5df29cf20a15c13f0471f2c2d2a4f0bb75d38e44bdbf917aa98941c1f794':
 raise ValueError("Requires the verified English disc")
sp.run(['bsdtar','xf','Deer Avenger 3.iso','-C',disc,'CDDATA','Setup.EXE','DA3.id'],check=True)
exe=out/'DA3.exe'
exe.write_bytes(zlib.decompress((disc/'Setup.EXE').read_bytes()[203205:],-15))
root=disc/'CDDATA'
(root/'DA3.exe').write_bytes(exe.read_bytes())
files=[exe,root/'Behaviors/Da3.dll',root/'VxMath.dll',root/'CK2.dll',root/'imgutils.dll',*sorted((root/'Behaviors').glob('*.dll')),*sorted((root/'RenderEngines').glob('*.dll')),*sorted((root/'Plugins').glob('*.dll')),root/'binkw32.dll',root/'SMACKW32.DLL']
with (out/'coverage.txt').open('w') as report:
 for i,f in enumerate(dict.fromkeys(files)):
  tag='game' if i==0 else 'mod_'+f.stem.lower()
  b=f.read_bytes();base=struct.unpack_from('<I',b,struct.unpack_from('<I',b,60)[0]+52)[0]
  args=[sys.executable,'-B',kit/'recomp/x86lift.py',f,out/(tag+'.c')]
  if i:args+=['--table',tag]
  hooks=Path('Static')/(tag+'.hooks')
  if hooks.exists():args+=['--hooks',hooks]
  if (base==0x10000000 and f.name!='CK2.dll') or f.name=='Vx3D_GLR.dll':
   base=0x11000000+i*0x200000;args+=['--base',hex(base)]
  p=sp.run(args,capture_output=True,text=True)
  print(f.name,hex(base),p.stderr.strip()[:500],file=report,flush=True)
  p.check_returncode()
def compile_chunk(c):
 sp.run(['clang','-arch','arm64','-w','-O0','-I',kit/'runtime/x86','-c',c,'-o',c.with_suffix('.o')],check=True)
with ThreadPoolExecutor(max_workers=6) as workers:
 list(workers.map(compile_chunk,sorted(out.glob('*_[0-9][0-9].c'))))
