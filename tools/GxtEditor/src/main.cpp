#include <FL/Fl.H>
#include <FL/Fl_Double_Window.H>
#include <FL/Fl_Tabs.H>
#include <FL/Fl_Group.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Browser.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Text_Editor.H>
#include <FL/Fl_Text_Buffer.H>
#include <FL/Fl_Native_File_Chooser.H>
#include <FL/Fl_Box.H>
#include <FL/fl_draw.H>
#include <FL/fl_ask.H>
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

static std::string pickFile(const char* title,const char* filter,bool save=false){Fl_Native_File_Chooser c;c.title(title);c.type(save?Fl_Native_File_Chooser::BROWSE_SAVE_FILE:Fl_Native_File_Chooser::BROWSE_FILE);c.filter(filter);c.options(Fl_Native_File_Chooser::SAVEAS_CONFIRM);return c.show()==0&&c.filename()?c.filename():"";}
static std::string pickFolder(){Fl_Native_File_Chooser c;c.title("Choose extraction folder");c.type(Fl_Native_File_Chooser::BROWSE_DIRECTORY);return c.show()==0&&c.filename()?c.filename():"";}
static void errorBox(const std::exception&e){fl_alert("%s",e.what());}

class App{
 Fl_Double_Window* win=nullptr;Fl_Browser *tables=nullptr,*entries=nullptr,*imgRows=nullptr;Fl_Input *key=nullptr,*status=nullptr;Fl_Text_Buffer *gxtText=nullptr,*scmText=nullptr;Fl_Text_Editor *gxtEdit=nullptr,*scmEdit=nullptr;
 GxtFile gxt;ImgFile img;int tableIndex=-1,entryIndex=-1;
 static void openG(Fl_Widget*,void*p){((App*)p)->openGxt();}static void saveG(Fl_Widget*,void*p){((App*)p)->saveGxt();}static void addG(Fl_Widget*,void*p){((App*)p)->addEntry();}static void delG(Fl_Widget*,void*p){((App*)p)->deleteEntry();}static void tableCB(Fl_Widget*,void*p){((App*)p)->selectTable();}static void entryCB(Fl_Widget*,void*p){((App*)p)->selectEntry();}static void applyG(Fl_Widget*,void*p){((App*)p)->applyEntry();}
 static void openS(Fl_Widget*,void*p){((App*)p)->openScm();}static void saveS(Fl_Widget*,void*p){((App*)p)->saveScm();}
 static void openI(Fl_Widget*,void*p){((App*)p)->openImg();}static void saveI(Fl_Widget*,void*p){((App*)p)->saveImg();}static void importI(Fl_Widget*,void*p){((App*)p)->importImg();}static void replaceI(Fl_Widget*,void*p){((App*)p)->replaceImg();}static void renameI(Fl_Widget*,void*p){((App*)p)->renameImg();}static void deleteI(Fl_Widget*,void*p){((App*)p)->deleteImg();}static void extractI(Fl_Widget*,void*p){((App*)p)->extractImg();}static void extractAllI(Fl_Widget*,void*p){((App*)p)->extractAll();}
 void setStatus(const std::string&s){status->value(s.c_str());}
 Fl_Button* btn(Fl_Group*g,int x,int y,int w,const char*label,Fl_Callback*cb){auto*b=new Fl_Button(x,y,w,30,label);b->callback(cb,this);g->add(b);return b;}
 void refreshEntries(){entries->clear();gxtText->text("");key->value("");entryIndex=-1;if(tableIndex<0||tableIndex>=int(gxt.tables.size()))return;for(auto&e:gxt.tables[tableIndex].entries){std::string s=e.key+" | "+toUtf8(e.text);entries->add(s.c_str());}}
 void openGxt(){auto p=pickFile("Open Vice City GXT","GXT\t*.gxt");if(p.empty())return;try{gxt.load(p);tables->clear();for(auto&t:gxt.tables)tables->add(t.name.c_str());tableIndex=-1;if(!gxt.tables.empty()){tables->value(1);selectTable();}setStatus("Loaded "+p);}catch(const std::exception&e){errorBox(e);}}
 void saveGxt(){if(gxt.tables.empty()){fl_alert("Open a GXT first.");return;}auto p=pickFile("Save GXT As","GXT\t*.gxt",true);if(p.empty())return;try{gxt.save(p);setStatus("Saved "+p);fl_message("GXT saved.");}catch(const std::exception&e){errorBox(e);}}
 void selectTable(){int n=tables->value();if(n<1||n>int(gxt.tables.size()))return;tableIndex=n-1;refreshEntries();}
 void selectEntry(){int n=entries->value();if(n<1||tableIndex<0)return;auto&v=gxt.tables[tableIndex].entries;if(n>int(v.size()))return;entryIndex=n-1;key->value(v[entryIndex].key.c_str());gxtText->text(toUtf8(v[entryIndex].text).c_str());}
 void applyEntry(){if(tableIndex<0||entryIndex<0)return;std::string k=key->value();if(k.empty()||k.size()>8){fl_alert("Key length must be 1–8 characters.");return;}auto&v=gxt.tables[tableIndex].entries;for(size_t i=0;i<v.size();i++)if(int(i)!=entryIndex&&v[i].key==k){fl_alert("Duplicate key.");return;}v[entryIndex].key=k;v[entryIndex].text=fromUtf8(gxtText->text()?gxtText->text():"");refreshEntries();entries->value(entryIndex+1);selectEntry();setStatus("Entry updated.");}
 void addEntry(){if(tableIndex<0)return;const char*k=fl_input("New key (1–8 characters):","NEW_KEY");if(!k||!*k)return;if(std::strlen(k)>8){fl_alert("Key too long.");return;}auto&v=gxt.tables[tableIndex].entries;for(auto&e:v)if(e.key==k){fl_alert("Duplicate key.");return;}v.push_back({k,L""});refreshEntries();entries->value(int(v.size()));selectEntry();}
 void deleteEntry(){if(tableIndex<0||entryIndex<0)return;if(fl_choice("Delete selected GXT entry?","Cancel","Delete",nullptr)!=1)return;auto&v=gxt.tables[tableIndex].entries;v.erase(v.begin()+entryIndex);refreshEntries();}
 void openScm(){auto p=pickFile("Open SCM / CLEO","Scripts\t*.scm;*.cs");if(p.empty())return;try{auto b=readFile(p);std::ostringstream o;for(size_t i=0;i<b.size();i+=16){o<<std::uppercase<<std::hex<<std::setw(8)<<std::setfill('0')<<i<<": ";for(size_t j=i;j<std::min(i+16,b.size());j++)o<<std::setw(2)<<unsigned(b[j])<<' ';o<<'\n';}scmText->text(o.str().c_str());setStatus("Loaded "+p+" ("+std::to_string(b.size())+" bytes)");}catch(const std::exception&e){errorBox(e);}}
 void saveScm(){const char*raw=scmText->text();if(!raw||!*raw){fl_alert("Open an SCM first.");return;}auto p=pickFile("Save SCM As","SCM\t*.scm",true);if(p.empty())return;try{std::vector<uint8_t>b;std::istringstream in(raw);std::string line;while(std::getline(in,line)){auto c=line.find(':');if(c==std::string::npos)throw std::runtime_error("Expected OFFSET: bytes on each line.");std::istringstream row(line.substr(c+1));std::string t;while(row>>t){if(t.size()!=2||!std::all_of(t.begin(),t.end(),[](unsigned char x){return std::isxdigit(x);}))throw std::runtime_error("Invalid hex byte: "+t);b.push_back(uint8_t(std::stoul(t,nullptr,16)));}}if(b.empty())throw std::runtime_error("No bytes to save.");writeFile(p,b);setStatus("Saved "+p);}catch(const std::exception&e){errorBox(e);}}
 void refreshImg(){imgRows->clear();for(auto&e:img.entries)if(!e.deleted){std::string s=e.name+" | "+std::to_string(e.data.size())+" bytes";imgRows->add(s.c_str());}}
 int imgSelection(){int row=imgRows->value();if(row<1)return-1;int n=-1;for(size_t i=0;i<img.entries.size();i++)if(!img.entries[i].deleted&&++n==row-1)return int(i);return-1;}
 void openImg(){auto p=pickFile("Open IMG archive","IMG/DIR\t*.img;*.dir");if(p.empty())return;try{img.load(p);refreshImg();setStatus("Loaded "+p+" ("+std::to_string(img.entries.size())+" entries)");}catch(const std::exception&e){errorBox(e);}}
 void saveImg(){if(img.entries.empty()){fl_alert("Open an IMG first.");return;}auto p=pickFile("Rebuild IMG As","IMG\t*.img",true);if(p.empty())return;try{img.save(p);refreshImg();setStatus("Rebuilt "+p);fl_message("IMG archive rebuilt.");}catch(const std::exception&e){errorBox(e);}}
 void importImg(){if(img.entries.empty())return;Fl_Native_File_Chooser c;c.title("Import files");c.type(Fl_Native_File_Chooser::BROWSE_MULTI_FILE);c.filter("All files\t*");if(c.show()!=0)return;try{for(int i=0;i<c.count();i++){fs::path p=c.filename(i);std::string n=p.filename().string();if(n.empty()||n.size()>23)throw std::runtime_error("IMG entry names must be 1–23 characters: "+n);for(auto&e:img.entries)if(!e.deleted&&e.name==n)throw std::runtime_error("Duplicate IMG entry: "+n);img.entries.push_back({n,readFile(p),false});}refreshImg();}catch(const std::exception&e){errorBox(e);}}
 void replaceImg(){int i=imgSelection();if(i<0)return;auto p=pickFile("Replace IMG entry","All files\t*");if(p.empty())return;try{img.entries[i].data=readFile(p);refreshImg();}catch(const std::exception&e){errorBox(e);}}
 void renameImg(){int i=imgSelection();if(i<0)return;auto& e=img.entries[i];const char*n=fl_input("New name (max 23 characters):",e.name.c_str());if(!n||!*n)return;if(std::strlen(n)>23){fl_alert("Name too long.");return;}for(size_t j=0;j<img.entries.size();j++)if(int(j)!=i&&!img.entries[j].deleted&&img.entries[j].name==n){fl_alert("Duplicate entry name.");return;}e.name=n;refreshImg();}
 void deleteImg(){int i=imgSelection();if(i<0)return;if(fl_choice("Remove entry when rebuilding?","Cancel","Delete",nullptr)!=1)return;img.entries[i].deleted=true;refreshImg();}
 void extractImg(){int i=imgSelection();if(i<0)return;auto p=pickFile("Extract selected entry","All files\t*",true);if(p.empty())return;try{writeFile(p,img.entries[i].data);setStatus("Extracted "+img.entries[i].name);}catch(const std::exception&e){errorBox(e);}}
 void extractAll(){if(img.entries.empty())return;auto p=pickFolder();if(p.empty())return;try{for(auto&e:img.entries)if(!e.deleted)writeFile(fs::path(p)/e.name,e.data);setStatus("Extracted archive to "+p);}catch(const std::exception&e){errorBox(e);}}
public:
 App(){
  win=new Fl_Double_Window(1120,760,"GXT Editor | Vice City Modding Tools");win->color(fl_rgb_color(37,43,53));
  auto*tabs=new Fl_Tabs(10,10,1100,700);
  auto*g=new Fl_Group(10,35,1100,670,"GXT Text");
  btn(g,22,48,100,"Open GXT",openG);btn(g,128,48,100,"Save As",saveG);btn(g,234,48,100,"Add Entry",addG);btn(g,340,48,110,"Delete",delG);
  tables=new Fl_Browser(22,90,175,565);tables->callback(tableCB,this);g->add(tables);
  entries=new Fl_Browser(207,90,430,565);entries->callback(entryCB,this);g->add(entries);
  key=new Fl_Input(650,105,430,28,"Key");g->add(key);gxtText=new Fl_Text_Buffer();gxtEdit=new Fl_Text_Editor(650,155,430,420,"Text");gxtEdit->buffer(gxtText);g->add(gxtEdit);btn(g,950,590,130,"Apply",applyG);g->end();
  auto*s=new Fl_Group(10,35,1100,670,"SCM Hex");btn(s,22,48,110,"Open SCM",openS);btn(s,140,48,110,"Save As",saveS);auto*note=new Fl_Box(265,48,760,30,"Raw binary hex editor. Opcode disassembly and recompilation are not included.");note->align(FL_ALIGN_LEFT|FL_ALIGN_INSIDE);s->add(note);scmText=new Fl_Text_Buffer();scmEdit=new Fl_Text_Editor(22,90,1058,565);scmEdit->buffer(scmText);s->add(scmEdit);s->end();
  auto*i=new Fl_Group(10,35,1100,670,"IMG Archive");btn(i,22,48,100,"Open IMG",openI);btn(i,128,48,110,"Rebuild As",saveI);btn(i,244,48,100,"Import",importI);btn(i,350,48,100,"Replace",replaceI);btn(i,456,48,100,"Rename",renameI);btn(i,562,48,100,"Delete",deleteI);btn(i,668,48,130,"Extract Selected",extractI);btn(i,804,48,100,"Extract All",extractAll);imgRows=new Fl_Browser(22,90,1058,565);i->add(imgRows);i->end();
  tabs->end();status=new Fl_Input(10,718,1100,28,"Status");status->readonly(1);status->value("Ready");win->end();win->resizable(win);win->show();
 }
 int run(){return Fl::run();}
};
int main(int argc,char** argv){(void)argc;(void)argv;App app;return app.run();}
