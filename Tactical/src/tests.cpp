#include "model.h"
#include <iostream>
int main(){
    try{
        int checks=0;auto need=[&](bool b,const char* s){if(!b)throw std::runtime_error(s);++checks;};
        using namespace tactical;Model m(Config{});
        need(!m.activate(10,10).command,"Empty bay fired");
        auto load=m.activate(8,20);need(load.command&&load.command->action=="load","Load command missing");need(m.ammo[0]==11,"Ammo reservation");need(!m.activate(8,30).command,"Duplicate load");need(!m.activate(9,30).command,"Unloaded loading bay");
        need(!m.tick(1219),"Early load completion");need(m.tick(1220)&&m.bays[0].phase==Phase::Ready,"Load completion");
        need(!m.activate(10,1230).command&&!m.bays[0].guard,"Closed guard tap opened or fired");
        need(!m.activate(10,5230).command&&m.bays[0].phase==Phase::Ready,"Repeated closed tap fired");
        m.bays[0].guard=true;auto fire=m.activate(10,5240);need(fire.command&&fire.command->action=="fire"&&m.bays[0].phase==Phase::Empty,"Fire did not empty bay");need(m.bays[0].guard,"Firing closed physical guard");need(!m.activate(10,5250).command,"Duplicate fire");
        for(int bay=0;bay<4;++bay){int id=8+bay*3;need(m.activate(id,6000).command.has_value(),"Bay load");}m.tick(7200);for(int bay=0;bay<4;++bay){int id=9+bay*3;need(m.activate(id,7210).command.has_value(),"Bay unload");need(!m.activate(id,7220).command,"Duplicate unload");}m.tick(7910);need(m.ammo[0]==11,"Unload did not refund ammo");
        m.ammo[0]=0;need(!m.activate(8,8000).command,"Loaded without ammo");m.activate(5,8000);need(m.activate(17,8010).command->weapon==5,"Photon selection");m.tick(9210);m.bays[3].guard=true;m.activate(1,9230);need(m.bays[3].guard,"Selection moved physical guard");
        need(!m.activate(20,9260).changed&&!m.activate(21,9260).command,"Removed controls still active");
        auto shields=m.activate(6,9300);need(shields.command&&shields.command->enabled,"Shield command");m.activate(7,9310);need(m.target==1,"Target cycle");
        std::string payload=m.payload(Command{"load",3,5},42,"test");auto j=epsilon::JsonReader(payload).parse();need(j.at("weapon").text()=="photon_torpedo"&&j.at("bay").integer(0,3)==3,"Serialized mapping");
        Model external(Config{});external.external=true;need(external.activate(8,10).command.has_value()&&external.bays[0].phase==Phase::Empty,"External mode simulated telemetry");need(!external.activate(10,20).command,"External guard skipped");external.bays[0].guard=true;need(external.activate(10,30).command.has_value(),"External fire absent");
        Motion motion;motion.set(1,1000,false);double visible=motion.sample(1050);motion.set(0,1050,false);need(std::abs(motion.sample(1050)-visible)<1e-9,"Motion discontinuity");double since=motion.since;motion.set(0,1060,false);need(motion.since==since,"No-op motion restarted");need(motion.sample(1190)==0&&!motion.active(1190),"Motion did not settle");motion.set(1,1200,true);need(motion.sample(1200)==1,"Reduced motion");
        GuardSlide g;
        g.begin(300,1000);g.move(265,100,1010);need(std::abs(g.sample(1010)-.35)<1e-9&&!g.open(1010),"Direct drag tracking");g.finish(true,1020,false);need(g.sample(1020)==.35,"Release jumped");need(g.sample(1090)>0&&g.sample(1090)<.35,"Close interpolation");need(g.sample(1160)==0&&!g.active(1160),"Short drag did not close");
        g.begin(300,1200);g.move(210,100,1210);g.finish(true,1220,false);need(!g.open(1220)&&g.sample(1220)==.9,"Open armed before settle");need(g.open(1360)&&g.sample(1360)==1,"Open settle");need(g.open(10000),"Raised guard expired");
        g.begin(200,1400);g.move(270,100,1410);need(!g.open(1410)&&std::abs(g.sample(1410)-.3)<1e-9,"Closing drag did not disarm");g.finish(false,1420,false);need(g.open(1560),"Cancellation did not restore open target");
        g.begin(200,1600);g.move(900,100,1610);need(g.sample(1610)==0,"Lower clamp");g.move(-900,100,1620);need(g.sample(1620)==1,"Upper clamp");g.finish(true,1630,true);need(g.open(1630),"Reduced release");
        g.set(false,1700,false);visible=g.sample(1750);g.begin(200,1750);need(std::abs(g.sample(1750)-visible)<1e-9,"Grabbing settling guard jumped");g.move(180,100,1760);need(std::abs(g.sample(1760)-std::min(1.0,visible+.2))<1e-9,"Interrupted drag offset");g.finish(false,1770,true);need(!g.open(1770),"Interrupted cancel lost target");
        for(int i=0;i<1000;++i){Model n(Config{});n.activate(i%6,1);int id=8+(i%4)*3;n.activate(id,10);n.activate(id,15);n.tick(1210);need(!n.activate(id+2,1220).command,"Closed guard sequence fired");n.bays[i%4].guard=true;auto c=n.activate(id+2,1230);need(c.command&&n.bays[i%4].phase==Phase::Empty,"Repeated sequence");}
        bool invalid=false;try{epsilon::JsonReader("{\"x\":1,\"x\":2}").parse();}catch(...){invalid=true;}need(invalid,"Duplicate JSON keys accepted");
        std::cout<<"{\"passed\":true,\"checks\":"<<checks<<"}\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
