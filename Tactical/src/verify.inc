void Panel::verify(){
    ShowWindow(hwnd,SW_SHOWNOACTIVATE);InvalidateRect(hwnd,nullptr,FALSE);pump(100);
    int checks=0,pixelCases=0;auto require=[&](bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);++checks;};
    auto original=model;
    auto reset=[&]{model=original;showFocus=false;pressed=draggingGuard=-1;for(int i=0;i<7;++i)motions[i].jump(i==0?1:0,now());for(auto& d:depth)d.jump(0,now());for(auto& g:guards)g=GuardSlide{};};
    float initialWidth=width,initialHeight=height;
    for(auto size:{D2D1::SizeF(1280,720),D2D1::SizeF(1920,1080),D2D1::SizeF(2560,1440)}){width=size.width;height=size.height;geometry();require(std::abs(ox)<.01&&std::abs(oy)<.01,"Widescreen layout has unused side or top margins");}
    width=initialWidth;height=initialHeight;geometry();
    for(int i=0;i<4;++i){guards[i].motion.jump(1,now());auto lid=cover(i,now()),fire=controls[10+i*3];require(std::abs(lid.bottom-fire.top)<.01&&lid.top>=zones[8+i].top,"Raised lid does not meet FIRE hinge edge");auto center=screen(fire);require(!onCover(i,(center.left+center.right)/2,(center.top+center.bottom)/2),"Raised lid blocks FIRE center");guards[i]=GuardSlide{};}
    for(int i=0;i<20;++i){auto r=screen(controls[i]);require(hit((r.left+r.right)/2,(r.top+r.bottom)/2)==i,"Control hit test");}
    require(hit(ox+1070*scale,oy+70*scale)==-1&&hit(ox+1000*scale,oy+815*scale)==-1,"Removed utility controls still hit");
    auto bg=backgroundBuilds,pa=partials;activate(1);pump(220);require(partials>pa,"Selector did not use partial paints");require(backgroundBuilds==bg,"Selector rebuilt backdrop");
    pump(80);auto notifications=clock->notifications.load();pump(100);require(!clock->isActive()&&clock->notifications==notifications,"Idle scheduler did not settle");
    activate(2);pump(35);double visible=motions[2].sample(now());activate(3);require(std::abs(motions[2].from-visible)<.03,"Interrupted selector jumped");pump(200);require(model.selected==3&&!clock->isActive(),"Rapid selector retarget did not settle");
    auto r=screen(controls[2]);begin(r.left+8,r.top+8,true);finish(true,0,0);require(model.selected==3,"Outside release activated");begin(r.left+8,r.top+8,true);SendMessageW(hwnd,WM_CANCELMODE,0,0);require(pressed==-1&&model.selected==3,"Cancel activated control");pump(180);
    // Drive the actual Win32 mouse path. Lifting/releasing cannot fire.
    model.bays[0]={Phase::Ready,0,0,0,false};request();pump(60);
    auto mouseMessage=[&](UINT message,float x,float y){SendMessageW(hwnd,message,message==WM_LBUTTONUP?0:MK_LBUTTON,MAKELPARAM(int(x*dpi/96),int(y*dpi/96)));};
    auto fire=screen(controls[10]);float x=(fire.left+fire.right)/2,y=(fire.top+fire.bottom)/2;
    mouseMessage(WM_LBUTTONDOWN,x,y);mouseMessage(WM_LBUTTONUP,x,y);pump(160);require(!model.bays[0].guard&&model.bays[0].phase==Phase::Ready,"Tap opened guard or fired");
    auto seq=sequence;mouseMessage(WM_LBUTTONDOWN,x,y);mouseMessage(WM_MOUSEMOVE,x,y-guardTravel*scale*.7f);require(std::abs(guards[0].sample(now())-.7)<.03,"Mouse guard not tracking fluidly");mouseMessage(WM_LBUTTONUP,x,y-guardTravel*scale*.7f);require(!model.bays[0].guard&&sequence==seq,"Guard release armed early or submitted command");pump(200);require(model.bays[0].guard&&sequence==seq&&model.bays[0].phase==Phase::Ready,"Opening guard fired");
    auto coverBox=screen(cover(0,now()));require(hit((coverBox.left+coverBox.right)/2,(coverBox.top+coverBox.bottom)/2)==10,"Raised cover is not grabbable");
    notifications=clock->notifications.load();pump(100);require(!clock->isActive()&&clock->notifications==notifications,"Raised guard kept clock running");
    mouseMessage(WM_LBUTTONDOWN,x,y);pump(90);require(depth[10].sample(now())>.9,"Fire did not dent");mouseMessage(WM_LBUTTONUP,x,y);require(sequence==seq+1&&model.bays[0].phase==Phase::Empty&&model.bays[0].guard,"Separate FIRE press failed");pump(180);
    coverBox=screen(cover(0,now()));float cy=(coverBox.top+coverBox.bottom)/2;mouseMessage(WM_LBUTTONDOWN,x,cy);mouseMessage(WM_MOUSEMOVE,x,cy+guardTravel*scale*.8f);mouseMessage(WM_LBUTTONUP,x,cy+guardTravel*scale*.8f);pump(180);require(!model.bays[0].guard&&guards[0].sample(now())==0,"Raised casing did not close");
    // Shared pointer path cancellation and second-pointer exclusion.
    begin(x,y,false,77);move(x,y-guardTravel*scale);begin(x+2,y,false,88);require(pointer==77&&draggingGuard==0,"Second pointer interrupted capture");SendMessageW(hwnd,WM_CANCELMODE,0,0);pump(180);require(pointer==0&&!guards[0].open(now()),"Pointer cancellation opened guard");
    focused=10;model.bays[0]={Phase::Ready,0,0,0,false};SendMessageW(hwnd,WM_KEYDOWN,VK_UP,0);pump(180);require(model.bays[0].guard,"Keyboard lift failed");seq=sequence;SendMessageW(hwnd,WM_KEYDOWN,VK_RETURN,0);SendMessageW(hwnd,WM_KEYDOWN,VK_RETURN,LPARAM(1LL<<30));SendMessageW(hwnd,WM_KEYUP,VK_RETURN,0);require(sequence==seq+1,"Keyboard repeat issued multiple fire commands");SendMessageW(hwnd,WM_KEYDOWN,VK_ESCAPE,0);pump(180);require(!model.bays[0].guard,"Keyboard close failed");
    // Compare transparent lid restoration, pressed faces, and focus at 3 DPIs.
    auto oldDpi=dpi;double t=now();
    for(float testDpi:{96.f,144.f,192.f})for(int scenario=0;scenario<9;++scenario){
        dpi=testDpi;reset();if(scenario==4){guards[0].motion.jump(1,t);guards[3].motion.jump(1,t);advance(t);}clearCaches();auto a=surface();ensureBackdrop(a.rt.Get());a.rt->BeginDraw();region(a.rt.Get(),box(0,0,width,height),t);check(a.rt->EndDraw());last=visual(t);forceFull=false;
        if(scenario==0){model.selected=5;motions[0].jump(0,t);motions[5].jump(1,t);}
        if(scenario==1){model.bays[0]={Phase::Ready,1,0,0,false};guards[0].motion.jump(.37,t);model.ammo[1]=3;}
        if(scenario==2){model.bays[3]={Phase::Loading,5,t-500,t+700,false};guards[3].motion.jump(.72,t);model.ammo[5]=5;}
        if(scenario==3){guards[0].motion.jump(1,t);guards[3].motion.jump(1,t);}
        if(scenario==4){guards[0].motion.jump(0,t);guards[3].motion.jump(0,t);}
        if(scenario==5){model.shields=true;motions[6].jump(1,t);depth[6].jump(1,t);}
        if(scenario==6){depth[7].jump(1,t);depth[8].jump(1,t);depth[17].jump(1,t);}
        if(scenario==7){guards[3].motion.jump(1,t);depth[19].jump(1,t);showFocus=true;focused=19;}
        if(scenario==8){depth[5].jump(1,t);showFocus=true;focused=6;}
        advance(t);auto changed=changes(visual(t));auto builds=backgroundBuilds;a.rt->BeginDraw();for(int z:changed){auto p=physical(zones[z]);region(a.rt.Get(),D2D1::RectF(p.left*96.f/dpi,p.top*96.f/dpi,p.right*96.f/dpi,p.bottom*96.f/dpi),t);}check(a.rt->EndDraw());require(builds==backgroundBuilds,"Partial rebuilt static cache");auto partial=pixels(a.pixels.Get());clearCaches();auto ref=surface();ensureBackdrop(ref.rt.Get());ref.rt->BeginDraw();region(ref.rt.Get(),box(0,0,width,height),t);check(ref.rt->EndDraw());auto full=pixels(ref.pixels.Get());size_t different=0;for(size_t k=0;k<full.size();++k)if(std::abs(int(full[k])-int(partial[k]))>2)++different;require(different==0,("Partial/full mismatch: "+std::to_string(testDpi)+" scenario "+std::to_string(scenario)+" channels "+std::to_string(different)).c_str());++pixelCases;
    }
    // Pressing shields must not alter the rectangular corners or label.
    dpi=oldDpi;reset();clearCaches();auto s=surface();ensureBackdrop(s.rt.Get());s.rt->BeginDraw();region(s.rt.Get(),box(0,0,width,height),t);check(s.rt->EndDraw());auto unpressed=pixels(s.pixels.Get());depth[6].jump(1,t);s.rt->BeginDraw();region(s.rt.Get(),screen(zones[6]),t);check(s.rt->EndDraw());auto depressed=pixels(s.pixels.Get());UINT pw,ph;check(s.pixels->GetSize(&pw,&ph));size_t outside=0,insideFace=0;auto bounds=physical(zones[6]);for(int py=bounds.top;py<bounds.bottom;++py)for(int px=bounds.left;px<bounds.right;++px){float dx=(px*96.f/dpi-ox)/scale-shieldX,dy=(py*96.f/dpi-oy)/scale-shieldY;size_t n=(size_t(py)*pw+px)*4;bool different=false;for(int k=0;k<4;++k)different|=unpressed[n+k]!=depressed[n+k];if(different){if(dx*dx+dy*dy>60*60)++outside;else ++insideFace;}}require(outside==0&&insideFace>0,"Shield press leaked outside round face");
    reset();clearCaches();float oldWidth=width,oldHeight=height;
    width=1040;height=611;geometry();screenshot(options.verify.parent_path()/L"tactical-minimum.png");width=1040;height=1200;geometry();screenshot(options.verify.parent_path()/L"tactical-portrait.png");width=1920;height=1080;geometry();screenshot(options.verify.parent_path()/L"tactical-widescreen.png");width=oldWidth;height=oldHeight;geometry();
    for(int i=0;i<4;++i){int w=i==3?5:i;model.bays[i]={Phase::Ready,w,0,0,false};--model.ammo[w];}model.shields=true;motions[6].jump(1,t);guards[0].motion.jump(1,t);guards[3].motion.jump(1,t);advance(t);screenshot(options.verify.parent_path()/L"tactical-panel-ready.png");depth[6].jump(1,t);depth[8].jump(1,t);screenshot(options.verify.parent_path()/L"tactical-pressed.png");reset();clearCaches();
    writeFile(options.verify,"{\"passed\":true,\"checks\":"+std::to_string(checks)+",\"pixelComparisons\":"+std::to_string(pixelCases)+",\"dpi\":[96,144,192],\"draws\":"+std::to_string(draws)+",\"partialDraws\":"+std::to_string(partials)+",\"vblankWaits\":"+std::to_string(clock->vblankWaits.load())+",\"fallbackWaits\":"+std::to_string(clock->fallbackWaits.load())+"}");
}
