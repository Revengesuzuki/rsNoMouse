// Throwaway probe: walk a window with Tab, compare with the UI Automation tree.
// Sends Tab, Shift+Tab and the opening keys given on the command line. Never Enter or Space.
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <initguid.h>
#include <uiautomation.h>
#include <tlhelp32.h>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <algorithm>
using std::string; using std::vector; using std::wstring;

static string u8(const wchar_t* w){ if(!w) return ""; int n=WideCharToMultiByte(CP_UTF8,0,w,-1,0,0,0,0); string s(n>0?n-1:0,0); if(n>1) WideCharToMultiByte(CP_UTF8,0,w,-1,&s[0],n,0,0); for(char&c:s) if(c=='\n'||c=='\r'||c=='\t') c=' '; if(s.size()>70) s=s.substr(0,67)+"..."; return s; }
static const char* tn(int t){ static std::map<int,const char*> m={{50000,"Button"},{50002,"CheckBox"},{50003,"ComboBox"},{50004,"Edit"},{50005,"Hyperlink"},{50006,"Image"},{50007,"ListItem"},{50008,"List"},{50009,"Menu"},{50010,"MenuBar"},{50011,"MenuItem"},{50012,"ProgressBar"},{50013,"RadioButton"},{50014,"ScrollBar"},{50015,"Slider"},{50016,"Spinner"},{50017,"StatusBar"},{50018,"Tab"},{50019,"TabItem"},{50020,"Text"},{50021,"ToolBar"},{50022,"ToolTip"},{50023,"Tree"},{50024,"TreeItem"},{50025,"Custom"},{50026,"Group"},{50027,"Thumb"},{50028,"DataGrid"},{50029,"DataItem"},{50030,"Document"},{50031,"SplitButton"},{50032,"Window"},{50033,"Pane"},{50034,"Header"},{50035,"HeaderItem"},{50036,"Table"},{50037,"TitleBar"},{50038,"Separator"}}; auto i=m.find(t); return i==m.end()?"?":i->second; }
struct El{ string id,name,aid,cls,key,fw; int type=0,parent=-1; bool en=false,off=false,kf=false,inv=false; RECT r{}; HWND h=0; bool reached=false; };
static IUIAutomation* A;
static string rid(IUIAutomationElement* e){ SAFEARRAY* sa=0; string s; if(FAILED(e->GetRuntimeId(&sa))||!sa) return s; long lo,hi; SafeArrayGetLBound(sa,1,&lo); SafeArrayGetUBound(sa,1,&hi); for(long i=lo;i<=hi;i++){ int v; SafeArrayGetElement(sa,&i,&v); char b[16]; sprintf(b,"%x.",v); s+=b; } SafeArrayDestroy(sa); return s; }
static El rd(IUIAutomationElement* e){ El x; x.id=rid(e); BSTR b=0; BOOL f=0; UIA_HWND h=0;
  if(SUCCEEDED(e->get_CurrentName(&b))){x.name=u8(b);SysFreeString(b);} b=0;
  if(SUCCEEDED(e->get_CurrentAutomationId(&b))){x.aid=u8(b);SysFreeString(b);} b=0;
  if(SUCCEEDED(e->get_CurrentClassName(&b))){x.cls=u8(b);SysFreeString(b);} b=0;
  if(SUCCEEDED(e->get_CurrentAccessKey(&b))){x.key=u8(b);SysFreeString(b);} b=0;
  if(SUCCEEDED(e->get_CurrentFrameworkId(&b))){x.fw=u8(b);SysFreeString(b);}
  CONTROLTYPEID t=0; e->get_CurrentControlType(&t); x.type=t;
  if(SUCCEEDED(e->get_CurrentIsEnabled(&f))) x.en=f; f=0; if(SUCCEEDED(e->get_CurrentIsOffscreen(&f))) x.off=f; f=0;
  if(SUCCEEDED(e->get_CurrentIsKeyboardFocusable(&f))) x.kf=f; e->get_CurrentBoundingRectangle(&x.r);
  if(SUCCEEDED(e->get_CurrentNativeWindowHandle(&h))) x.h=(HWND)h;
  IUnknown* p=0; if(SUCCEEDED(e->GetCurrentPattern(UIA_InvokePatternId,&p))&&p){x.inv=true;p->Release();}
  return x; }
static DWORD T0; static vector<El> tree; static IUIAutomationTreeWalker* W;
static void walk(IUIAutomationElement* e,int parent,int depth){ if(tree.size()>4000||depth>40||GetTickCount()-T0>25000) return; int me=tree.size(); El x=rd(e); x.parent=parent; int t=x.type; tree.push_back(x);
  if(t==50009) return; IUIAutomationElement* c=0; W->GetFirstChildElement(e,&c); int n=0;
  while(c&&n++<400){ walk(c,me,depth+1); IUIAutomationElement* q=0; W->GetNextSiblingElement(c,&q); c->Release(); c=q; } }
static std::set<DWORD> pids; static DWORD root;
static void refresh(){ pids.insert(root); HANDLE s=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0); PROCESSENTRY32W p{sizeof p}; for(int k=0;k<4;k++) if(Process32FirstW(s,&p)) do if(pids.count(p.th32ParentProcessID)) pids.insert(p.th32ProcessID); while(Process32NextW(s,&p)); CloseHandle(s); }
static bool ours(HWND h){ DWORD p=0; GetWindowThreadProcessId(h,&p); return pids.count(p); }
static HWND best; static LONG area;
static BOOL CALLBACK ew(HWND h,LPARAM){ if(IsWindowVisible(h)&&ours(h)){ RECT r; GetWindowRect(h,&r); LONG a=(r.right-r.left)*(r.bottom-r.top); if(a>area){area=a;best=h;} } return TRUE; }
static void key(WORD v,bool up){ INPUT i{}; i.type=INPUT_KEYBOARD; i.ki.wVk=v; i.ki.wScan=MapVirtualKeyW(v,0); i.ki.dwFlags=up?KEYEVENTF_KEYUP:0; SendInput(1,&i,sizeof i); }
static bool combo(const string& s){ vector<WORD> v; size_t a=0; while(a<=s.size()){ size_t b=s.find('+',a); if(b==string::npos) b=s.size(); string t=s.substr(a,b-a); a=b+1; WORD k=0;
    if(t=="alt")k=VK_MENU; else if(t=="ctrl")k=VK_CONTROL; else if(t=="shift")k=VK_SHIFT; else if(t=="tab")k=VK_TAB; else if(t=="down")k=VK_DOWN; else if(t=="right")k=VK_RIGHT; else if(t=="esc")k=VK_ESCAPE; else if(t[0]=='f'&&t.size()>1)k=VK_F1+atoi(t.c_str()+1)-1; else if(t==",")k=VK_OEM_COMMA; else if(t.size()==1&&isalnum(t[0]))k=toupper(t[0]); else return false; v.push_back(k);} 
  for(WORD k:v) key(k,false); for(auto i=v.rbegin();i!=v.rend();++i) key(*i,true); return true; }
static bool HW;
static int hty(HWND h,const string& c){ LONG s=GetWindowLongW(h,GWL_STYLE); if(c=="Button"){int k=s&15; if(k==7)return 50026; if(k==4||k==9)return 50013; if(k==2||k==3||k==5||k==6)return 50002; return 50000;} if(c=="Edit"||c=="Scintilla")return 50004; if(c=="ComboBox"||c=="ComboBoxEx32")return 50003; if(c=="ListBox"||c=="SysListView32")return 50008; if(c=="SysTreeView32")return 50023; if(c=="SysTabControl32")return 50018; if(c=="ToolbarWindow32")return 50021; if(c=="msctls_trackbar32")return 50015; if(c=="msctls_updown32")return 50016; if(c=="SysHeader32")return 50034; if(c=="Static")return 50020; if(c=="msctls_statusbar32")return 50017; if(c=="ScrollBar")return 50014; return 50033; }
static El rh(HWND h){ El x; wchar_t b[300]=L""; char i[24]; sprintf(i,"%p",(void*)h); x.id=i; GetClassNameW(h,b,300); x.cls=u8(b); b[0]=0; InternalGetWindowText(h,b,300); x.name=u8(b); x.h=h; x.en=IsWindowEnabled(h); x.off=!IsWindowVisible(h); x.type=hty(h,x.cls); GetWindowRect(h,&x.r); x.fw="hwnd"; return x; }
static void hwalk(HWND h,int parent){ int me=tree.size(); El x=rh(h); x.parent=parent; tree.push_back(x); for(HWND c=GetWindow(h,GW_CHILD);c;c=GetWindow(c,GW_HWNDNEXT)) hwalk(c,me); }
static string focusId(El* out){ if(HW){ GUITHREADINFO g{sizeof g}; if(!GetGUIThreadInfo(0,&g)||!g.hwndFocus) return ""; El x=rh(g.hwndFocus); if(out)*out=x; return x.id; }  IUIAutomationElement* e=0; string s; if(SUCCEEDED(A->GetFocusedElement(&e))&&e){ El x=rd(e); s=x.id; if(out)*out=x; e->Release(); } return s; }
int wmain(int c,wchar_t** v){
  if(c<2){puts("probe <wait-ms> <keys|-> <cmdline>");return 2;}
  SetConsoleOutputCP(CP_UTF8); SetProcessDPIAware(); CoInitializeEx(0,COINIT_MULTITHREADED);
  HW=_wgetenv(L"PROBE_HWND")!=0; int wait=_wtoi(v[1]); string keys=u8(v[2]); wstring cmd; for(int i=3;i<c;i++){ if(i>3)cmd+=L' '; cmd+=v[i]; }
  if(!HW&&FAILED(CoCreateInstance(CLSID_CUIAutomation,0,CLSCTX_INPROC_SERVER,IID_IUIAutomation,(void**)&A))){puts("no UI Automation");return 2;}
  STARTUPINFOW si{sizeof si}; PROCESS_INFORMATION pi; if(!CreateProcessW(0,&cmd[0],0,0,0,0,0,0,&si,&pi)){printf("start failed %lu\n",GetLastError());return 2;} root=pi.dwProcessId;
  Sleep(wait); refresh(); EnumWindows(ew,0); if(!best){puts("no window");return 2;}
  auto front=[&](HWND h){ key(VK_MENU,false); key(VK_MENU,true); SetForegroundWindow(h); Sleep(400); };
  if(!ours(GetForegroundWindow())) front(best);
  if(keys!="-"){ size_t a=0; while(a<keys.size()){ size_t b=keys.find(' ',a); if(b==string::npos)b=keys.size(); refresh(); if(!ours(GetForegroundWindow())){puts("lost foreground before opening keys");return 2;} if(!combo(keys.substr(a,b-a))){puts("bad key");return 2;} Sleep(700); a=b+1; } Sleep(800); }
  refresh(); HWND w=GetForegroundWindow(); if(!ours(w)) w=best;
  wchar_t tt[200]; GetWindowTextW(w,tt,200); wchar_t cn[100]; GetClassNameW(w,cn,100); printf("WINDOW \"%s\" class=%s\n",u8(tt).c_str(),u8(cn).c_str());
  DWORD t0=T0=GetTickCount(); if(HW) hwalk(w,-1); else { A->get_ControlViewWalker(&W); IUIAutomationElement* re=0; A->ElementFromHandle((UIA_HWND)w,&re); if(!re){puts("no root");return 2;} walk(re,-1,0); size_t n1=tree.size(); Sleep(2500); tree.clear(); T0=GetTickCount(); walk(re,-1,0); if(tree.size()!=n1) printf("tree grew %zu -> %zu\n",n1,tree.size()); } printf("ELEMENTS %zu in %lu ms%s\n",tree.size(),GetTickCount()-t0,GetTickCount()-t0>25000?" (cut)":"");
  std::map<string,int> ix; for(size_t i=0;i<tree.size();i++) ix[tree[i].id]=i;
  vector<string> order; int unk=0; string stop="limit";
  auto go=[&](bool back){ string first,prev; int same=0; std::set<string> seen; for(int i=0;i<250;i++){ if(!ours(GetForegroundWindow())){stop="lost foreground";return;} if(GetForegroundWindow()!=w){stop="another window came up";return;}
      combo(back?"shift+tab":"tab"); Sleep(60); El f; string id=focusId(&f); if(id==prev){ Sleep(150); id=focusId(&f);} for(int k=0;k<4&&id.empty();k++){ Sleep(250); id=focusId(&f);} if(id.empty()){ GUITHREADINFO g{sizeof g}; GetGUIThreadInfo(0,&g); wchar_t b[100]=L"-"; if(g.hwndFocus)GetClassNameW(g.hwndFocus,b,100); printf("  no UIA focus, Win32 focus: %s\n",u8(b).c_str()); stop="no focus";return;}
      if(f.type==50011||f.type==50009){ stop="menu open"; return; }
      if(!back) printf("  %3d %-11s \"%s\" [%s]%s\n",i+1,tn(f.type),f.name.c_str(),f.cls.c_str(),ix.count(id)?"":" (not in list)");
      auto it=ix.find(id); if(it==ix.end()&&!HW){ IUIAutomationElement* e=0; A->GetFocusedElement(&e); for(int k=0;e&&k<12&&it==ix.end();k++){ IUIAutomationElement* q=0; W->GetParentElement(e,&q); e->Release(); e=q; if(e) it=ix.find(rid(e)); } if(e)e->Release(); if(it!=ix.end()&&tree[it->second].parent<0) it=ix.end(); }
      if(it!=ix.end()) tree[it->second].reached=true; else unk++;
      if(id==prev){ if(++same>=4){ if(!back){ combo("ctrl+tab"); Sleep(150); El g; string n=focusId(&g); printf("  stuck on %s \"%s\"; Ctrl+Tab %s\n",tn(f.type),f.name.c_str(),n!=id?"moves on":"does not move"); if(n!=id&&!seen.count(n)&&GetForegroundWindow()==w){ auto j=ix.find(n); if(j!=ix.end())tree[j->second].reached=true; seen.insert(n); prev=n; same=0; continue; } } stop="stuck";return;} } else same=0; prev=id;
      if(!same&&seen.count(id)){ stop="cycle"; return; } seen.insert(id);} };
  puts("TAB"); go(false); printf("  end: %s\n",stop.c_str()); string s1=stop; go(true); printf("SHIFT+TAB end: %s\n",stop.c_str());
  auto anc=[&](int i,std::initializer_list<int> ts){ for(int p=tree[i].parent;p>=0;p=tree[p].parent) for(int t:ts) if(tree[p].type==t) return p; return -1; };
  auto below=[&](int i){ for(size_t j=0;j<tree.size();j++) if(tree[j].reached&&(tree[i].type!=50018||(int)j==i||tree[j].type==50019)) for(int p=j;p>=0;p=tree[p].parent) if(p==i) return true; return false; };
  static const std::set<int> want={50000,50002,50003,50004,50005,50008,50013,50015,50016,50018,50023,50028,50030,50031};
  RECT wr; GetWindowRect(w,&wr); bool trapped=s1=="stuck"; int cand=0,win=0,ok=0,bad=0,grp=0,acc=0,nn=0;
  for(size_t i=0;i<tree.size();i++){ El&e=tree[i]; bool cu=(e.type==50025||e.type==50006)&&e.inv&&e.fw!="Qt"; if(!want.count(e.type)&&!cu) continue; if(!e.en||e.off||e.r.right-e.r.left<3||e.r.bottom-e.r.top<3) continue;
    RECT in; if(!IntersectRect(&in,&e.r,&wr)) continue; if(e.cls=="ItemsControl") continue;
    int par=e.parent; if(e.type==50031&&par>=0&&(tree[par].type==50000||tree[par].type==50031)) continue;
    if(anc(i,{50037,50014,50015,50016,50003,50009,50010,50034,50007,50024,50029,50036})>=0) continue;
    cand++; string why; bool r=below(i); 
    if(!r&&e.type==50013) for(auto&o:tree) if(o.parent==e.parent&&o.type==50013&&o.reached) {r=true;break;}
    if(!r&&(anc(i,{50021})>=0)) why="group";
    static const std::set<string> cap={"MinimizeButton","MaximizeButton","RestoreButton","CloseButton"}; if(!r&&why.empty()&&cap.count(e.aid)) why="window-button";
    if(!r&&why.empty()){ wchar_t b[200]=L""; if(e.h) GetWindowTextW(e.h,b,200); string s=u8(b); size_t p=s.find('&'); if(!e.key.empty()||(p!=string::npos&&p+1<s.size()&&s[p+1]!='&')) why="access-key"; }
    const char* st=r?"ok":why=="group"?"GROUP":why=="access-key"?"ACCESSKEY":why=="window-button"?"WINBUTTON":trapped?"BEHINDSTUCK":"UNREACHED"; if(r)ok++; else if(why=="group")grp++; else if(!why.empty())acc++; else bad++;
    if(!r&&why!="group") printf("%-10s %-11s \"%s\" id=%s cls=%s fw=%s focusable=%d tabstop=%d rect=%ld,%ld,%ldx%ld in=%s\n",st,tn(e.type),e.name.c_str(),e.aid.c_str(),e.cls.c_str(),e.fw.c_str(),e.kf,e.h?!!(GetWindowLongW(e.h,GWL_STYLE)&WS_TABSTOP):-1,e.r.left,e.r.top,e.r.right-e.r.left,e.r.bottom-e.r.top,par<0?"":(string(tn(tree[par].type))+":"+tree[par].cls+":"+tree[par].aid).c_str());
    if(e.reached&&e.name.find_first_not_of(" ")==string::npos){ nn++; printf("%-10s %-11s id=%s cls=%s rect=%ld,%ld,%ldx%ld\n","NONAME",tn(e.type),e.aid.c_str(),e.cls.c_str(),e.r.left,e.r.top,e.r.right-e.r.left,e.r.bottom-e.r.top);} }
  printf("SUMMARY candidates=%d reached=%d unreached=%d group=%d accesskey=%d noname=%d unknownfocus=%d tab=%s\n",cand,ok,bad,grp,acc,nn,unk,s1.c_str());
  fflush(stdout); for(DWORD p:pids){ HANDLE h=OpenProcess(PROCESS_TERMINATE,0,p); if(h){TerminateProcess(h,0);CloseHandle(h);} }
  return bad?1:0; }
