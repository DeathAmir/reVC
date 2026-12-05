#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs=std::filesystem;
static constexpr uint32_t SECTOR=2048;
static uint32_t u32(const std::vector<uint8_t>& b,size_t p){if(p+4>b.size())throw std::runtime_error("Unexpected end of file.");return uint32_t(b[p])|(uint32_t(b[p+1])<<8)|(uint32_t(b[p+2])<<16)|(uint32_t(b[p+3])<<24);}
static uint16_t u16(const std::vector<uint8_t>& b,size_t p){if(p+2>b.size())throw std::runtime_error("Unexpected end of file.");return uint16_t(b[p]|(uint16_t(b[p+1])<<8));}
static void w32(std::vector<uint8_t>& b,uint32_t v){for(int i=0;i<4;i++)b.push_back(uint8_t(v>>(i*8)));}
static void w16(std::vector<uint8_t>& b,uint16_t v){b.push_back(uint8_t(v));b.push_back(uint8_t(v>>8));}
static void set32(std::vector<uint8_t>& b,size_t p,uint32_t v){if(p+4>b.size())throw std::runtime_error("Invalid output offset.");for(int i=0;i<4;i++)b[p+i]=uint8_t(v>>(i*8));}
static std::string fixed(const std::vector<uint8_t>& b,size_t p,size_t n){if(p+n>b.size())throw std::runtime_error("Invalid string offset.");size_t e=p;while(e<p+n&&b[e])++e;return std::string(reinterpret_cast<const char*>(b.data()+p),e-p);}
static void fixedOut(std::vector<uint8_t>& b,const std::string& s,size_t n){if(s.size()>n)throw std::runtime_error("Name is too long.");b.insert(b.end(),s.begin(),s.end());b.insert(b.end(),n-s.size(),0);}
static std::vector<uint8_t> readFile(const fs::path& p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Cannot open: "+p.string());f.seekg(0,std::ios::end);auto n=f.tellg();if(n<0)throw std::runtime_error("Cannot get file size.");f.seekg(0);std::vector<uint8_t>b(static_cast<size_t>(n));if(!b.empty()&&!f.read(reinterpret_cast<char*>(b.data()),std::streamsize(b.size())))throw std::runtime_error("Cannot read file.");return b;}
static void writeFile(const fs::path& p,const std::vector<uint8_t>& b){std::ofstream f(p,std::ios::binary|std::ios::trunc);if(!f)throw std::runtime_error("Cannot create: "+p.string());if(!b.empty())f.write(reinterpret_cast<const char*>(b.data()),std::streamsize(b.size()));if(!f)throw std::runtime_error("Cannot write file.");}
static std::wstring fromUtf8(const std::string& s){std::wstring o;for(size_t i=0;i<s.size();){uint32_t c=uint8_t(s[i++]);if(c>=0xF0&&i+2<s.size()){c=((c&7)<<18)|((uint8_t(s[i])&63)<<12)|((uint8_t(s[i+1])&63)<<6)|(uint8_t(s[i+2])&63);i+=3;}else if(c>=0xE0&&i+1<s.size()){c=((c&15)<<12)|((uint8_t(s[i])&63)<<6)|(uint8_t(s[i+1])&63);i+=2;}else if(c>=0xC0&&i<s.size()){c=((c&31)<<6)|(uint8_t(s[i])&63);i++;}if(c<=0xFFFF)o.push_back(wchar_t(c));else{c-=0x10000;o.push_back(wchar_t(0xD800+(c>>10)));o.push_back(wchar_t(0xDC00+(c&1023)));}}return o;}
static std::string toUtf8(const std::wstring& s){std::string o;for(size_t i=0;i<s.size();i++){uint32_t c=uint16_t(s[i]);if(c>=0xD800&&c<=0xDBFF&&i+1<s.size()){uint32_t l=uint16_t(s[++i]);if(l>=0xDC00&&l<=0xDFFF)c=0x10000+((c-0xD800)<<10)+(l-0xDC00);}if(c<0x80)o.push_back(char(c));else if(c<0x800){o.push_back(char(0xC0|(c>>6)));o.push_back(char(0x80|(c&63)));}else if(c<0x10000){o.push_back(char(0xE0|(c>>12)));o.push_back(char(0x80|((c>>6)&63)));o.push_back(char(0x80|(c&63)));}else{o.push_back(char(0xF0|(c>>18)));o.push_back(char(0x80|((c>>12)&63)));o.push_back(char(0x80|((c>>6)&63)));o.push_back(char(0x80|(c&63)));}}return o;}
static std::wstring readWide(const std::vector<uint8_t>& b,size_t p,size_t end){std::wstring s;if(p>end||end>b.size())throw std::runtime_error("Invalid GXT string offset.");while(p+1<end){uint16_t c=u16(b,p);p+=2;if(!c)return s;s.push_back(wchar_t(c));}throw std::runtime_error("Unterminated GXT string.");}
static void writeWide(std::vector<uint8_t>& b,const std::wstring& s){for(auto c:s)w16(b,uint16_t(c));w16(b,0);}

struct GxtEntry{std::string key;std::wstring text;};
struct GxtTable{std::string name;std::vector<GxtEntry> entries;};
class GxtFile{
public:
 std::vector<GxtTable> tables;
 void load(const fs::path& p){
  auto b=readFile(p);if(b.size()<8||fixed(b,0,4)!="TABL")throw std::runtime_error("Not a Vice City GXT (TABL block missing).");
  uint32_t n=u32(b,4);if(n%12||n>b.size()-8)throw std::runtime_error("Invalid TABL directory.");
  tables.clear();
  for(size_t i=0;i<n/12;i++){
   size_t q=8+i*12;GxtTable t;t.name=fixed(b,q,8);size_t pos=u32(b,q+8);
   if(t.name.empty()||pos>=b.size())throw std::runtime_error("Invalid table entry.");
   if(t.name!="MAIN")pos+=8;
   if(fixed(b,pos,4)!="TKEY")throw std::runtime_error("TKEY block missing: "+t.name);
   uint32_t ks=u32(b,pos+4);if(ks%12||ks>b.size()-pos-8)throw std::runtime_error("Invalid TKEY block.");
   size_t dp=pos+8+ks;if(fixed(b,dp,4)!="TDAT")throw std::runtime_error("TDAT block missing: "+t.name);
   uint32_t ds=u32(b,dp+4);size_t base=dp+8;if(ds>b.size()-base)throw std::runtime_error("Invalid TDAT block.");
   for(size_t k=0;k<ks/12;k++){size_t kp=pos+8+k*12;uint32_t off=u32(b,kp);if(off>=ds)throw std::runtime_error("GXT text offset outside TDAT.");t.entries.push_back({fixed(b,kp+4,8),readWide(b,base+off,base+ds)});}
   tables.push_back(std::move(t));
  }
  if(tables.empty())throw std::runtime_error("GXT has no tables.");
 }
 void save(const fs::path& p)const{
  if(tables.empty())throw std::runtime_error("No GXT data to save.");
  std::vector<std::vector<uint8_t>> blocks;uint32_t tableSize=uint32_t(tables.size()*12);
  for(const auto& t:tables){
   if(t.name.empty()||t.name.size()>8)throw std::runtime_error("Table names must be 1–8 characters.");
   auto es=t.entries;std::stable_sort(es.begin(),es.end(),[](const auto&a,const auto&b){return a.key<b.key;});
   std::vector<uint8_t> keys,data;uint32_t off=0;
   for(const auto&e:es){if(e.key.empty()||e.key.size()>8)throw std::runtime_error("Keys must be 1–8 characters.");w32(keys,off);fixedOut(keys,e.key,8);std::vector<uint8_t>x;writeWide(x,e.text);if(x.size()>UINT32_MAX-off)throw std::runtime_error("GXT too large.");off+=uint32_t(x.size());data.insert(data.end(),x.begin(),x.end());}
   std::vector<uint8_t> block;if(t.name!="MAIN")fixedOut(block,t.name,8);
   block.insert(block.end(),{'T','K','E','Y'});w32(block,uint32_t(keys.size()));block.insert(block.end(),keys.begin(),keys.end());
   block.insert(block.end(),{'T','D','A','T'});w32(block,uint32_t(data.size()));block.insert(block.end(),data.begin(),data.end());blocks.push_back(std::move(block));
  }
  std::vector<uint8_t> out={'T','A','B','L'};w32(out,tableSize);uint32_t offset=8+tableSize;
  for(size_t i=0;i<tables.size();i++){fixedOut(out,tables[i].name,8);w32(out,offset);if(blocks[i].size()>UINT32_MAX-offset)throw std::runtime_error("GXT too large.");offset+=uint32_t(blocks[i].size());}
  for(auto& b:blocks)out.insert(out.end(),b.begin(),b.end());writeFile(p,out);
 }
};

struct ImgEntry{std::string name;std::vector<uint8_t> data;bool deleted=false;};
class ImgFile{
public:
 bool v2=false;std::vector<ImgEntry> entries;fs::path source;
 void load(const fs::path& p){
  auto b=readFile(p);source=p;entries.clear();
  if(b.size()>=8&&fixed(b,0,4)=="VER2"){
   v2=true;uint32_t n=u32(b,4);if(n>100000||uint64_t(n)*32+8>b.size())throw std::runtime_error("Invalid IMG v2 directory.");
   for(uint32_t i=0;i<n;i++){size_t q=8+size_t(i)*32;uint32_t off=u32(b,q),sz=u32(b,q+4);auto name=fixed(b,q+8,24);uint64_t a=uint64_t(off)*SECTOR,z=uint64_t(sz)*SECTOR;if(name.empty()||a+z>b.size())throw std::runtime_error("Invalid IMG entry: "+name);entries.push_back({name,{b.begin()+size_t(a),b.begin()+size_t(a+z)},false});}
  }else{
   v2=false;fs::path dp=p;if(p.extension()==".dir")source.replace_extension(".img");else dp.replace_extension(".dir");
   auto dir=readFile(dp);auto dat=readFile(source);if(dir.size()%32)throw std::runtime_error("Invalid IMG v1 DIR size.");
   for(size_t q=0;q<dir.size();q+=32){uint32_t off=u32(dir,q),sz=u16(dir,q+4);auto name=fixed(dir,q+8,24);uint64_t a=uint64_t(off)*SECTOR,z=uint64_t(sz)*SECTOR;if(name.empty())continue;if(a+z>dat.size())throw std::runtime_error("Invalid IMG v1 entry: "+name);entries.push_back({name,{dat.begin()+size_t(a),dat.begin()+size_t(a+z)},false});}
  }
  if(entries.empty())throw std::runtime_error("No IMG entries found.");
 }
 void save(const fs::path& p){
  std::vector<const ImgEntry*> list;for(auto&e:entries)if(!e.deleted)list.push_back(&e);
  std::vector<uint8_t> data,dir;
  if(v2){
   data.insert(data.end(),{'V','E','R','2'});w32(data,uint32_t(list.size()));data.resize(8+list.size()*32,0);uint32_t sector=uint32_t((data.size()+SECTOR-1)/SECTOR);data.resize(size_t(sector)*SECTOR,0);
   for(size_t i=0;i<list.size();i++){auto&e=*list[i];if(e.name.empty()||e.name.size()>23)throw std::runtime_error("IMG entry name must be 1–23 characters: "+e.name);uint32_t blocks=uint32_t((e.data.size()+SECTOR-1)/SECTOR);if(!blocks)blocks=1;size_t q=8+i*32;set32(data,q,sector);set32(data,q+4,blocks);std::copy(e.name.begin(),e.name.end(),data.begin()+q+8);size_t start=size_t(sector)*SECTOR;data.resize(start+size_t(blocks)*SECTOR,0);std::copy(e.data.begin(),e.data.end(),data.begin()+start);sector+=blocks;}
   writeFile(p,data);
  }else{
   uint32_t sector=0;for(auto* ep:list){auto&e=*ep;if(e.name.empty()||e.name.size()>23)throw std::runtime_error("IMG entry name must be 1–23 characters: "+e.name);uint32_t blocks=uint32_t((e.data.size()+SECTOR-1)/SECTOR);if(!blocks)blocks=1;if(blocks>65535)throw std::runtime_error("IMG v1 entry exceeds 65535 sectors.");w32(dir,sector);w16(dir,uint16_t(blocks));fixedOut(dir,e.name,24);size_t start=data.size();data.resize(start+size_t(blocks)*SECTOR,0);std::copy(e.data.begin(),e.data.end(),data.begin()+start);sector+=blocks;}
   writeFile(p,data);fs::path dp=p;dp.replace_extension(".dir");writeFile(dp,dir);
  }
  load(p);
 }
};

#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <windowsx.h>
#include <d3d11.h>
#include <dxgi.h>
#include <wrl/client.h>
#include "imgui.h"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_dx11.h"
#include <algorithm>
#include <memory>
#include <array>
#include <cstdio>
#include <cstdlib>

using Microsoft::WRL::ComPtr;
static std::wstring widen(const std::string& s){if(s.empty())return L"";int n=MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),nullptr,0);std::wstring r(n,0);MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),r.data(),n);return r;}
static std::string narrow(const std::wstring& s){if(s.empty())return "";int n=WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);std::string r(n,0);WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),r.data(),n,nullptr,nullptr);return r;}
static std::wstring chooseFile(HWND owner,const wchar_t* filter,bool save){wchar_t file[32768]{};OPENFILENAMEW o{};o.lStructSize=sizeof(o);o.hwndOwner=owner;o.lpstrFilter=filter;o.lpstrFile=file;o.nMaxFile=32768;o.Flags=OFN_EXPLORER|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);BOOL ok=save?GetSaveFileNameW(&o):GetOpenFileNameW(&o);return ok?file:L"";}
static std::wstring chooseFolder(HWND owner){BROWSEINFOW b{};b.hwndOwner=owner;b.lpszTitle=L"Choose extraction folder";b.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE;PIDLIST_ABSOLUTE id=SHBrowseForFolderW(&b);if(!id)return L"";wchar_t path[MAX_PATH]{};SHGetPathFromIDListW(id,path);CoTaskMemFree(id);return path;}
static void showError(HWND w,const std::exception&e){auto s=widen(e.what());MessageBoxW(w,s.c_str(),L"GXT Editor",MB_ICONERROR|MB_OK);}
static bool InputTextString(const char* label,std::string& value,const ImVec2& size=ImVec2(0,0),ImGuiInputTextFlags flags=0){struct State{std::string* s;};State state{&value};auto cb=[](ImGuiInputTextCallbackData*d)->int{if(d->EventFlag==ImGuiInputTextFlags_CallbackResize){auto*s=static_cast<State*>(d->UserData)->s;s->resize(size_t(d->BufTextLen));d->Buf=s->data();}return 0;};return ImGui::InputTextMultiline(label,value.data(),value.capacity()+1,size,flags|ImGuiInputTextFlags_CallbackResize,cb,&state);}
static bool InputTextSingleString(const char* label,std::string& value,ImGuiInputTextFlags flags=0){struct State{std::string*s;};State state{&value};auto cb=[](ImGuiInputTextCallbackData*d)->int{if(d->EventFlag==ImGuiInputTextFlags_CallbackResize){auto*s=static_cast<State*>(d->UserData)->s;s->resize(size_t(d->BufTextLen));d->Buf=s->data();}return 0;};return ImGui::InputText(label,value.data(),value.capacity()+1,flags|ImGuiInputTextFlags_CallbackResize,cb,&state);}
static void SetDarkStyle(){
 ImGuiStyle&s=ImGui::GetStyle();s.WindowRounding=12;s.ChildRounding=9;s.FrameRounding=6;s.PopupRounding=8;s.ScrollbarRounding=9;s.GrabRounding=6;s.TabRounding=6;s.WindowPadding=ImVec2(18,16);s.FramePadding=ImVec2(11,8);s.ItemSpacing=ImVec2(9,8);s.ItemInnerSpacing=ImVec2(7,6);s.ScrollbarSize=13;
 ImVec4*c=s.Colors;c[ImGuiCol_Text]=ImVec4(.90f,.93f,.96f,1);c[ImGuiCol_TextDisabled]=ImVec4(.43f,.49f,.56f,1);c[ImGuiCol_WindowBg]=ImVec4(.055f,.067f,.083f,1);c[ImGuiCol_ChildBg]=ImVec4(.075f,.09f,.11f,1);c[ImGuiCol_PopupBg]=ImVec4(.08f,.095f,.12f,1);c[ImGuiCol_Border]=ImVec4(.16f,.19f,.23f,1);c[ImGuiCol_FrameBg]=ImVec4(.105f,.125f,.15f,1);c[ImGuiCol_FrameBgHovered]=ImVec4(.14f,.18f,.21f,1);c[ImGuiCol_FrameBgActive]=ImVec4(.16f,.21f,.24f,1);c[ImGuiCol_TitleBg]=ImVec4(.045f,.055f,.07f,1);c[ImGuiCol_TitleBgActive]=ImVec4(.045f,.055f,.07f,1);c[ImGuiCol_Button]=ImVec4(.12f,.25f,.27f,1);c[ImGuiCol_ButtonHovered]=ImVec4(.15f,.36f,.37f,1);c[ImGuiCol_ButtonActive]=ImVec4(.10f,.29f,.30f,1);c[ImGuiCol_Header]=ImVec4(.12f,.25f,.27f,1);c[ImGuiCol_HeaderHovered]=ImVec4(.15f,.34f,.36f,1);c[ImGuiCol_HeaderActive]=ImVec4(.13f,.30f,.32f,1);c[ImGuiCol_CheckMark]=ImVec4(.30f,.83f,.76f,1);c[ImGuiCol_SliderGrab]=ImVec4(.25f,.70f,.67f,1);c[ImGuiCol_SliderGrabActive]=ImVec4(.35f,.86f,.79f,1);c[ImGuiCol_Tab]=ImVec4(.09f,.12f,.15f,1);c[ImGuiCol_TabHovered]=ImVec4(.15f,.34f,.36f,1);c[ImGuiCol_TabSelected]=ImVec4(.12f,.27f,.29f,1);c[ImGuiCol_Separator]=ImVec4(.16f,.20f,.23f,1);
}
static ComPtr<ID3D11Device> g_device;static ComPtr<ID3D11DeviceContext> g_context;static ComPtr<IDXGISwapChain> g_swap;static ComPtr<ID3D11RenderTargetView> g_target;
static void CreateTarget(){ComPtr<ID3D11Texture2D>b;if(SUCCEEDED(g_swap->GetBuffer(0,IID_PPV_ARGS(&b))))g_device->CreateRenderTargetView(b.Get(),nullptr,&g_target);}
static void CleanupTarget(){g_target.Reset();}
static bool CreateDevice(HWND h){DXGI_SWAP_CHAIN_DESC sd{};sd.BufferCount=2;sd.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;sd.OutputWindow=h;sd.SampleDesc.Count=1;sd.Windowed=TRUE;sd.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;UINT flags=0;
#if defined(_DEBUG)
 flags|=D3D11_CREATE_DEVICE_DEBUG;
#endif
 D3D_FEATURE_LEVEL level;const D3D_FEATURE_LEVEL levels[]={D3D_FEATURE_LEVEL_11_0,D3D_FEATURE_LEVEL_10_0};HRESULT hr=D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,flags,levels,2,D3D11_SDK_VERSION,&sd,&g_swap,&g_device,&level,&g_context);if(FAILED(hr))return false;CreateTarget();return g_target.Get()!=nullptr;}
static void DestroyDevice(){CleanupTarget();g_swap.Reset();g_context.Reset();g_device.Reset();}
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);
static HWND g_hwnd=nullptr;static bool g_minimize=false;static bool g_maximize=false;
static LRESULT CALLBACK WindowProc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 if(ImGui::GetCurrentContext()&&ImGui_ImplWin32_WndProcHandler(h,msg,wp,lp))return 1;
 switch(msg){
 case WM_SIZE:if(g_device.Get()&&wp!=SIZE_MINIMIZED){CleanupTarget();g_swap->ResizeBuffers(0,UINT(LOWORD(lp)),UINT(HIWORD(lp)),DXGI_FORMAT_UNKNOWN,0);CreateTarget();}return 0;
 case WM_SYSCOMMAND:if((wp&0xfff0)==SC_KEYMENU)return 0;break;
 case WM_NCHITTEST:{POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(h,&p);RECT r;GetClientRect(h,&r);const int grip=7;bool left=p.x<grip,right=p.x>=r.right-grip,top=p.y<grip,bottom=p.y>=r.bottom-grip;if(top&&left)return HTTOPLEFT;if(top&&right)return HTTOPRIGHT;if(bottom&&left)return HTBOTTOMLEFT;if(bottom&&right)return HTBOTTOMRIGHT;if(left)return HTLEFT;if(right)return HTRIGHT;if(top)return HTTOP;return HTCLIENT;}
 case WM_DESTROY:PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(h,msg,wp,lp);
}
class App{
 GxtFile gxt;ImgFile img;int tab=0,tableIndex=-1,entryIndex=-1;std::string status="Ready",gxtPath,imgPath,scmPath,editKey,editText,hexText,renameText;bool gxtDirty=false,imgDirty=false;std::string filter;
 void Status(const std::string&s){status=s;}
 void LoadGxt(){auto p=chooseFile(g_hwnd,L"Vice City GXT\0*.gxt\0All files\0*.*\0\0",false);if(p.empty())return;try{gxt.load(p);gxtPath=narrow(p);tableIndex=entryIndex=-1;if(!gxt.tables.empty()){tableIndex=0;if(!gxt.tables[0].entries.empty())SelectEntry(0);}gxtDirty=false;Status("Loaded GXT: "+narrow(p));}catch(const std::exception&e){showError(g_hwnd,e);}}
 void SaveGxt(){if(gxt.tables.empty())return;auto p=chooseFile(g_hwnd,L"Vice City GXT\0*.gxt\0\0",true);if(p.empty())return;try{gxt.save(p);gxtPath=narrow(p);gxtDirty=false;Status("Saved GXT: "+gxtPath);}catch(const std::exception&e){showError(g_hwnd,e);}}
 void SelectEntry(int n){if(tableIndex<0||tableIndex>=int(gxt.tables.size()))return;auto&v=gxt.tables[tableIndex].entries;if(n<0||n>=int(v.size()))return;entryIndex=n;editKey=v[n].key;editText=toUtf8(v[n].text);}
 void ApplyEntry(){if(tableIndex<0||entryIndex<0)return;if(editKey.empty()||editKey.size()>8){Status("Key must be 1-8 characters.");return;}auto&v=gxt.tables[tableIndex].entries;for(size_t i=0;i<v.size();i++)if(int(i)!=entryIndex&&v[i].key==editKey){Status("Duplicate GXT key.");return;}v[entryIndex].key=editKey;v[entryIndex].text=fromUtf8(editText);gxtDirty=true;Status("Entry updated. Save to write changes.");}
 void AddEntry(){if(tableIndex<0)return;auto&v=gxt.tables[tableIndex].entries;std::string k="NEW_KEY";int i=1;while(std::any_of(v.begin(),v.end(),[&](const auto&e){return e.key==k;}))k="KEY"+std::to_string(i++);v.push_back({k,L""});entryIndex=int(v.size()-1);editKey=k;editText.clear();gxtDirty=true;Status("New entry created.");}
 void DeleteEntry(){if(tableIndex<0||entryIndex<0)return;auto&v=gxt.tables[tableIndex].entries;v.erase(v.begin()+entryIndex);entryIndex=-1;editKey.clear();editText.clear();gxtDirty=true;Status("Entry deleted.");}
 void LoadScm(){auto p=chooseFile(g_hwnd,L"Script files\0*.scm;*.cs\0All files\0*.*\0\0",false);if(p.empty())return;try{auto b=readFile(p);std::ostringstream o;for(size_t i=0;i<b.size();i+=16){o<<std::uppercase<<std::hex<<std::setw(8)<<std::setfill('0')<<i<<": ";for(size_t j=i;j<std::min(i+16,b.size());j++)o<<std::setw(2)<<unsigned(b[j])<<' ';o<<'\n';}hexText=o.str();scmPath=narrow(p);Status("Loaded SCM: "+scmPath+" ("+std::to_string(b.size())+" bytes)");}catch(const std::exception&e){showError(g_hwnd,e);}}
 void SaveScm(){if(hexText.empty())return;auto p=chooseFile(g_hwnd,L"SCM file\0*.scm\0All files\0*.*\0\0",true);if(p.empty())return;try{std::vector<uint8_t>b;std::istringstream in(hexText);std::string line;while(std::getline(in,line)){auto c=line.find(':');if(c==std::string::npos)throw std::runtime_error("Expected OFFSET: bytes on each line.");std::istringstream row(line.substr(c+1));std::string t;while(row>>t){if(t.size()!=2||!std::all_of(t.begin(),t.end(),[](unsigned char x){return std::isxdigit(x);}))throw std::runtime_error("Invalid hex byte: "+t);b.push_back(uint8_t(std::stoul(t,nullptr,16)));}}if(b.empty())throw std::runtime_error("No bytes to save.");writeFile(p,b);scmPath=narrow(p);Status("Saved SCM: "+scmPath);}catch(const std::exception&e){showError(g_hwnd,e);}}
 int ImgSelected()const{return entryIndex;}
 void LoadImg(){auto p=chooseFile(g_hwnd,L"IMG archive\0*.img;*.dir\0All files\0*.*\0\0",false);if(p.empty())return;try{img.load(p);imgPath=narrow(p);entryIndex=-1;imgDirty=false;Status("Loaded IMG: "+imgPath+" ("+std::to_string(img.entries.size())+" entries)");}catch(const std::exception&e){showError(g_hwnd,e);}}
 void SaveImg(){if(img.entries.empty())return;auto p=chooseFile(g_hwnd,L"IMG archive\0*.img\0\0",true);if(p.empty())return;try{img.save(p);imgPath=narrow(p);imgDirty=false;Status("Rebuilt IMG: "+imgPath);}catch(const std::exception&e){showError(g_hwnd,e);}}
 void ImportImg(){if(img.entries.empty())return;wchar_t files[32768]{};OPENFILENAMEW o{};o.lStructSize=sizeof(o);o.hwndOwner=g_hwnd;o.lpstrFilter=L"All files\0*.*\0\0";o.lpstrFile=files;o.nMaxFile=32768;o.Flags=OFN_EXPLORER|OFN_ALLOWMULTISELECT|OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST;if(!GetOpenFileNameW(&o))return;try{auto addOne=[&](const fs::path&p){std::string n=narrow(p.filename().wstring());if(n.empty()||n.size()>23)throw std::runtime_error("IMG entry name must be 1-23 characters: "+n);for(const auto&e:img.entries)if(!e.deleted&&e.name==n)throw std::runtime_error("Duplicate IMG entry: "+n);img.entries.push_back({n,readFile(p),false});};wchar_t*cur=files;std::wstring dir=cur;fs::path dirPath(dir);cur+=dir.size()+1;if(!*cur)addOne(dirPath);else while(*cur){addOne(dirPath/fs::path(cur));cur+=wcslen(cur)+1;}imgDirty=true;Status("Imported files. Rebuild to save.");}catch(const std::exception&e){showError(g_hwnd,e);}}
 void ReplaceImg(){int n=ImgSelected();if(n<0||n>=int(img.entries.size()))return;auto p=chooseFile(g_hwnd,L"Replacement file\0*.*\0\0",false);if(p.empty())return;try{img.entries[n].data=readFile(p);imgDirty=true;Status("Entry replaced.");}catch(const std::exception&e){showError(g_hwnd,e);}}
 void RenameImg(){int n=ImgSelected();if(n<0||n>=int(img.entries.size()))return;if(renameText.empty()||renameText.size()>23){Status("Entry name must be 1-23 characters.");return;}img.entries[n].name=renameText;imgDirty=true;Status("Entry renamed.");}
 void DeleteImg(){int n=ImgSelected();if(n<0||n>=int(img.entries.size()))return;img.entries[n].deleted=true;entryIndex=-1;imgDirty=true;Status("Entry marked for deletion.");}
 void ExtractImg(){int n=ImgSelected();if(n<0||n>=int(img.entries.size()))return;auto p=chooseFile(g_hwnd,L"Save extracted entry\0*.*\0\0",true);if(p.empty())return;try{writeFile(p,img.entries[n].data);Status("Extracted "+img.entries[n].name);}catch(const std::exception&e){showError(g_hwnd,e);}}
 void ExtractAll(){if(img.entries.empty())return;auto p=chooseFolder(g_hwnd);if(p.empty())return;try{for(auto&e:img.entries)if(!e.deleted)writeFile(fs::path(p)/widen(e.name),e.data);Status("Extracted all archive entries.");}catch(const std::exception&e){showError(g_hwnd,e);}}
 void TopBar(){ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(16,8));ImGui::BeginChild("##topbar",ImVec2(0,48),false,ImGuiWindowFlags_NoScrollbar);ImGui::TextColored(ImVec4(.30f,.85f,.77f,1),"GXT");ImGui::SameLine(58);ImGui::TextUnformatted("EDITOR");ImGui::SameLine();ImGui::TextDisabled(" / VICE CITY MODDING TOOLS");ImGui::SameLine(ImGui::GetWindowWidth()-100);if(ImGui::SmallButton("_"))ShowWindow(g_hwnd,SW_MINIMIZE);ImGui::SameLine();if(ImGui::SmallButton("X"))PostMessageW(g_hwnd,WM_CLOSE,0,0);if(ImGui::IsWindowHovered()&&ImGui::IsMouseDragging(ImGuiMouseButton_Left)&&ImGui::GetMousePos().y<ImGui::GetWindowPos().y+48){ReleaseCapture();SendMessageW(g_hwnd,WM_NCLBUTTONDOWN,HTCAPTION,0);}ImGui::EndChild();ImGui::PopStyleVar();ImGui::Separator();}
 void Header(const char*title,const char*sub){ImGui::TextColored(ImVec4(.30f,.85f,.77f,1),"%s",title);ImGui::SameLine();ImGui::TextDisabled("%s",sub);ImGui::Spacing();}
 void GxtPanel(){Header("TEXT DATABASE","GXT / TABL / TKEY / TDAT");ImGui::BeginGroup();if(ImGui::Button("Open GXT",ImVec2(110,34)))LoadGxt();ImGui::SameLine();if(ImGui::Button("Save As",ImVec2(100,34)))SaveGxt();ImGui::SameLine();if(ImGui::Button("＋ Add",ImVec2(90,34)))AddEntry();ImGui::SameLine();if(ImGui::Button("Delete",ImVec2(90,34)))DeleteEntry();ImGui::SameLine();if(gxtDirty)ImGui::TextColored(ImVec4(1,.72f,.28f,1),"● Unsaved changes");else ImGui::TextDisabled("● Saved");ImGui::EndGroup();ImGui::Spacing();
  ImGui::BeginChild("##tables",ImVec2(180,0),true);ImGui::TextDisabled("TABLES");ImGui::Separator();for(int i=0;i<int(gxt.tables.size());i++){bool sel=tableIndex==i;if(ImGui::Selectable(gxt.tables[i].name.c_str(),sel)){tableIndex=i;entryIndex=-1;editKey.clear();editText.clear();}}ImGui::EndChild();ImGui::SameLine();
  ImGui::BeginChild("##entries",ImVec2(330,0),true);ImGui::TextDisabled("ENTRIES");ImGui::Separator();if(tableIndex>=0&&tableIndex<int(gxt.tables.size())){auto&v=gxt.tables[tableIndex].entries;for(int i=0;i<int(v.size());i++){std::string label=v[i].key+"  |  "+toUtf8(v[i].text);if(label.size()>62)label=label.substr(0,59)+"...";if(ImGui::Selectable(label.c_str(),entryIndex==i))SelectEntry(i);}}else ImGui::TextDisabled("Open a GXT file to browse entries.");ImGui::EndChild();ImGui::SameLine();
  ImGui::BeginChild("##editor",ImVec2(0,0),true);ImGui::TextDisabled("ENTRY EDITOR");ImGui::Separator();if(entryIndex>=0){ImGui::Text("Key");ImGui::SetNextItemWidth(220);InputTextSingleString("##key",editKey,ImGuiInputTextFlags_CharsNoBlank);ImGui::Spacing();ImGui::Text("Text");InputTextString("##gxttext",editText,ImVec2(-1,ImGui::GetContentRegionAvail().y-54));if(ImGui::Button("Apply changes",ImVec2(150,36)))ApplyEntry();}else ImGui::TextDisabled("Select an entry to edit its key and text.");ImGui::EndChild();
 }
 void ScmPanel(){Header("SCRIPT HEX VIEWER","SCM / CLEO / RAW BINARY");if(ImGui::Button("Open Script",ImVec2(120,34)))LoadScm();ImGui::SameLine();if(ImGui::Button("Save As",ImVec2(100,34)))SaveScm();ImGui::SameLine();ImGui::TextDisabled("Raw bytes only · no opcode disassembly");ImGui::Spacing();ImGui::BeginChild("##hexeditor",ImVec2(0,0),true);ImGui::PushFont(ImGui::GetIO().Fonts->Fonts.Size>1?ImGui::GetIO().Fonts->Fonts[1]:ImGui::GetIO().FontDefault);InputTextString("##hex",hexText,ImVec2(-1,-1));ImGui::PopFont();ImGui::EndChild();}
 void ImgPanel(){Header("ARCHIVE WORKBENCH","IMG V1 / V2");if(ImGui::Button("Open IMG",ImVec2(110,34)))LoadImg();ImGui::SameLine();if(ImGui::Button("Rebuild As",ImVec2(110,34)))SaveImg();ImGui::SameLine();if(ImGui::Button("Import",ImVec2(90,34)))ImportImg();ImGui::SameLine();if(ImGui::Button("Replace",ImVec2(90,34)))ReplaceImg();ImGui::SameLine();if(ImGui::Button("Extract",ImVec2(90,34)))ExtractImg();ImGui::SameLine();if(ImGui::Button("Extract All",ImVec2(105,34)))ExtractAll();ImGui::SameLine();if(ImGui::Button("Delete",ImVec2(85,34)))DeleteImg();ImGui::Spacing();
  ImGui::BeginChild("##imgentries",ImVec2(0,ImGui::GetContentRegionAvail().y-78),true);ImGui::Columns(3,"imgcols");ImGui::TextDisabled("ENTRY NAME");ImGui::NextColumn();ImGui::TextDisabled("SIZE");ImGui::NextColumn();ImGui::TextDisabled("STATUS");ImGui::NextColumn();ImGui::Separator();for(int i=0;i<int(img.entries.size());i++){auto&e=img.entries[i];if(e.deleted)continue;ImGui::PushID(i);if(ImGui::Selectable(e.name.c_str(),entryIndex==i,ImGuiSelectableFlags_SpanAllColumns)){entryIndex=i;renameText=e.name;}ImGui::NextColumn();ImGui::Text("%zu bytes",e.data.size());ImGui::NextColumn();ImGui::TextColored(e.deleted?ImVec4(1,.4f,.35f,1):ImVec4(.35f,.78f,.68f,1),e.deleted?"Removed":"Ready");ImGui::NextColumn();ImGui::PopID();}ImGui::Columns(1);ImGui::EndChild();ImGui::Text("Rename selected");ImGui::SameLine();ImGui::SetNextItemWidth(300);InputTextSingleString("##rename",renameText);ImGui::SameLine();if(ImGui::Button("Apply name"))RenameImg();if(imgDirty)ImGui::SameLine();if(imgDirty)ImGui::TextColored(ImVec4(1,.72f,.28f,1),"Unsaved archive changes");}
public:
 int Run(HINSTANCE instance,int show){
  WNDCLASSEXW wc{sizeof(wc)};wc.style=CS_CLASSDC;wc.lpfnWndProc=WindowProc;wc.hInstance=instance;wc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));wc.lpszClassName=L"GxtEditorImGui";RegisterClassExW(&wc);
  g_hwnd=CreateWindowExW(0,wc.lpszClassName,L"GXT Editor",WS_POPUP|WS_THICKFRAME|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,1320,820,nullptr,nullptr,instance,nullptr);if(!g_hwnd)return 1;if(!CreateDevice(g_hwnd)){DestroyDevice();UnregisterClassW(wc.lpszClassName,instance);return 2;}
  ShowWindow(g_hwnd,show);UpdateWindow(g_hwnd);IMGUI_CHECKVERSION();ImGui::CreateContext();ImGuiIO&io=ImGui::GetIO();io.ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard;io.IniFilename=nullptr;
  ImFontConfig cfg;cfg.OversampleH=2;cfg.OversampleV=2;cfg.PixelSnapH=true;ImFont*ui=io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf",17.0f,&cfg);if(!ui)ui=io.Fonts->AddFontDefault();ImFont*mono=io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\consola.ttf",15.0f,&cfg);if(!mono)mono=ui;io.Fonts->Build();
  ImGui_ImplWin32_Init(g_hwnd);ImGui_ImplDX11_Init(g_device.Get(),g_context.Get());SetDarkStyle();
  MSG msg{};bool running=true;while(running){while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);if(msg.message==WM_QUIT)running=false;}if(!running)break;
   ImGui_ImplDX11_NewFrame();ImGui_ImplWin32_NewFrame();ImGui::NewFrame();ImGuiViewport*vp=ImGui::GetMainViewport();ImGui::SetNextWindowPos(vp->WorkPos);ImGui::SetNextWindowSize(vp->WorkSize);ImGui::SetNextWindowViewport(vp->ID);ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,0);ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0);ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(16,8));ImGui::Begin("##main",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoBringToFrontOnFocus);TopBar();
   ImGui::BeginChild("##body",ImVec2(0,-30),false);ImGui::BeginTabBar("##tabs",ImGuiTabBarFlags_FittingPolicyScroll);if(ImGui::BeginTabItem("  GXT Text  ",nullptr,tab==0?ImGuiTabItemFlags_SetSelected:0)){tab=0;GxtPanel();ImGui::EndTabItem();}if(ImGui::BeginTabItem("  SCM Hex  ",nullptr,tab==1?ImGuiTabItemFlags_SetSelected:0)){tab=1;ScmPanel();ImGui::EndTabItem();}if(ImGui::BeginTabItem("  IMG Archive  ",nullptr,tab==2?ImGuiTabItemFlags_SetSelected:0)){tab=2;ImgPanel();ImGui::EndTabItem();}ImGui::EndTabBar();ImGui::EndChild();
   ImGui::Separator();ImGui::TextDisabled("%s",status.c_str());ImGui::End();ImGui::PopStyleVar(3);ImGui::Render();const float clear[4]={.055f,.067f,.083f,1};g_context->OMSetRenderTargets(1,g_target.GetAddressOf(),nullptr);g_context->ClearRenderTargetView(g_target.Get(),clear);ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());g_swap->Present(1,0);
  }
  ImGui_ImplDX11_Shutdown();ImGui_ImplWin32_Shutdown();ImGui::DestroyContext();DestroyDevice();DestroyWindow(g_hwnd);UnregisterClassW(wc.lpszClassName,instance);return int(msg.wParam);
 }
};
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR,int n){App app;return app.Run(h,n);}
