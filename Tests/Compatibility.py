"""Small, independent SVG tests for both backends. Uses only Python's standard library."""
import json,subprocess,sys,tempfile,os
from pathlib import Path
exe=sys.argv[1:]
def doc(data):
    return ('<svg xmlns="http://www.w3.org/2000/svg" width="160" height="100" viewBox="0 0 160 100">'+data+'</svg>').encode('utf8')
def rgba(buf,x,y):
    i=(y*160+x)*4
    return tuple(buf[i:i+4])
def run(data,masks=((),),invalid=False):
    with tempfile.TemporaryDirectory() as t:
        file=Path(t)/'check.svg';file.write_bytes(data)
        p=subprocess.Popen(exe+[str(file)],stdin=subprocess.PIPE,stdout=subprocess.PIPE)
        try:
            m=json.loads(p.stdout.readline())
            while m['event']=='loading':m=json.loads(p.stdout.readline())
            if invalid:
                assert m['event']=='error',m
                return
            assert m['event']=='ready',m
            result=[]
            for i,mask in enumerate(masks):
                p.stdin.write(json.dumps(dict(id=i,w=160,h=100,x=0,y=0,width=160,height=100,hidden=mask)).encode()+b'\n')
                p.stdin.flush()
                out=json.loads(p.stdout.readline())
                while out['event']=='drawing':out=json.loads(p.stdout.readline())
                assert out['event']=='frame',out
                result.append(p.stdout.read(out['bytes']))
            return m,result
        finally:
            p.stdin.close();p.wait(timeout=5)
base='<g id="Base"><rect width="160" height="100" fill="#123456"/></g><g id="Invisible" style="display:none"><circle cx="80" cy="50" r="40" fill="#faa122"/></g>'
for extra in ('','<text x="10" y="15">Test 測試</text>'):
    m,b=run(doc(base+extra),[[2],[],[1,2,0]])
    print('Fast path' if m['fast'] else 'Native path',rgba(b[0],80,50),rgba(b[1],80,50),flush=True)
    assert rgba(b[0],80,50)==(18,52,86,255)
    assert rgba(b[1],80,50)==(250,161,34,255)
    assert not any(b[2])
m,b=run(doc('<defs><linearGradient id="grad"><stop stop-color="#080"/><stop offset="1" stop-color="#fff"/></linearGradient></defs><g id="gradients"><path d="M0 0H160V100H0Z" fill="url(#grad)"/></g>'))
assert rgba(b[0],5,60)[0]<60 and rgba(b[0],155,60)[0]>200
m,b=run(doc('<g opacity=".5" fill="red"><rect width="130" height="95"/><circle fill="blue" cx="60" cy="40" r="30"/></g>'))
assert rgba(b[0],60,40)[2:]==(128,128) and rgba(b[0],10,10)==(128,0,0,128)
m,b=run(doc('<g transform="translate(30,25) scale(2 1)"><path fill="#00ffff" d="M0 0h50v40H0Z"/></g>'))
assert rgba(b[0],100,45)==(0,255,255,255) and rgba(b[0],15,10)==(0,0,0,0)
m,b=run(b'<?xml version="1.0" encoding="UTF-8"?>\n<!DOCTYPE svg PUBLIC "-//W3C//DTD SVG 1.1//EN" "http://www.w3.org/Graphics/SVG/1.1/DTD/svg11.dtd">\n'+doc(base))
assert m['w']==160
for bad in [b'<svg><path>',b'not an SVG',doc('<script>alert(1)</script>'),doc('<image href="https://invalid.example/x.png"/>'),doc('<rect fill="url(file:///tmp/no)"/>'),b'<!DOCTYPE svg [<!ENTITY x "hello">]>'+doc('<text>&x;</text>')]:
    run(bad,invalid=True)
print('PASS visibility, nested SVG styles, fallback text, gradients, opacity, bounds, XML declarations and invalid input')
# When a large drawing contains a few gradients, retain geometry indexing
# before and after the native fragments. Validate ordering and group visibility.
padding='<!--'+(' '*(1024*1024))+'-->'
defs='<defs><linearGradient id="fade"><stop stop-color="#010203"/><stop offset="1" stop-color="#ffffff"/></linearGradient></defs>'
body=('<g id="Paper"><rect width="160" height="100" fill="#cc3300"/></g>'
      '<g id="Tint" transform="translate(10 10)"><rect width="140" height="80" fill="url(#fade)"/></g>'
      '<g id="Ink"><rect x="51" y="30" width="50" height="35" fill="#015d97"/></g>')
m,b=run(doc(padding+defs+body),[[],[2],[1,3]])
assert m['fast'] and m['nativeFragments']==1,m
assert rgba(b[0],5,50)==(204,51,0,255) and rgba(b[0],75,50)==(1,93,151,255)
assert rgba(b[0],15,50)[0]<30 and rgba(b[0],145,50)[0]>210
assert rgba(b[1],15,50)==(204,51,0,255) and rgba(b[1],75,50)==(1,93,151,255)
assert rgba(b[2],5,50)==(0,0,0,0) and rgba(b[2],75,50)[3]==255
m,b=run(doc(padding+defs+'<g opacity=".5">'+body+'</g>'))
assert not m['fast'] and m['nativeFragments']==0
print('PASS large mixed SVG indexing, gradient order, transforms, masks and transparency fallback')
