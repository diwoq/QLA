#include "launcher.h"
#include <SDL3/SDL.h>
#include <atomic>
#include <future>
#include <mutex>
#include <cmath>
#include <map>
#include <tuple>
#include "font.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

void notify(const string& msg) {
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION,"QLA",msg.c_str(),nullptr);
}

void fontInfo() { notify(reinterpret_cast<const char*>(fontLicense)); }

namespace {
string mb(size_t bytes) {
    char text[64];
    SDL_snprintf(text,sizeof(text),"%.1f MB",bytes/1048576.);
    return text;
}

constexpr int width=472, margin=18, right=width-margin, content=right-margin;
constexpr int launcherHeight=190, setupHeight=244;
enum class Icon { Close, Play, Arrow, Folder, Chevron };
struct Glyph {SDL_Texture* texture; int x,y,w,h;};
struct Window {
    SDL_Window* window=nullptr;
    SDL_Renderer* r=nullptr;
    stbtt_fontinfo font{};
    std::map<int,Glyph> glyphs;
    std::map<std::tuple<int,int,int>,SDL_Texture*> masks;
    int height,wheel=0;
    float mx=0,my=0;
    bool click=false,quit=false,enter=false;
    Window(int h):height(h) {
        require(SDL_Init(SDL_INIT_VIDEO),SDL_GetError());
        require(stbtt_InitFont(&font,fontData,0),"Roboto Mono");
        window=SDL_CreateWindow("QLA",width,h,SDL_WINDOW_TRANSPARENT|SDL_WINDOW_BORDERLESS);
        if(!window) window=SDL_CreateWindow("QLA",width,h,SDL_WINDOW_BORDERLESS);
        require(window,SDL_GetError());
        SDL_SetWindowHitTest(window,[](SDL_Window*,const SDL_Point* p,void*){
            return p->y<40 && p->x<260?SDL_HITTEST_DRAGGABLE:SDL_HITTEST_NORMAL;
        },nullptr);
        r=SDL_CreateRenderer(window,nullptr);
        require(r,SDL_GetError());
        SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE);
    }
    ~Window(){SDL_DestroyRenderer(r); SDL_DestroyWindow(window);}
    // Cache coverage at native resolution. Text keeps its own font rasterization.
    template<class Coverage>
    void mask(int x,int y,int w,int h,int shape,int color,Coverage coverage) {
        auto& texture=masks[{w,h,shape}];
        if(!texture) {
            vector<Uint32> pixels(w*h);
            for(int j=0;j<h;j++) for(int i=0;i<w;i++) {
                Uint32 alpha=Uint32(255*coverage(i+.5f,j+.5f)+.5f);
                pixels[j*w+i]=0xffffffu|(alpha<<24);
            }
            auto surface=SDL_CreateSurfaceFrom(w,h,SDL_PIXELFORMAT_ARGB8888,pixels.data(),w*4);
            require(surface,SDL_GetError());
            texture=SDL_CreateTextureFromSurface(r,surface);
            SDL_DestroySurface(surface);
            require(texture,SDL_GetError());
        }
        // The window silhouette writes straight alpha onto the transparent canvas.
        SDL_SetTextureBlendMode(texture,x==0 && y==0?SDL_BLENDMODE_NONE:SDL_BLENDMODE_BLEND);
        SDL_SetTextureColorMod(texture,color>>16,(color>>8)&255,color&255);
        SDL_FRect dst{float(x),float(y),float(w),float(h)};
        SDL_RenderTexture(r,texture,nullptr,&dst);
    }
    void rect(int x,int y,int w,int h,int radius,int c) {
        mask(x,y,w,h,radius,c,[=](float px,float py){
            float dx=std::max(0.f,radius-std::min(px,w-px));
            float dy=std::max(0.f,radius-std::min(py,h-py));
            return std::clamp(radius+.5f-std::sqrt(dx*dx+dy*dy),0.f,1.f);
        });
    }
    void icon(Icon id,int x,int y,int c) {
        mask(x-10,y-10,20,20,-1-int(id),c,[=](float u,float v){
            auto stroke=[&](float ax,float ay,float bx,float by){
                float dx=bx-ax,dy=by-ay;
                float t=std::clamp(((u-ax)*dx+(v-ay)*dy)/(dx*dx+dy*dy),0.f,1.f);
                return std::hypot(u-ax-t*dx,v-ay-t*dy);
            };
            float d=0;
            switch(id) {
            case Icon::Close: d=std::min(stroke(5,5,15,15),stroke(5,15,15,5)); break;
            case Icon::Play:
                return std::clamp(.5f+std::min(u-5.f,(16.f-u-1.7f*std::abs(v-10.f))*.507f),0.f,1.f);
            case Icon::Arrow:
                d=std::min({stroke(3,10,17,10),stroke(12,5,17,10),stroke(12,15,17,10)}); break;
            case Icon::Chevron:
                d=std::min(stroke(8,5,13,10),stroke(8,15,13,10)); break;
            case Icon::Folder:
                d=std::min({stroke(2,16,2,4),stroke(2,4,8,4),stroke(8,4,11,7),
                            stroke(11,7,18,7),stroke(18,7,18,16),stroke(18,16,2,16)}); break;
            }
            return std::clamp(1.25f-d,0.f,1.f);
        });
    }
    void text(int x,int y,const string& msg,int c=0xf5f5f6,int size=14) {
        auto p=msg.c_str();
        float scale=stbtt_ScaleForMappingEmToPixels(&font,float(size));
        while(*p) {
            int cp=SDL_StepUTF8(&p,nullptr);
            auto& g=glyphs[cp+size*0x110000];
            if(cp!=32 && !g.texture) {
                auto pixels=stbtt_GetCodepointBitmap(&font,scale,scale,cp,&g.w,&g.h,&g.x,&g.y);
                if(pixels) {
                    vector<Uint32> rgba(g.w*g.h);
                    for(size_t j=0;j<rgba.size();j++) rgba[j]=0xffffffu|(Uint32(pixels[j])<<24);
                    auto s=SDL_CreateSurfaceFrom(g.w,g.h,SDL_PIXELFORMAT_ARGB8888,rgba.data(),g.w*4);
                    g.texture=SDL_CreateTextureFromSurface(r,s);
                    SDL_DestroySurface(s);
                    stbtt_FreeBitmap(pixels,nullptr);
                }
            }
            if(g.texture) {
                SDL_SetTextureColorMod(g.texture,c>>16,(c>>8)&255,c&255);
                SDL_FRect dst{float(x+g.x),float(y+g.y),float(g.w),float(g.h)};
                SDL_RenderTexture(r,g.texture,nullptr,&dst);
            }
            x+=size==16?10:8;
        }
    }
    int footer() const {return height-46;}
    bool hit(int x,int y,int w,int h=34) const {
        return mx>=x && mx<x+w && my>=y && my<y+h;
    }
    void alignRight(int y,const string& label,int c=0xbcbec7) {
        text(right-int(SDL_utf8strlen(label.c_str()))*8,y,label,c);
    }
    bool action(const string& label,bool primary,bool alone=false) {
        int size=primary?112:88;
        int x=right-size-(primary||alone?0:120),y=footer();
        bool hover=hit(x,y,size);
        rect(x,y,size,34,9,primary?(hover?0xdddddf:0xffffff):(hover?0x414249:0x303137));
        bool play=label=="Play", install=label=="Install";
        int left=x+(size-int(label.size())*8)/2;
        text(left+(play?11:install?-12:0),y+22,label,primary?0x15161a:0xffffff);
        if(play) icon(Icon::Play,left-5,y+17,0x15161a);
        if(install) icon(Icon::Arrow,left+62,y+17,0x15161a);
        return click && hover;
    }
    bool toggle(int x,int y,const string& label,bool& enabled) {
        bool over=hit(x,y,44+int(label.size())*8);
        if(click && over) enabled=!enabled;
        rect(x,y+7,34,20,10,enabled?0xffffff:(over?0x666872:0x505159));
        rect(x+(enabled?17:3),y+10,14,14,7,enabled?0x191a1e:0xffffff);
        text(x+44,y+22,label);
        return click && over;
    }
    bool autoButton(Options& opts) {
        if(!toggle(margin,footer(),"Autoupdate",opts.automatic)) return false;
        try {saveSettings(opts);}
        catch(const std::exception& e){opts.automatic=false;notify(e.what());}
        return true;
    }
    void versions(const Status& status) {
        text(margin,98,"Local",0xbcbec7);
        alignRight(98,"Latest");
        text(margin,118,status.installed.substr(0,26));
        alignRight(118,status.available.substr(0,26),0xffffff);
    }
    void progress(int percent) {
        rect(margin,71,content,6,3,0x414249);
        if(percent<0) rect(margin+int(SDL_GetTicks()/5%(content-80)),71,80,6,3,0xffffff);
        else if(percent>0) rect(margin,71,std::max(6,content*percent/100),6,3,0xffffff);
    }
    void frame(const string& title,bool closable=true) {
        SDL_Delay(16);
        click=enter=false;
        wheel=0;
        SDL_Event e;
        while(SDL_PollEvent(&e)) {
            if(e.type==SDL_EVENT_MOUSE_WHEEL) wheel+=int(e.wheel.y);
            if(e.type==SDL_EVENT_QUIT || e.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED ||
                (e.type==SDL_EVENT_KEY_DOWN && e.key.key==SDLK_ESCAPE)) quit=true;
            if(e.type==SDL_EVENT_KEY_DOWN && e.key.key==SDLK_RETURN) enter=true;
            if(e.type==SDL_EVENT_MOUSE_BUTTON_UP && e.button.button==SDL_BUTTON_LEFT) {
                click=true;
                mx=e.button.x;
                my=e.button.y;
            }
        }
        if(!click) SDL_GetMouseState(&mx,&my);
        SDL_SetRenderDrawColor(r,0,0,0,0);
        SDL_RenderClear(r);
        rect(0,0,width,height,15,0x191a1e);
        text(margin,26,"// QLA",0xffffff,16);
        rect(90,12,1,16,0,0x505157);
        text(103,25,title,0xbcbec7);
        rect(0,height-57,width,1,0,0x37383e);
        if(closable) {
            bool over=hit(width-46,3,36);
            if(over) rect(width-43,5,30,30,10,0x37383e);
            if(click && over) {quit=true; click=false;}
            icon(Icon::Close,width-28,20,0xffffff);
        }
    }
};
struct Choice {
    std::mutex mutex;
    bool busy=false;
    string folder;
};

bool folderBox(Window& w,fs::path& path,const string& prompt,int height,int& scroll,int& offset,bool& changed) {
    static Choice choice;
    {
        std::lock_guard<std::mutex> guard(choice.mutex);
        if(choice.busy) return false;
        if(!choice.folder.empty()){
            path=fs::u8path(choice.folder);
            scroll=0;
            choice.folder.clear();
            changed=true;
            return true;
        }
    }
    if(w.quit) return true;
    auto lines=pathLines(path.empty()?prompt:path.u8string());
    int rows=std::clamp(int(lines.size()),2,12);
    offset=(rows-2)*18;
    if(w.height!=height+offset) {
        w.height=height+offset;
        SDL_SetWindowSize(w.window,width,w.height);
        return false;
    }
    int boxHeight=48+offset;
    bool over=w.hit(margin,42,content,boxHeight);
    if(over) scroll=std::clamp(scroll-w.wheel,0,std::max(0,int(lines.size())-rows));
    w.rect(margin,42,content,boxHeight,10,over?0x36373c:0x24252b);
    for(int i=0;i<rows && i+scroll<int(lines.size());i++)
        w.text(56,62+i*18+(lines.size()==1?9:0),lines[i+scroll],0xe4e6ed);
    int mid=42+boxHeight/2;
    w.icon(Icon::Folder,margin+19,mid,0xbcbec7);
    w.icon(Icon::Chevron,right-19,mid,0xbcbec7);
    if(int(lines.size())>rows)
        w.rect(right-6,48+(boxHeight-24)*scroll/(int(lines.size())-rows),2,12,1,0xffffff);
    if(over && w.click) {
        {std::lock_guard<std::mutex> guard(choice.mutex);choice.busy=true;}
        SDL_ShowOpenFolderDialog([](void*,const char* const* list,int){
            std::lock_guard<std::mutex> guard(choice.mutex);
            if(list && list[0]) choice.folder=list[0];
            choice.busy=false;
        },nullptr,w.window,nullptr,false);
    }
    return true;
}

void importDialog(Window& w,const fs::path& root) {
    PackPlan plan;
    int scroll=0,offset=0;
    bool scan=true,copy=false,done=false;
    fs::path selected;
    while(true) {
        if(scan || copy) {
            std::atomic<size_t> count{0};
            auto job=std::async(std::launch::async,[&]{
                if(scan) plan=findPacks(root,selected);
                else copyPacks(plan,[&](size_t n){count+=n;});
            });
            while(job.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready) {
                w.frame("Q3A packs",scan);
                w.text(margin,58,scan?"Looking for original packs":"Copying and verifying",0xffffff,16);
                w.progress(scan?-1:int(count.load()*100/plan.bytes));
                w.text(margin,108,scan?"Checking SHA-256":"Destination: q3a/",0xbcbec7);
                SDL_RenderPresent(w.r);
            }
            job.get();
            if(copy && w.height!=launcherHeight) {
                w.height=launcherHeight;
                SDL_SetWindowSize(w.window,width,w.height);
            }
            if(w.quit) return;
            done=copy;
            scan=copy=false;
        }
        w.frame("Q3A packs");
        if(done || plan.installed+plan.conflicts==9) {
            w.text(margin,58,done?"Import complete":plan.conflicts?"Existing files kept":"All 9 packs verified",0xffffff,16);
            w.progress(100);
            w.text(margin,108,done?std::to_string(plan.files.size())+" packs copied to q3a/":
                std::to_string(plan.installed)+" verified, "+std::to_string(plan.conflicts)+" conflicts in q3a/");
            if(w.quit || w.action("Back",true)) return;
        } else {
            if(!folderBox(w,plan.source,"Select Quake III Arena or baseq3",226,scroll,offset,scan)) continue;
            if(w.quit) return;
            if(scan) {selected=plan.source;continue;}
            string list;
            for(int i:plan.files) list+=(list.empty()?"":" "s)+"pak"+std::to_string(i);
            w.text(margin,115+offset,list.empty()?"No matching original packs found":list);
            w.text(margin,139+offset,"Installed: "+std::to_string(plan.installed)+"   Invalid: "+
                std::to_string(plan.invalid)+"   Conflicts: "+std::to_string(plan.conflicts),0xbcbec7);
            w.text(margin,w.footer()+22,"To q3a/    "+mb(plan.bytes),0xbcbec7);
            if(w.action("Back",false,list.empty())) return;
            if(!list.empty() && w.action("Import",true)) copy=true;
        }
        SDL_RenderPresent(w.r);
    }
}
}

Action home(const std::function<Status()>& poll,bool playable,Options& opts) {
    Window w(launcherHeight);
    Uint64 deadline=0;
    while(true) {
        auto status=poll();
        bool countdown=opts.automatic && !status.detail.empty() &&
            (status.offline ? playable : !status.error && (playable || status.update));
        if(!countdown) deadline=0;
        else if(!deadline) deadline=SDL_GetTicks()+1000;
        auto now=SDL_GetTicks();
        int percent=deadline?int(100-std::min<Uint64>(1000,deadline>now?deadline-now:0)/10):0;
        w.frame("Launcher");
        if(w.quit) return Action::Quit;
        bool over=w.hit(274,6,142,28);
        w.rect(274,6,142,28,8,over?0x414249:0x303137);
        w.text(281,25,"Import Q3A packs");
        if(over && w.click) {
            try {importDialog(w,opts.root);}
            catch(const std::exception& e){notify(e.what());}
            if(w.quit) return Action::Quit;
            w.height=launcherHeight;
            SDL_SetWindowSize(w.window,width,w.height);
            deadline=0;
            continue;
        }
        w.text(margin,58,countdown && !status.offline?(status.update?"Updating in 1s":"Starting in 1s"):status.title,0xffffff,16);
        if(countdown && status.offline) w.alignRight(57,"Starting in 1s");
        else if(status.update && status.bytes) w.alignRight(57,mb(status.bytes));
        else if(!status.detail.empty()) w.alignRight(57,status.detail);
        w.progress(countdown?percent:status.detail.empty()?-1:100);
        w.versions(status);
        if(w.autoButton(opts)) deadline=0;
        if(deadline && now>=deadline) return status.update?Action::Update:Action::Play;
        if(status.update && w.action(playable?"Update":"Install",!playable)) return Action::Update;
        if(status.error && w.action("Retry",false,!playable)) return Action::Retry;
        if(playable && (w.action("Play",true) || w.enter)) return Action::Play;
        SDL_RenderPresent(w.r);
    }
}

vector<string> pathLines(const string& path) {
    vector<string> lines;
    const char* start=path.c_str();
    while(*start) {
        const char* p=start;
        const char* separator=nullptr;
        for(int i=0;i<46 && *p;i++) {
            auto cp=SDL_StepUTF8(&p,nullptr);
            if(cp=='/' || cp=='\\') separator=p;
        }
        if(*p && separator && separator-start>8) p=separator;
        lines.emplace_back(start,p);
        start=p;
    }
    return lines;
}

bool setupDialog(Options& opts) {
    Window w(setupHeight);
    int scroll=0;
    while(true) {
        w.frame("Setup");
        bool changed=false;
        int offset=0;
        if(!folderBox(w,opts.root,"Select your Quake Live folder",setupHeight,scroll,offset,changed) || changed) continue;
        if(w.quit) return false;
        int y=101+offset;
        w.text(margin,y+22,"Renderer");
        w.rect(right-162,y,162,34,10,0x101115);
        for(int i=0;i<2;i++) {
            int x=right-159+i*79;
            bool hover=w.hit(x,y+3,77,28);
            if(hover && w.click) opts.vulkan=i!=0;
            bool selected=opts.vulkan==(i!=0);
            if(selected || hover) w.rect(x,y+3,77,28,10,selected?0x3a3b43:0x24252b);
            w.text(x+15,y+22,i?"Vulkan":"OpenGL",selected?0xffffff:0xbcbec7);
        }
        w.toggle(margin,143+offset,"Desktop shortcut",opts.desktop);
        w.toggle(right-124,143+offset,"Autoupdate",opts.automatic);
        w.text(margin,w.footer()+22,hasClient(opts.root)?"Client found":"Client + launcher",0xbcbec7);
        if(w.action("Cancel",false)) return false;
        if(w.action("Install",true) || w.enter) {
            if(fs::is_regular_file(opts.root/"baseq3/pak00.pk3")) return true;
            notify("Select the folder containing baseq3/pak00.pk3.");
        }
        SDL_RenderPresent(w.r);
    }
}

bool transfer(const std::function<void(Progress)>& task,size_t total,const Status& status,Options& opts) {
    Window w(launcherHeight);
    std::atomic<size_t> count{0};
    std::atomic<bool> cancel{false},paused{false},commit{false};
    auto start=SDL_GetTicks();
    auto job=std::async(std::launch::async,[&]{
        task([&](size_t n){
            while(paused && !cancel) SDL_Delay(40);
            require(!cancel,"Download cancelled");
            if(!n) commit=true;
            count+=n;
        });
    });
    while(job.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready) {
        size_t bytes=count;
        int pct=total?int(100*bytes/total):100;
        bool installing=commit.load();
        w.frame("Launcher",!installing);
        w.text(margin,58,installing?"Installing":paused?"Paused":pct==100?"Verifying files":"Downloading",0xffffff,16);
        w.alignRight(57,std::to_string(pct)+"%  "+mb(bytes)+" / "+mb(total)+"  "+mb(bytes*1000/(SDL_GetTicks()-start+1))+"/s");
        w.progress(pct);
        w.versions(status);
        if(!installing) {
            if(w.autoButton(opts)) paused=!opts.automatic;
            if(w.quit || w.action("Cancel",false)) cancel=true;
            if(w.action(paused?"Resume":"Pause",true)) paused=!paused;
        }
        SDL_RenderPresent(w.r);
    }
    try {job.get();}
    catch(...) {if(w.quit) throw CloseLauncher{}; if(cancel) return false; throw;}
    if(w.quit) throw CloseLauncher{};
    return true;
}
