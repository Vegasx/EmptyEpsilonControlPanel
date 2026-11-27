#pragma once
#include "http.h"
#include <deque>
namespace tactical {
// Discrete commands: FIFO, bounded, once only. A failed/uncertain request
// pauses the session. No automatic replay of potentially executed actions.
class Sender {
    std::wstring url;
    std::function<void()> notify;
    std::mutex mutex; std::condition_variable wake;
    std::deque<std::string> queue;
    bool stopping=false,blocked=false,busy=false;
    std::string status;
    std::thread worker;
    void change(std::string text){ {std::lock_guard lock(mutex);status=std::move(text);} if(notify)notify(); }
    void run(){
        try {
            epsilon::Endpoint e(url);
            epsilon::InternetHandle session(WinHttpOpen(L"Epsilon-Tactical/1.0",WINHTTP_ACCESS_TYPE_NO_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0));
            if(!WinHttpSetTimeouts(session.value,1000,1000,1000,1000))throw std::runtime_error("Timeout setup failed");
            epsilon::InternetHandle connection(WinHttpConnect(session.value,e.host.c_str(),e.port,0));
            for(;;){
                std::string json;
                {std::unique_lock lock(mutex);wake.wait(lock,[&]{return stopping||(!blocked&&!queue.empty());});if(stopping)return;json=std::move(queue.front());queue.pop_front();busy=true;}
                bool ok=false;std::string error;
                try {
                    epsilon::InternetHandle r(WinHttpOpenRequest(connection.value,L"POST",e.path.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,e.secure?WINHTTP_FLAG_SECURE:0));
                    DWORD redirect=WINHTTP_OPTION_REDIRECT_POLICY_NEVER; if(!WinHttpSetOption(r.value,WINHTTP_OPTION_REDIRECT_POLICY,&redirect,sizeof(redirect)))throw std::runtime_error("Redirect policy failed");
                    DWORD logon=WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH; WinHttpSetOption(r.value,WINHTTP_OPTION_AUTOLOGON_POLICY,&logon,sizeof(logon));
                    if(!WinHttpSendRequest(r.value,L"Content-Type: application/json\r\n",DWORD(-1),json.data(),static_cast<DWORD>(json.size()),static_cast<DWORD>(json.size()),0)||!WinHttpReceiveResponse(r.value,nullptr))throw std::runtime_error("Network error "+std::to_string(GetLastError()));
                    DWORD code=0,size=sizeof(code);if(!WinHttpQueryHeaders(r.value,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&code,&size,nullptr))throw std::runtime_error("Missing HTTP status");
                    if(code<200||code>=300)throw std::runtime_error("HTTP "+std::to_string(code));
                    ok=true;
                }catch(const std::exception& e2){error=e2.what();}
                {std::lock_guard lock(mutex);busy=false;if(!ok)blocked=true;}
                if(ok){++sent;change("ADAPTER ACK / TELEMETRY UNVERIFIED");}else{++failed;change("PAUSED / DELIVERY UNCERTAIN: "+error);}
            }
        }catch(const std::exception& e){ {std::lock_guard lock(mutex);blocked=true;busy=false;}change("PAUSED / "+std::string(e.what()));}
    }
public:
    std::atomic<uint64_t> sent{0},failed{0};
    Sender(std::wstring endpoint,std::function<void()> callback={}):url(std::move(endpoint)),notify(std::move(callback)),status(url.empty()?"LOCAL DEMO / NO GAME CONNECTION":"ADAPTER / TELEMETRY UNVERIFIED") {
        if(!url.empty()){epsilon::Endpoint validate(url);worker=std::thread([this]{run();});}
    }
    ~Sender(){stop();}
    void stop(){ {std::lock_guard lock(mutex);stopping=true;}wake.notify_all();if(worker.joinable())worker.join();}
    bool submit(std::string json){if(url.empty())return true;{std::lock_guard lock(mutex);if(stopping||blocked||queue.size()>=32)return false;queue.push_back(std::move(json));}wake.notify_one();return true;}
    std::string getStatus(){std::lock_guard lock(mutex);return status;}
    size_t pending(){std::lock_guard lock(mutex);return queue.size()+(busy?1:0);}
};
}
