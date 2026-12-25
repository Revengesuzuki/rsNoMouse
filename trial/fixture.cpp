// Small window with known keyboard faults. "fixture.exe trap" adds a box that swallows Tab.
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commctrl.h>
static WNDPROC old;
static LRESULT CALLBACK greedy(HWND h,UINT m,WPARAM w,LPARAM l){ if(m==WM_GETDLGCODE) return DLGC_WANTALLKEYS; if(m==WM_CHAR&&w==9) return 0; return CallWindowProcW(old,h,m,w,l); }
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){ if(m==WM_DESTROY){PostQuitMessage(0);return 0;} return DefWindowProcW(h,m,w,l); }
int WINAPI wWinMain(HINSTANCE i,HINSTANCE,PWSTR cmd,int){
  WNDCLASSW c{}; c.lpfnWndProc=proc; c.hInstance=i; c.lpszClassName=L"rsFixture"; c.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1); c.hCursor=LoadCursor(0,IDC_ARROW); RegisterClassW(&c);
  HWND w=CreateWindowW(L"rsFixture",L"rs fixture",WS_OVERLAPPEDWINDOW|WS_VISIBLE,60,60,520,420,0,0,i,0);
  auto add=[&](const wchar_t* k,const wchar_t* t,DWORD s,int x,int y,int cx=140,int cy=26){ return CreateWindowW(k,t,WS_CHILD|WS_VISIBLE|s,x,y,cx,cy,w,0,i,0); };
  HWND first=add(L"BUTTON",L"Reachable",WS_TABSTOP,10,10);
  add(L"BUTTON",L"Forgotten",0,10,45);               // no Tab stop, no access key
  add(L"BUTTON",L"&Printed key",0,10,80);            // no Tab stop, has an access key
  add(L"BUTTON",L"Switched off",WS_TABSTOP|WS_DISABLED,10,115);
  add(L"EDIT",L"",WS_TABSTOP|WS_BORDER,10,150);      // no label in front, so no name
  add(L"BUTTON",L"",WS_TABSTOP,10,185);              // no name
  add(L"BUTTON",L"Red",WS_TABSTOP|WS_GROUP|BS_AUTORADIOBUTTON,200,10);
  add(L"BUTTON",L"Green",BS_AUTORADIOBUTTON,200,40);
  add(L"BUTTON",L"Blue",BS_AUTORADIOBUTTON,200,70);
  add(L"BUTTON",L"Tick",WS_TABSTOP|WS_GROUP|BS_AUTOCHECKBOX,200,110);
  add(L"BUTTON",L"Forgotten tick",BS_AUTOCHECKBOX,200,140);
  if(wcsstr(cmd,L"trap")){ HWND e=add(L"EDIT",L"text",WS_TABSTOP|WS_BORDER|ES_MULTILINE,10,230,300,60); old=(WNDPROC)SetWindowLongPtrW(e,GWLP_WNDPROC,(LONG_PTR)greedy); }
  add(L"BUTTON",L"Last",WS_TABSTOP,10,310);
  SetFocus(first); MSG m; while(GetMessageW(&m,0,0,0)>0) if(!IsDialogMessageW(w,&m)){TranslateMessage(&m);DispatchMessageW(&m);} }
