"""Prepare the address space and static dispatch table from the user's disc."""
from pathlib import Path
import sys,struct,json,re,os
sys.path.insert(0,os.environ['KIT']+'/recomp')
from pe import PE
r=Path('work/recomp');out=Path('work/static')
root=Path('work/native-disc/CDDATA')
mods=[];dispatch={};symbol={};imports={};end=0
files={f.name:f for f in root.rglob('*') if f.suffix.lower()=='.dll'}
files['DA3.exe']=r/'DA3.exe'
for line in (r/'coverage.txt').read_text().splitlines():
 name,address,*_=line.split()
 base=int(address,16)
 p=PE(files[name].read_bytes())
 _,data,_,iat=p.image(base)
 tag='game' if name=='DA3.exe' else 'mod_'+Path(name).stem.lower()
 entry=base+p.entry_rva if p.entry_rva else 0
 mods.append((base,len(data),name,entry))
 (out/(name+'.img')).write_bytes(data)
 imports.update(iat)
 for sym,addr in p.exports.items():symbol[name.lower()+'!'+sym]=addr
 table=(r/(tag+'_table.c')).read_text()
 for addr in re.findall(r'\{0x([a-f0-9]+)u, f_',table):
  assert addr not in dispatch
  dispatch[addr]=tag
 if entry and '%08x'%entry not in dispatch:print('missing entry',name,hex(entry))
for b,size,n,_ in sorted(mods):
 assert b>=end
 end=b+size
with (out/'tables.c').open('w') as h:
 print('#include "x86.h"',file=h)
 for a in dispatch:print(f'extern void f_{a}(X86*);',file=h)
 print('const struct x86_fn_entry x86_functions[]={',file=h)
 for a in sorted(dispatch):print(f'{{0x{a},f_{a}}},',file=h)
 print('};const unsigned x86_function_count=%d;const uint32_t x86_entry=%d;'%(len(dispatch),mods[0][3]),file=h)
with (out/'images.h').open('w') as h:
 print('static Module modules[]={',file=h)
 for b,s,n,e in mods:print('{%d,%d,"%s",%d},'%(b,s,n,e),file=h)
 print('{0}};static Import imports[]={',file=h)
 for addr,n in imports.items():print('{%d,%d,%s},'%(addr,symbol.get(n,0),json.dumps(n)),file=h)
 print('{0}};',file=h)
print(len(dispatch),'functions',len(imports),'imports',len(set(imports.values())-set(symbol)),'external symbols')
