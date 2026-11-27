// SPDX-License-Identifier: GPL-3.0-only
// No UI automation, input injection or desktop input reads: F8 is a test value.
static bool fake_trace_key=false;
#define CHIMERA_UI_TRACE_TEST_KEY_DOWN() fake_trace_key
#include "ui_trace.hpp"
#include <atomic>
#include <cstdio>
#include <iterator>
#include <stdexcept>
#include <thread>

using namespace Chimera::TextCalibration;
namespace {
unsigned assertions=0;
void require(bool ok,const char *message) {++assertions;if(!ok)throw std::runtime_error(message);}
std::string read(const std::filesystem::path &p) {std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
std::size_t lines(const std::string &s) {std::size_t n=0;for(char c:s)if(c=='\n')++n;return n;}
void quoting() {
 require(UITrace::quote(std::string{})=="\"\"","empty narrow quote");
 require(UITrace::quote(std::wstring{})=="\"\"","empty wide quote");
 require(UITrace::quote(std::string("\"\\\n\r\t"))=="\"\\\"\\\\\\n\\r\\t\"","ASCII escapes");
 require(UITrace::quote(std::string("\xc3\xa9",2))=="\"\\u00e9\"","UTF8 accent preserved");
 require(UITrace::quote(std::string("\xf0\x9f\x98\x80",4))=="\"\\ud83d\\ude00\"","UTF8 supplementary scalar");
 require(UITrace::quote(std::string("\xed\xa0\x80",3))=="\"\\ufffd\\ufffd\\ufffd\"","UTF8 encoded surrogate rejected");
 require(UITrace::quote(std::string("\xc0\x80",2))=="\"\\ufffd\\ufffd\"","overlong UTF8 rejected");
 require(UITrace::quote(std::string("\xe2\x82",2))=="\"\\ufffd\\ufffd\"","truncated UTF8 safe");
 std::wstring units;units.push_back(static_cast<wchar_t>(0xd800));units.push_back(L'x');units.push_back(static_cast<wchar_t>(0xdc00));
 require(UITrace::quote(units)=="\"\\ud800x\\udc00\"","lone UTF16 units explicitly escaped");
 require(UITrace::quote(std::wstring(L"\u65e5\ud55c\u4e2d"))=="\"\\u65e5\\ud55c\\u4e2d\"","CJK escaped");
 std::wstring controls;for(int i=0;i<32;++i)controls.push_back(static_cast<wchar_t>(i));
 auto escaped=UITrace::quote(controls);
 bool raw=false;for(unsigned char c:escaped)if(c<32)raw=true;
 require(!raw,"no raw JSON control bytes");
 require(escaped.find("\\u0000")!=std::string::npos,"NUL preserved");
 require(UITrace::rect_json({1,2.25,-3,4})=="[1,2.25,-3,4]","rect uses invariant JSON numbers");
 auto invalid=std::numeric_limits<double>::infinity();
 require(UITrace::rect_json({invalid,-invalid,std::numeric_limits<double>::quiet_NaN(),0})=="[null,null,null,0]","nonfinite rect never emits invalid JSON numbers");
}
}
int main(int argc,char **argv) {
 try {
  require(argc==3,"usage: mode fresh-workspace-output-directory");
  std::string mode=argv[1];std::filesystem::path root=std::filesystem::absolute(argv[2]);
  const auto workspace=std::filesystem::path(L"C:\\HaloCE-Dev");
  const auto relative=root.lexically_relative(workspace);
  require(!relative.empty() && !relative.is_absolute() && relative.native().find(L"..")!=0,"test output restricted to workspace");
  require(!std::filesystem::exists(root),"fresh output directory required");
  std::filesystem::create_directory(root);
  auto path=root/(mode=="bad_path"?L"missing/trace.jsonl":L"trace.jsonl");
  require(SetEnvironmentVariableW(L"CHIMERA_UI_TRACE",mode=="disabled"?nullptr:path.c_str())!=0,"process-only env configured");
  quoting();
  if(mode=="disabled") {
   require(!UITrace::enabled(),"default disabled");
   require(!UITrace::want("role",L"text"),"disabled dedup inert");
   UITrace::record("{\"event\":\"disabled\"}");fake_trace_key=true;UITrace::frame();UITrace::flush();
   require(!std::filesystem::exists(path),"disabled path no file IO");
   require(UITrace::Detail::state().buffer.empty(),"disabled path no trace buffer allocation");
  } else if(mode=="bad_path") {
   require(UITrace::enabled(),"configured even when parent directory absent");
   require(UITrace::want("role",L"text"),"bad path buffers record");UITrace::record("{\"event\":\"retry\"}");
   UITrace::flush();
   require(!std::filesystem::exists(path.parent_path()),"flush does not create caller directories");
   require(UITrace::Detail::state().used>0&&UITrace::Detail::state().write_failures==1,"failed flush retains buffer and records failure");
   std::filesystem::create_directory(path.parent_path());UITrace::flush();
   require(read(path).find("\"prior_write_failures\":1")!=std::string::npos,"retry reports prior write failure");
   require(UITrace::Detail::state().used==0,"successful retry clears buffer");
  } else {
   require(mode=="enabled","known mode");require(UITrace::enabled(),"opt-in enabled");
   require(UITrace::Detail::state().buffer.size()==4*1024*1024,"buffer bound exactly4MiB");
   require(UITrace::want("role",L"ON"),"first role text accepted");
   require(!UITrace::want("role",L"ON"),"duplicate role text rejected");
   require(UITrace::want("role",L"OFF"),"changed content recorded");
   require(UITrace::want("other",L"ON"),"independent role recorded");
   UITrace::record("{\"text\":"+UITrace::quote(std::wstring(L"\u00e9\u65e5"))+"}");
   UITrace::record("{\"text\":"+UITrace::quote(std::wstring(1,static_cast<wchar_t>(0xd800)))+"}");
   UITrace::record("{\"bounds\":"+UITrace::rect_json({0,1,2,3})+"}");
   require(!std::filesystem::exists(path),"want/record perform no disk IO");
   fake_trace_key=false;UITrace::frame();require(!std::filesystem::exists(path),"no F8 edge no flush");
   fake_trace_key=true;UITrace::frame();require(lines(read(path))==3,"F8 rising edge flushes");
   require(UITrace::want("role",L"ON"),"new batch can recapture same role");
   UITrace::record("{\"event\":\"held\"}");UITrace::frame();require(lines(read(path))==3,"held F8 does not repeatedly flush");
   fake_trace_key=false;UITrace::frame();fake_trace_key=true;UITrace::frame();require(lines(read(path))==4,"second F8 edge flushes");
   const auto before=std::filesystem::file_size(path);UITrace::flush();require(std::filesystem::file_size(path)==before,"empty flush no file growth");
   require(!UITrace::want("",L"x"),"empty role rejected");
   require(!UITrace::want(std::string(4097,'r'),L"x"),"role bound enforced");
   require(!UITrace::want("r",std::wstring(4097,L'x')),"text bound enforced");
   UITrace::record("{\"bad\":\"raw\nnewline\"}");
   UITrace::record("{\"event\":\"trailing-newline\"}\r\n");UITrace::flush();
   auto current=read(path);require(current.find("raw") ==std::string::npos,"raw controls rejected");
   require(current.find("\"invalid_line_attempts\":1")!=std::string::npos,"invalid JSONL attempts explicit");
   require(current.find("\"invalid_key_attempts\":3")!=std::string::npos,"invalid key attempts explicit");
   for(unsigned i=0;i<4096;++i)require(UITrace::want("cap-"+std::to_string(i),L"x"),"dedup accepts bounded unique entries");
   require(!UITrace::want("cap-extra",L"x"),"dedup entry4097 rejected");
   require(UITrace::Detail::state().seen.size()==4096,"dedup never exceeds4096");
   UITrace::record("{\"event\":\"dedup-cap\"}");UITrace::flush();
   require(read(path).find("\"dedup_limit_attempts\":1")!=std::string::npos,"dedup overflow explicit");
   unsigned accepted=0;const std::wstring big(4096,L'a');
   for(unsigned i=0;i<800;++i)if(UITrace::want("bytes-"+std::to_string(i),big))++accepted;
   require(accepted>0&&accepted<800,"dedup bytes bound independent of count");
   require(UITrace::Detail::state().dedup_bytes<=4*1024*1024,"dedup payload bytes bounded4MiB");
   UITrace::flush();
   const auto bytes_before=std::filesystem::file_size(path);
   const std::string large="{\"data\":\""+std::string(1024*1024,'x')+"\"}";
   for(unsigned i=0;i<5;++i)UITrace::record(large);
   UITrace::record(std::string(4*1024*1024,'x'));
   require(UITrace::Detail::state().used<=4*1024*1024,"record buffer never exceeds4MiB");
   require(UITrace::Detail::state().buffer_limit_attempts==3,"buffer limit reports dropped attempts");
   require(std::filesystem::file_size(path)==bytes_before,"full buffer never causes draw-time automatic flush");
   UITrace::flush();require(read(path).find("\"buffer_limit_attempts\":3")!=std::string::npos,"flush records buffer drops");
   std::atomic<unsigned> unique{0};std::vector<std::thread> workers;
   for(unsigned i=0;i<8;++i)workers.emplace_back([&]{for(unsigned n=0;n<100;++n)if(UITrace::want("thread-"+std::to_string(n),L"value")){++unique;UITrace::record("{\"thread_case\":"+std::to_string(n)+"}");}});
   for(auto &thread:workers)thread.join();
   require(unique==100,"concurrent dedup has exactly100 unique pairs");
   require(UITrace::Detail::state().seen.size()==100,"concurrent dedup no duplicate insertions");UITrace::flush();
   require(SetEnvironmentVariableW(L"CHIMERA_UI_TRACE",(root/L"changed.jsonl").c_str())!=0,"change process env after init");
   UITrace::record("{\"event\":\"original-path\"}");UITrace::flush();
   require(!std::filesystem::exists(root/L"changed.jsonl"),"environment path captured once");
  }
  std::printf("PASS UITrace %s: %u assertions; buffered opt-in, UTF16 JSON, dedup/budgets and explicit flush\n",mode.c_str(),assertions);return 0;
 } catch(const std::exception &e) {std::fprintf(stderr,"FAIL UITrace: %s\n",e.what());return 1;}
}
