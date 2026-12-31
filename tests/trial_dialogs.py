"""Turns the dialog templates in PE files into made-up walks. No text is kept, only kinds, places and order."""
import struct,sys,os,json,hashlib
def res(data):
    if data[:2]!=b'MZ': return
    pe=struct.unpack_from('<I',data,60)[0]
    if data[pe:pe+4]!=b'PE\0\0': return
    n,opt=struct.unpack_from('<H',data,pe+6)[0],struct.unpack_from('<H',data,pe+20)[0]
    magic=struct.unpack_from('<H',data,pe+24)[0]
    dd=pe+24+(112 if magic==0x20b else 96)
    rva=struct.unpack_from('<I',data,dd+16)[0]
    if not rva: return
    secs=[struct.unpack_from('<IIII',data,pe+24+opt+40*i+8) for i in range(n)]
    def off(v):
        for vs,va,rs,ro in secs:
            if va<=v<va+max(vs,rs): return v-va+ro
        raise ValueError
    base=off(rva)
    def entries(o):
        a,b=struct.unpack_from('<HH',data,o+12)
        for i in range(a+b): yield struct.unpack_from('<II',data,o+16+8*i)
    for t,o in entries(base):
        if t!=5: continue
        for nm,o2 in entries(base+(o&0x7fffffff)):
            for lang,o3 in entries(base+(o2&0x7fffffff)):
                d,s=struct.unpack_from('<II',data,base+o3)
                yield data[off(d):off(d)+s]; break
def parse(b):
    p=0
    def u16():
        nonlocal p; v=struct.unpack_from('<H',b,p)[0]; p+=2; return v
    def i16():
        nonlocal p; v=struct.unpack_from('<h',b,p)[0]; p+=2; return v
    def u32():
        nonlocal p; v=struct.unpack_from('<I',b,p)[0]; p+=4; return v
    def sz():
        nonlocal p
        v=u16()
        if v==0: return ''
        if v==0xffff: return u16()
        s=[v]
        while (v:=u16()): s.append(v)
        return ''.join(map(chr,s))
    ex=struct.unpack_from('<HH',b,0)==(1,0xffff)
    if ex: p=12; exs=0; st=u32()
    else: st=u32(); u32()
    n=u16(); R=[i16() for _ in range(4)]
    sz(); sz(); sz()
    if st&0x40:
        u16()
        if ex: u16(); u16()
        sz()
    items=[]
    for _ in range(n):
        p=(p+3)&~3
        if ex: u32(); u32(); s=u32()
        else: s=u32(); u32()
        x,y,w,h=[i16() for _ in range(4)]
        if ex: u32()
        else: u16()
        c=sz(); t=sz(); extra=u16()
        if extra: p+=extra if ex else max(extra-2,0)
        items.append((s,x,y,w,h,c,t))
    return R,items
KIND={0x80:'Button',0x81:'Edit',0x82:'Text',0x83:'List',0x84:'ScrollBar',0x85:'ComboBox','button':'Button','edit':'Edit','static':'Text','listbox':'List','combobox':'ComboBox','sysListView32'.lower():'List','systreeview32':'Tree','msctls_trackbar32':'Slider','systabcontrol32':'Tab','syslink':'Hyperlink','msctls_updown32':'Spinner','richedit20w':'Edit','comboboxex32':'ComboBox'}
def walk(b):
    R,items=parse(b)
    X=lambda v:round(v*1.5); Y=lambda v:round(v*1.625)
    els=[{"type":"Window","name":"W","rect":[0,0,max(X(R[2]),1),max(Y(R[3]),1)]}]; stops=[]
    for k,(s,x,y,w,h,c,t) in enumerate(items):
        if not s&0x10000000 or w<=0 or h<=0: continue
        kind=KIND.get(c.lower() if isinstance(c,str) else c,'Custom')
        if kind=='Button':
            low=s&15; kind={7:'Group',2:'CheckBox',3:'CheckBox',5:'CheckBox',6:'CheckBox',4:'RadioButton',9:'RadioButton'}.get(low,'Button')
        if kind=='ComboBox': h=14
        e={"parent":0,"type":kind,"name":f"{kind[0]}{k}","framework":"Win32","rect":[X(x),Y(y),max(X(w),1),max(Y(h),1)],"focusable":kind not in('Text','Group')}
        els.append(e)
        if s&0x10000 and not s&0x08000000 and kind not in('Text','Group'): stops.append(len(els)-1)
    # Only one radio button of a group in a row is a stop.
    keep=[]
    for i in stops:
        if els[i]["type"]=='RadioButton' and keep and els[keep[-1]]["type"]=='RadioButton' and keep[-1]==i-1: continue
        keep.append(i)
    stops=keep
    if len(stops)<4: return None
    st=[{"key":"Tab","uia":i} for i in stops[1:]+[stops[0]]]
    if stops[0]: st.append({"key":"Tab","uia":stops[1]})
    order=[stops[1]]+[]
    back=stops[::-1]; k=back.index(stops[1])
    cyc=back[k+1:]+back[:k+1]
    st+=[{"key":"Shift+Tab","uia":i} for i in cyc+[cyc[0]]]
    return {"format":1,"program":"d","title":"W","window":els[0]["rect"],"elements":els,"start":{"uia":stops[0]},"steps":st}
if __name__=='__main__':
    out=sys.argv[1]; os.makedirs(out,exist_ok=True); seen=set(); bad=files=0
    for root in sys.argv[2:]:
        for d,_,fs in os.walk(root):
            for f in fs:
                if not f.lower().endswith(('.dll','.exe','.cpl','.ocx','.mui','.pyd')): continue
                try: data=open(os.path.join(d,f),'rb').read()
                except OSError: continue
                files+=1
                try: L=list(res(data))
                except Exception: bad+=1; continue
                for b in L:
                    try: w=walk(b)
                    except Exception: bad+=1; continue
                    if not w: continue
                    s=json.dumps(w); h=hashlib.sha256(json.dumps([w["elements"],w["start"]]).encode()).hexdigest()[:12]
                    if h in seen: continue
                    seen.add(h); open(os.path.join(out,h+'.json'),'w').write(s)
    print(files,'files',len(seen),'dialogs with four stops or more',bad,'unread')
