#!/usr/bin/env python3
"""Headless test of the same helper used by the AppKit window."""
import argparse, json, subprocess, os, sys, time, concurrent.futures
from pathlib import Path
parser=argparse.ArgumentParser()
parser.add_argument('program')
parser.add_argument('samples')
parser.add_argument('--standalone',action='store_true')
parser.add_argument('--width',type=int,default=1536)
args=parser.parse_args()
prog=[str(Path(args.program).resolve())]+([] if args.standalone else ['--worker'])
started=time.monotonic()
class Session:
    def __init__(self,i):
        self.i=i; self.p=None; self.id=0; self.result={}
    def message(self):
        data=self.p.stdout.readline()
        if not data: raise RuntimeError('child exited '+str(self.p.poll()))
        msg=json.loads(data)
        if 'error' in msg: raise RuntimeError(str(msg))
        raw=self.p.stdout.read(msg.get('bytes',0))
        assert len(raw)==msg.get('bytes',0)
        return msg,raw
    def request(self,rect,hidden,w,h,preview=False):
        self.id+=1
        data=dict(id=self.id,x=rect[0],y=rect[1],width=rect[2],height=rect[3],w=w,h=h,hidden=hidden,draft=preview,background=self.i>0)
        self.p.stdin.write(json.dumps(data).encode()+b'\n');self.p.stdin.flush()
        while True:
            m,pixels=self.message()
            if m.get('id')!=self.id:continue
            if m['event']=='draft':self.result['firstPreviewSeconds']=round(self.result['parseSeconds']+m['seconds'],3)
            if m['event']=='frame':
                assert len(pixels)==w*h*4
                return m,pixels
    def begin(self):
        filename=Path(args.samples)/('Wave-%d.svg'%self.i)
        self.p=subprocess.Popen(prog+[str(filename.resolve())],stdin=subprocess.PIPE,stdout=subprocess.PIPE)
        while True:
            m,_=self.message()
            if m['event']=='ready':break
        assert m['fast'] and m['w']==6000 and m['h']==4000 and m['size']>=300000000
        assert [l['name'] for l in m['layers']]==['Paper','筆觸','Fine strokes','細節','Mark','Hidden'],m
        assert m['layers'][2]['parent']==2 and not m['layers'][-1]['visible']
        self.result.update(file=filename.name,bytes=m['size'],objects=m['objects'],parseSeconds=round(m['seconds'],3),indexMiB=round(m['memory'],1))
        w=args.width;h=round(w*2/3)
        info,b=self.request((0,0,6000,4000),[6],w,h,True)
        mid=(h//2*w+w//2)*4
        assert b[mid:mid+4]==b'\xff'*4
        assert b[:4]!=b'\xff\x00\xff\xff'
        self.result.update(overviewSeconds=round(info['seconds'],3),memoryMiB=round(info['memory'],1))
        print('OPEN',self.result,flush=True)
        return self.result
    def inspect(self):
        # 10,000x, clipped to a tenth of a user unit across the diamond edge.
        info,b=self.request((3012.95,1986.96,.100,.080),[6],1000,800)
        c1=b[(100*1000+880)*4:][:4];c2=b[(700*1000+100)*4:][:4]
        assert c1!=c2 and b'\xff'*4 in (c1,c2),(c1,c2)
        self.result.update(zoom10000Seconds=round(info['seconds'],3))
        info,b=self.request((0,0,6000,4000),[1,2,6],900,600)
        assert b[:4]==bytes(4) and b[(300*900+450)*4:][:4]==b'\xff'*4
        info,b=self.request((0,0,6000,4000),[1,2,5],900,600)
        assert b[:4]==b'\xff\x00\xff\xff' and b[(300*900+450)*4:][:4]==bytes(4)
        info,b=self.request((0,0,6000,4000),[1,2,5,6],900,600)
        assert not any(b),'hidden parent leaked child strokes'
        info,b=self.request((2980,1980,40,40),[6],600,600)
        assert b[(300*600+300)*4:][:4]==b'\xff'*4
        self.result.update(layers='PASS',restored=True)
        print('INSPECT',self.i,self.result['zoom10000Seconds'],'s, solo/hidden/restored PASS',flush=True)
    def close(self):
        if self.p:
            self.p.stdin.close()
            try:self.p.wait(5)
            except subprocess.TimeoutExpired:self.p.terminate();self.p.wait()
sessions=[Session(i) for i in range(4)]
try:
    with concurrent.futures.ThreadPoolExecutor(max_workers=2) as ex:
        results=list(ex.map(lambda s:s.begin(),sessions))
    assert all(s.p.poll() is None for s in sessions)
    resident=sum(x['memoryMiB'] for x in results)
    print('All four open, summed helper footprints at overview %.1f MiB'%resident,flush=True)
    for s in sessions:s.inspect()
    print(json.dumps(dict(files=results,helperMiB=round(resident,1),elapsed=round(time.monotonic()-started,3)),ensure_ascii=False))
finally:
    for s in sessions:s.close()
