#pragma once
#include "json.h"
#include <optional>

namespace tactical {
using epsilon::quote;
struct Config {
    std::string ship = "TACTICAL STATION";
    std::array<std::string,6> labels{"HOMING","NUKE","MINE","EMP","HVLI","PHOTON TORPEDO"};
    std::array<std::string,6> ids{"homing","nuke","mine","emp","hvli","photon_torpedo"};
    std::array<int,6> ammo{12,4,8,6,24,6};
    bool reduced = false;
    static Config parse(std::string_view text) {
        auto j = epsilon::JsonReader(text).parse(); j.at("version").integer(1,1); Config c;
        c.ship = j.at("shipName").text();
        auto valid = [](const std::string& s, size_t max) { return !s.empty() && s.size() <= max && std::none_of(s.begin(),s.end(),[](unsigned char b){return b < 32;}); };
        if (!valid(c.ship,60)) throw std::runtime_error("shipName must be 1..60 bytes without control characters");
        auto list = std::get_if<epsilon::Json::Array>(&j.at("weapons").value);
        if (!list || list->size()!=6) throw std::runtime_error("Exactly six weapons required");
        for (int i=0;i<6;++i) {
            c.labels[i]=(*list)[i].at("label").text(); c.ids[i]=(*list)[i].at("id").text();
            c.ammo[i]=(*list)[i].at("demoAmmo").integer(0,999);
            if (!valid(c.labels[i],24) || !valid(c.ids[i],48)) throw std::runtime_error("Invalid weapon label or ID");
            for(int k=0;k<i;++k) if(c.ids[k]==c.ids[i]) throw std::runtime_error("Weapon IDs must be unique");
        }
        auto b=std::get_if<bool>(&j.at("reducedMotion").value); if(!b) throw std::runtime_error("reducedMotion must be boolean"); c.reduced=*b;
        return c;
    }
};
enum class Phase {Empty,Loading,Ready,Unloading};
struct Bay { Phase phase=Phase::Empty; int weapon=-1; double start=0, due=0; bool guard=false; };
struct Command {std::string action; int bay=-1, weapon=-1; bool enabled=false;};
struct Outcome {bool changed=false; std::optional<Command> command; std::string message;};
struct Model {
    Config config; std::array<int,6> ammo; std::array<Bay,4> bays{};
    int selected=0, target=0; bool shields=false, external=false;
    explicit Model(Config c):config(std::move(c)),ammo(config.ammo){}
    bool tick(double t) {
        bool changed=false;
        for(auto& b:bays) {
            if(!external && b.due && t>=b.due) {
                if(b.phase==Phase::Loading) b.phase=Phase::Ready;
                else {++ammo[b.weapon]; b.phase=Phase::Empty; b.weapon=-1;}
                b.due=0;changed=true;
            }
        }
        return changed;
    }
    Outcome activate(int id,double t) {
        tick(t);
        if(id<0 || id>=20) return {};
        if(id<6) {if(selected==id) return {}; selected=id; return {true,{},"Weapon selected"};}
        if(id==6) {shields=!shields; return {true,Command{"set_shields",-1,-1,shields},external?"Shield request queued":"Demo shields toggled"};}
        if(id==7) {++target; return {true,Command{"select_next_target"},external?"Next-target request queued":"Demo target selected"};}
        int bay=(id-8)/3,action=(id-8)%3; auto& b=bays[bay];
        if(action==0) {
            if(!external && (b.phase!=Phase::Empty || !ammo[selected]))return {false,{},"Bay occupied or no ammunition"};
            if(!external){--ammo[selected];b.weapon=selected;b.phase=Phase::Loading;b.start=t;b.due=t+1200;}
            return {true,Command{"load",bay,selected},external?"Load request queued; state unverified":"Loading bay"};
        }
        if(action==1) {
            if(!external && b.phase!=Phase::Ready)return {false,{},"Only a ready bay can unload"};
            if(!external){b.phase=Phase::Unloading;b.start=t;b.due=t+700;}
            return {true,Command{"unload",bay},external?"Unload request queued; state unverified":"Unloading bay"};
        }
        if(!external && b.phase!=Phase::Ready)return {false,{},"Load the bay before firing"};
        if(!b.guard)return {false,{},"Guard closed"};
        int w=b.weapon;
        if(!external){b.phase=Phase::Empty;b.weapon=-1;b.due=0;}
        return {true,Command{"fire",bay,w},external?"Fire request queued; result unverified":"Demo weapon fired"};
    }
    bool active(double t)const {for(auto& b:bays)if(!external&&b.due&&t<b.due)return true;return false;}
    std::string payload(const Command& c,uint64_t sequence,const std::string& session)const {
        return "{\"version\":1,\"station\":\"tactical\",\"session\":"+quote(session)+",\"shipName\":"+quote(config.ship)+",\"sequence\":"+std::to_string(sequence)+",\"action\":"+quote(c.action)+",\"bay\":"+(c.bay<0?"null":std::to_string(c.bay))+",\"weapon\":"+(c.weapon<0?"null":quote(config.ids[c.weapon]))+",\"enabled\":"+(c.enabled?"true":"false")+"}";
    }
};
// Explicit smoothstep interpolation; retarget starts at the visible position.
struct Motion {
    double from=0,to=0,since=0,duration=140;
    double sample(double t)const {double x=std::clamp((t-since)/duration,0.0,1.0);return from+(to-from)*x*x*(3-2*x);}
    void set(double value,double t,bool reduced){if(to==value)return;from=reduced?value:sample(t);to=value;since=reduced?t-duration:t;}
    void jump(double value,double t){from=to=value;since=t-duration;}
    bool active(double t)const{return from!=to&&t<since+duration;}
};
// Pointer motion follows the finger exactly. Only release/cancel interpolates.
// An opening gesture cannot emit a fire command or arm before settling.
struct GuardSlide {
    Motion motion;
    bool dragging=false,originalOpen=false;
    double originY=0,originValue=0;
    double sample(double t)const{return motion.sample(t);}
    bool open(double t)const{return !dragging&&motion.to==1&&!motion.active(t);}
    void begin(double y,double t){originalOpen=motion.to>=.5;originY=y;originValue=sample(t);motion.jump(originValue,t);dragging=true;}
    void move(double y,double travel,double t){if(dragging)motion.jump(std::clamp(originValue+(originY-y)/travel,0.0,1.0),t);}
    void finish(bool commit,double t,bool reduced){if(!dragging)return;bool target=commit?sample(t)>=.5:originalOpen;dragging=false;motion.set(target?1:0,t,reduced);}
    void set(bool value,double t,bool reduced){dragging=false;motion.set(value?1:0,t,reduced);}
    bool active(double t)const{return motion.active(t);}
};
}
