from pathlib import Path
import json,subprocess,sys
prog=sys.argv[1:]
assert prog and Path('formats/Pages.pdf').exists(), 'Run MakeMedia.py first, then pass the executable and --worker'
def check(f):
 p=subprocess.Popen(prog+[str(f.resolve())],stdout=subprocess.PIPE,stdin=subprocess.PIPE)
 def cmd(m):
  p.stdin.write(json.dumps(m).encode()+b'\n');p.stdin.flush()
  m=json.loads(p.stdout.readline());assert 'error' not in m,m
  return m,p.stdout.read(m.get('bytes',0))
 def draw(w,h,hidden=[],page=1):
  m,b=cmd(dict(id=11,w=w,h=h,x=0,y=0,width=w,height=h,hidden=hidden,page=page))
  assert len(b)==w*h*4
  return list(b[0:4]),list(b[(w*(h//2)+w//2)*4:][:4])
 try:
  m=json.loads(p.stdout.readline())
  assert 'error' not in m,m
  assert (m['w'],m['h'])==(420,300),m
  default=[l['index'] for l in m['layers'] if not l['visible']]
  colors=draw(m['w'],m['h'],default)
  print(f.name,m['pages'],'pages',colors,flush=True)
  if 'psd'==f.suffix[1:]:
   assert [r['name'] for r in m['layers']]==['Hidden','Art','Green','Red','Base'],m
   assert draw(420,300,[0,3,4])==([0,0,0,0],[8,175,93,255])
   assert draw(420,300,[0,1])==([40,65,132,255],[40,65,132,255])
   assert draw(420,300,[0,2,4])[1]==[255,40,16,255]
   assert draw(420,300,[1,4])==([255,170,0,255],[0,0,0,0])
  else:
   assert colors[0][2]>170 and colors[1][1]>90
  if f.name.startswith('Pages'):
   assert m['pages']==2
   m,_=cmd(dict(id=2,op='page',page=2));assert (m['w'],m['h'])==(260,390)
   left,center=draw(260,390,page=2)
   assert left[1]>140 and center[0]>200
  if f.name.startswith('Moving'):assert m['animated']==True and m['pages']==1
 finally:
  p.stdin.close();p.wait()
failures=[]
for f in sorted(Path('formats').iterdir()):
 if f.name.startswith('.'):continue
 try:check(f)
 except Exception as e:
  print(f.name,'FAIL',repr(e));failures.append(f.name)
print('failures',failures)
sys.exit(1 if failures else 0)
