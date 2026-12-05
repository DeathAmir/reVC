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
#include <commctrl.h>
#include <commdlg.h>
#include <shlobj.h>
#include <shellapi.h>
#include <algorithm>
#include <memory>

static std::wstring widen(const std::string& s){if(s.empty())return L"";int n=MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),nullptr,0);std::wstring r(n,0);MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),r.data(),n);return r;}
static std::string narrow(const std::wstring& s){if(s.empty())return "";int n=WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);std::string r(n,0);WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),r.data(),n,nullptr,nullptr);return r;}
static std::wstring chooseFile(HWND owner,const wchar_t* filter,bool save){wchar_t file[32768]{};OPENFILENAMEW o{};o.lStructSize=sizeof(o);o.hwndOwner=owner;o.lpstrFilter=filter;o.lpstrFile=file;o.nMaxFile=32768;o.Flags=OFN_EXPLORER|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);BOOL ok=save?GetSaveFileNameW(&o):GetOpenFileNameW(&o);return ok?file:L"";}
static std::wstring chooseFolder(HWND owner){BROWSEINFOW b{};b.hwndOwner=owner;b.lpszTitle=L"Choose extraction folder";b.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE;PIDLIST_ABSOLUTE id=SHBrowseForFolderW(&b);if(!id)return L"";wchar_t path[MAX_PATH]{};SHGetPathFromIDListW(id,path);CoTaskMemFree(id);return path;}
static void showError(HWND w,const std::exception&e){auto s=widen(e.what());MessageBoxW(w,s.c_str(),L"GXT Editor",MB_ICONERROR|MB_OK);}
static std::wstring getText(HWND h){int n=GetWindowTextLengthW(h);std::wstring s(size_t(n)+1,0);GetWindowTextW(h,s.data(),n+1);s.resize(n);return s;}
static void setText(HWND h,const std::wstring&s){SetWindowTextW(h,s.c_str());}
static constexpr int ID_TAB=100,ID_G_OPEN=101,ID_G_SAVE=102,ID_G_ADD=103,ID_G_DEL=104,ID_G_APPLY=105,ID_G_TABLES=106,ID_G_ENTRIES=107,ID_G_KEY=108,ID_G_TEXT=109,ID_S_OPEN=201,ID_S_SAVE=202,ID_S_TEXT=203,ID_I_OPEN=301,ID_I_SAVE=302,ID_I_IMPORT=303,ID_I_REPLACE=304,ID_I_RENAME=305,ID_I_DELETE=306,ID_I_EXTRACT=307,ID_I_ALL=308,ID_I_LIST=309;
class App{
 HWND win{},tab{},status{},tables{},entries{},key{},gtext{},stext{},imglist{};
 GxtFile gxt;ImgFile img;int tableIndex=-1,entryIndex=-1;HFONT font{};
 HWND make(const wchar_t*cls,const wchar_t*text,DWORD style,int x,int y,int w,int h,int id){HWND hnd=CreateWindowExW(0,cls,text,WS_CHILD|WS_VISIBLE|style,x,y,w,h,win,(HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);if(font)SendMessageW(hnd,WM_SETFONT,(WPARAM)font,TRUE);return hnd;}
 void button(const wchar_t*t,int x,int id){make(L"BUTTON",t,WS_TABSTOP|BS_PUSHBUTTON,x,45,104,30,id);}
 void panel(int index,bool show){for(HWND h=GetWindow(win,GW_CHILD);h;h=GetWindow(h,GW_HWNDNEXT)){int id=GetDlgCtrlID(h);bool is=(index==0&&id>=ID_G_OPEN&&id<=ID_G_TEXT)||(index==1&&id>=ID_S_OPEN&&id<=ID_S_TEXT)||(index==2&&id>=ID_I_OPEN&&id<=ID_I_LIST);if(is)ShowWindow(h,show?SW_SHOW:SW_HIDE);}}
 void statusText(const std::wstring&s){setText(status,s);}
 void refreshGEntries(){SendMessageW(entries,LB_RESETCONTENT,0,0);setText(key,L"");setText(gtext,L"");entryIndex=-1;if(tableIndex<0||tableIndex>=int(gxt.tables.size()))return;for(auto&e:gxt.tables[tableIndex].entries){auto s=widen(e.key+" | "+toUtf8(e.text));SendMessageW(entries,LB_ADDSTRING,0,(LPARAM)s.c_str());}}
 void openG(){auto p=chooseFile(win,L"Vice City GXT\0*.gxt\0All files\0*.*\0\0",false);if(p.empty())return;try{gxt.load(p);SendMessageW(tables,LB_RESETCONTENT,0,0);for(auto&t:gxt.tables){auto s=widen(t.name);SendMessageW(tables,LB_ADDSTRING,0,(LPARAM)s.c_str());}tableIndex=-1;if(!gxt.tables.empty()){SendMessageW(tables,LB_SETCURSEL,0,0);selectTable();}statusText(L"GXT loaded: "+p);}catch(const std::exception&e){showError(win,e);}}
 void saveG(){if(gxt.tables.empty()){MessageBoxW(win,L"Open a GXT first.",L"GXT Editor",MB_ICONINFORMATION);return;}auto p=chooseFile(win,L"Vice City GXT\0*.gxt\0\0",true);if(p.empty())return;try{gxt.save(p);statusText(L"Saved: "+p);}catch(const std::exception&e){showError(win,e);}}
 void selectTable(){int n=(int)SendMessageW(tables,LB_GETCURSEL,0,0);if(n<0||n>=int(gxt.tables.size()))return;tableIndex=n;refreshGEntries();}
 void selectEntry(){int n=(int)SendMessageW(entries,LB_GETCURSEL,0,0);if(n<0||tableIndex<0)return;auto&v=gxt.tables[tableIndex].entries;if(n>=int(v.size()))return;entryIndex=n;setText(key,widen(v[n].key));setText(gtext,v[n].text);}
 void applyG(){if(tableIndex<0||entryIndex<0)return;auto k=narrow(getText(key));if(k.empty()||k.size()>8){MessageBoxW(win,L"Key length must be 1-8 characters.",L"GXT Editor",MB_ICONWARNING);return;}auto&v=gxt.tables[tableIndex].entries;for(size_t i=0;i<v.size();i++)if(int(i)!=entryIndex&&v[i].key==k){MessageBoxW(win,L"Duplicate key.",L"GXT Editor",MB_ICONWARNING);return;}v[entryIndex].key=k;v[entryIndex].text=getText(gtext);refreshGEntries();SendMessageW(entries,LB_SETCURSEL,entryIndex,0);selectEntry();}
 void addG(){if(tableIndex<0)return;auto&v=gxt.tables[tableIndex].entries;std::string k="NEW_KEY";int suffix=1;while(std::any_of(v.begin(),v.end(),[&](const auto&e){return e.key==k;}))k="KEY"+std::to_string(suffix++);v.push_back({k,L""});refreshGEntries();SendMessageW(entries,LB_SETCURSEL,(WPARAM)(v.size()-1),0);selectEntry();}
 void delG(){if(tableIndex<0||entryIndex<0)return;if(MessageBoxW(win,L"Delete selected GXT entry?",L"Confirm",MB_YESNO|MB_ICONQUESTION)!=IDYES)return;auto&v=gxt.tables[tableIndex].entries;v.erase(v.begin()+entryIndex);refreshGEntries();}
 void openS(){auto p=chooseFile(win,L"Script files\0*.scm;*.cs\0All files\0*.*\0\0",false);if(p.empty())return;try{auto b=readFile(p);std::ostringstream o;for(size_t i=0;i<b.size();i+=16){o<<std::uppercase<<std::hex<<std::setw(8)<<std::setfill('0')<<i<<": ";for(size_t j=i;j<std::min(i+16,b.size());j++)o<<std::setw(2)<<unsigned(b[j])<<' ';o<<'\n';}setText(stext,widen(o.str()));statusText(L"SCM loaded: "+p);}catch(const std::exception&e){showError(win,e);}}
 void saveS(){auto raw=narrow(getText(stext));if(raw.empty())return;auto p=chooseFile(win,L"SCM file\0*.scm\0All files\0*.*\0\0",true);if(p.empty())return;try{std::vector<uint8_t>b;std::istringstream in(raw);std::string line;while(std::getline(in,line)){auto c=line.find(':');if(c==std::string::npos)throw std::runtime_error("Expected OFFSET: bytes on each line.");std::istringstream row(line.substr(c+1));std::string t;while(row>>t){if(t.size()!=2||!std::all_of(t.begin(),t.end(),[](unsigned char x){return std::isxdigit(x);}))throw std::runtime_error("Invalid hex byte: "+t);b.push_back(uint8_t(std::stoul(t,nullptr,16)));}}if(b.empty())throw std::runtime_error("No bytes to save.");writeFile(p,b);statusText(L"Saved SCM: "+p);}catch(const std::exception&e){showError(win,e);}}
 int imgSel(){int n=(int)SendMessageW(imglist,LB_GETCURSEL,0,0);if(n<0)return-1;int k=-1;for(size_t i=0;i<img.entries.size();i++)if(!img.entries[i].deleted&&++k==n)return int(i);return-1;}
 void refreshI(){SendMessageW(imglist,LB_RESETCONTENT,0,0);for(auto&e:img.entries)if(!e.deleted){auto s=widen(e.name+" | "+std::to_string(e.data.size())+" bytes");SendMessageW(imglist,LB_ADDSTRING,0,(LPARAM)s.c_str());}}
 void openI(){auto p=chooseFile(win,L"IMG archive\0*.img;*.dir\0All files\0*.*\0\0",false);if(p.empty())return;try{img.load(p);refreshI();statusText(L"IMG loaded: "+p);}catch(const std::exception&e){showError(win,e);}}
 void saveI(){if(img.entries.empty())return;auto p=chooseFile(win,L"IMG archive\0*.img\0\0",true);if(p.empty())return;try{img.save(p);refreshI();statusText(L"IMG rebuilt: "+p);}catch(const std::exception&e){showError(win,e);}}
 void importI(){if(img.entries.empty())return;wchar_t files[32768]{};OPENFILENAMEW o{};o.lStructSize=sizeof(o);o.hwndOwner=win;o.lpstrFilter=L"All files\0*.*\0\0";o.lpstrFile=files;o.nMaxFile=32768;o.Flags=OFN_EXPLORER|OFN_ALLOWMULTISELECT|OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST;if(!GetOpenFileNameW(&o))return;try{wchar_t*cur=files;std::wstring dir=cur;fs::path dirPath(dir);cur+=dir.size()+1;if(!*cur){fs::path p(dirPath);std::string n=narrow(p.filename().wstring());for(auto&e:img.entries)if(!e.deleted&&e.name==n)throw std::runtime_error("Duplicate IMG entry: "+n);img.entries.push_back({n,readFile(p),false});}else while(*cur){fs::path p=dirPath/fs::path(cur);std::string n=narrow(p.filename().wstring());if(n.size()>23)throw std::runtime_error("IMG entry name exceeds 23 characters.");for(auto&e:img.entries)if(!e.deleted&&e.name==n)throw std::runtime_error("Duplicate IMG entry: "+n);img.entries.push_back({n,readFile(p),false});cur+=wcslen(cur)+1;}refreshI();}catch(const std::exception&e){showError(win,e);}}
 void replaceI(){int n=imgSel();if(n<0)return;auto p=chooseFile(win,L"Replacement file\0*.*\0\0",false);if(p.empty())return;try{img.entries[n].data=readFile(p);refreshI();}catch(const std::exception&e){showError(win,e);}}
 void renameI(){int n=imgSel();if(n<0)return;auto p=chooseFile(win,L"Enter the new entry name in the File name field\\0*.*\\0\\0",true);if(p.empty())return;std::string name=narrow(fs::path(p).filename().wstring());if(name.empty()||name.size()>23){MessageBoxW(win,L"IMG entry names must be 1-23 characters.",L"GXT Editor",MB_ICONWARNING);return;}for(size_t i=0;i<img.entries.size();i++)if(int(i)!=n&&!img.entries[i].deleted&&img.entries[i].name==name){MessageBoxW(win,L"Duplicate IMG entry name.",L"GXT Editor",MB_ICONWARNING);return;}img.entries[n].name=name;refreshI();}
 void deleteI(){int n=imgSel();if(n<0)return;if(MessageBoxW(win,L"Remove this entry when rebuilding?",L"Confirm",MB_YESNO|MB_ICONQUESTION)==IDYES){img.entries[n].deleted=true;refreshI();}}
 void extractI(){int n=imgSel();if(n<0)return;auto p=chooseFile(win,L"Save extracted entry\0*.*\0\0",true);if(p.empty())return;try{writeFile(p,img.entries[n].data);statusText(L"Extracted: "+widen(img.entries[n].name));}catch(const std::exception&e){showError(win,e);}}
 void extractAll(){if(img.entries.empty())return;auto p=chooseFolder(win);if(p.empty())return;try{for(auto&e:img.entries)if(!e.deleted)writeFile(fs::path(p)/widen(e.name),e.data);statusText(L"Extracted all entries.");}catch(const std::exception&e){showError(win,e);}}
 void layout(){RECT r;GetClientRect(win,&r);MoveWindow(tab,8,8,r.right-16,r.bottom-42,TRUE);MoveWindow(status,8,r.bottom-28,r.right-16,22,TRUE);int w=r.right-40,h=r.bottom-100;MoveWindow(tables,18,88,170,h,TRUE);MoveWindow(entries,196,88,330,h,TRUE);MoveWindow(key,550,92,w-570,26,TRUE);MoveWindow(gtext,550,132,w-570,h-55,TRUE);MoveWindow(stext,18,88,w,h,TRUE);MoveWindow(imglist,18,88,w,h,TRUE);}
 static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM wp,LPARAM lp){App*a=(App*)GetWindowLongPtrW(h,GWLP_USERDATA);if(m==WM_NCCREATE){auto*c=(CREATESTRUCTW*)lp;a=(App*)c->lpCreateParams;SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)a);}if(!a)return DefWindowProcW(h,m,wp,lp);switch(m){case WM_SIZE:a->layout();return 0;case WM_NOTIFY:if(((NMHDR*)lp)->idFrom==ID_TAB&&((NMHDR*)lp)->code==TCN_SELCHANGE){int n=TabCtrl_GetCurSel(a->tab);for(int i=0;i<3;i++)a->panel(i,i==n);}return 0;case WM_COMMAND:{int id=LOWORD(wp);switch(id){case ID_G_OPEN:a->openG();break;case ID_G_SAVE:a->saveG();break;case ID_G_ADD:a->addG();break;case ID_G_DEL:a->delG();break;case ID_G_APPLY:a->applyG();break;case ID_G_TABLES:if(HIWORD(wp)==LBN_SELCHANGE)a->selectTable();break;case ID_G_ENTRIES:if(HIWORD(wp)==LBN_SELCHANGE)a->selectEntry();break;case ID_S_OPEN:a->openS();break;case ID_S_SAVE:a->saveS();break;case ID_I_OPEN:a->openI();break;case ID_I_SAVE:a->saveI();break;case ID_I_IMPORT:a->importI();break;case ID_I_REPLACE:a->replaceI();break;case ID_I_RENAME:a->renameI();break;case ID_I_DELETE:a->deleteI();break;case ID_I_EXTRACT:a->extractI();break;case ID_I_ALL:a->extractAll();break;}return 0;}case WM_DESTROY:PostQuitMessage(0);return 0;}return DefWindowProcW(h,m,wp,lp);}
public:
 int run(HINSTANCE inst,int show){INITCOMMONCONTROLSEX ic{sizeof(ic),ICC_TAB_CLASSES};InitCommonControlsEx(&ic);WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=inst;wc.lpszClassName=L"GxtEditorNativeWindow";wc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);RegisterClassW(&wc);win=CreateWindowExW(0,wc.lpszClassName,L"GXT Editor | Vice City Modding Tools",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,1120,760,nullptr,nullptr,inst,this);if(!win)return 1;font=(HFONT)GetStockObject(DEFAULT_GUI_FONT);
  tab=CreateWindowExW(0,WC_TABCONTROLW,L"",WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS,8,8,1088,680,win,(HMENU)(INT_PTR)ID_TAB,inst,nullptr);TCITEMW ti{};ti.mask=TCIF_TEXT;const wchar_t*titles[]={L"GXT Text",L"SCM Hex",L"IMG Archive"};for(int i=0;i<3;i++){ti.pszText=const_cast<LPWSTR>(titles[i]);TabCtrl_InsertItem(tab,i,&ti);}
  button(L"Open GXT",18,ID_G_OPEN);button(L"Save As",128,ID_G_SAVE);button(L"Add Entry",238,ID_G_ADD);button(L"Delete",348,ID_G_DEL);tables=make(L"LISTBOX",L"",WS_BORDER|WS_VSCROLL|LBS_NOTIFY,18,88,170,550,ID_G_TABLES);entries=make(L"LISTBOX",L"",WS_BORDER|WS_VSCROLL|LBS_NOTIFY,196,88,330,550,ID_G_ENTRIES);key=make(L"EDIT",L"",WS_BORDER|ES_AUTOHSCROLL,550,92,520,26,ID_G_KEY);gtext=make(L"EDIT",L"",WS_BORDER|WS_VSCROLL|ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN,550,132,520,500,ID_G_TEXT);button(L"Apply",960,ID_G_APPLY);
  button(L"Open SCM",18,ID_S_OPEN);button(L"Save As",128,ID_S_SAVE);make(L"STATIC",L"Raw binary hex editor; no opcode disassembly.",SS_LEFT,250,50,600,26,0);stext=make(L"EDIT",L"",WS_BORDER|WS_VSCROLL|ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN|ES_NOHIDESEL,18,88,1050,550,ID_S_TEXT);
  button(L"Open IMG",18,ID_I_OPEN);button(L"Rebuild As",128,ID_I_SAVE);button(L"Import",238,ID_I_IMPORT);button(L"Replace",348,ID_I_REPLACE);button(L"Rename",458,ID_I_RENAME);button(L"Delete",568,ID_I_DELETE);button(L"Extract",678,ID_I_EXTRACT);button(L"Extract All",788,ID_I_ALL);imglist=make(L"LISTBOX",L"",WS_BORDER|WS_VSCROLL|LBS_NOTIFY,18,88,1050,550,ID_I_LIST);
  status=CreateWindowExW(0,L"STATIC",L"Ready",WS_CHILD|WS_VISIBLE|SS_LEFT,8,0,1000,22,win,nullptr,inst,nullptr);SendMessageW(status,WM_SETFONT,(WPARAM)font,TRUE);for(HWND h=GetWindow(win,GW_CHILD);h;h=GetWindow(h,GW_HWNDNEXT))if(h!=tab)SendMessageW(h,WM_SETFONT,(WPARAM)font,TRUE);panel(0,true);panel(1,false);panel(2,false);ShowWindow(win,show);UpdateWindow(win);MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}return (int)msg.wParam;
 }
};
int WINAPI wWinMain(HINSTANCE h,HINSTANCE, PWSTR,int n){App a;return a.run(h,n);}
