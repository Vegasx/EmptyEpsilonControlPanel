#ifndef UNICODE
#define UNICODE
#endif
#define NOMINMAX
#include <filesystem>
#include "transport.h"
#include "model.h"
#include <fstream>
int wmain(int argc,wchar_t** argv){if(argc!=4)return 2;try{
    tactical::Sender s(argv[1]);tactical::Model m(tactical::Config{});std::string mode=epsilon::narrow(argv[2]);int accepted=0,rejected=0;
    for(int i=0;i<40;++i){if(s.submit(m.payload({"fire",i%4,-1},i+1,"loopback-test")))++accepted;else ++rejected;}
    auto end=std::chrono::steady_clock::now()+std::chrono::seconds(12);while(std::chrono::steady_clock::now()<end){if(mode=="fail"?s.failed.load()>0:s.sent.load()==uint64_t(accepted))break;std::this_thread::sleep_for(std::chrono::milliseconds(10));}
    bool ok=mode=="fail"?s.failed==1&&s.sent==0&&s.pending()>0&&!s.submit("{}"):s.failed==0&&s.sent==uint64_t(accepted);
    std::ofstream f{std::filesystem::path(argv[3])};f<<"{\"passed\":"<<(ok?"true":"false")<<",\"accepted\":"<<accepted<<",\"rejected\":"<<rejected<<",\"sent\":"<<s.sent<<",\"failed\":"<<s.failed<<",\"pending\":"<<s.pending()<<"}";return ok?0:1;
}catch(...){return 1;}}
