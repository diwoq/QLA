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

#ifdef _WIN32
void clipWindow(SDL_Window*,int,int,int);
#endif

namespace {
string mb(size_t bytes) {
    char text[64];
    SDL_snprintf(text,sizeof(text),"%.1f MB",bytes/1048576.);
    return text;
}

constexpr int width=472, margin=18, right=width-margin, content=right-margin;
constexpr int height=244, corner=15;
float rounded(float x,float y,int w,int h,int radius) {
    float dx=std::max(0.f,radius-std::min(x,w-x));
    float dy=std::max(0.f,radius-std::min(y,h-y));
    return std::clamp(radius+.5f-std::sqrt(dx*dx+dy*dy),0.f,1.f);
}
enum class Icon { Close, Play, Arrow, Folder, Chevron };
struct Glyph {SDL_Texture* texture; int x,y,w,h;};
struct Window {
    SDL_Window* window=nullptr;
    SDL_Renderer* r=nullptr;
    stbtt_fontinfo font{};
    std::map<int,Glyph> glyphs;
    std::map<std::tuple<int,int,int,bool>,SDL_Texture*> masks;
    int wheel=0;
    float mx=0,my=0;
    bool headerButton=false;
    bool click=false,quit=false,enter=false;
    Window() {
        require(SDL_Init(SDL_INIT_VIDEO),SDL_GetError());
        require(stbtt_InitFont(&font,fontData,0),"Roboto Mono");
        window=SDL_CreateWindow("QLA",width,height,SDL_WINDOW_HIDDEN|SDL_WINDOW_TRANSPARENT|SDL_WINDOW_BORDERLESS);
        if(!window) window=SDL_CreateWindow("QLA",width,height,SDL_WINDOW_HIDDEN|SDL_WINDOW_BORDERLESS);
        require(window,SDL_GetError());
        SDL_SetWindowHitTest(window,[](SDL_Window*,const SDL_Point* p,void* context){
            int end=static_cast<Window*>(context)->headerButton?260:width-46;
            return p->y<40 && p->x<end?SDL_HITTEST_DRAGGABLE:SDL_HITTEST_NORMAL;
        },this);
        r=SDL_CreateRenderer(window,nullptr);
        require(r,SDL_GetError());
        SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE);
        shape();
        SDL_ShowWindow(window);
    }
    void shape() {
#ifdef _WIN32
        // SDL's software renderer cannot blend SDL_SetWindowShape masks.
        // Clip the HWND directly and retain the antialiased SDL background.
        clipWindow(window,width,height,corner);
#endif
    }
    ~Window(){SDL_DestroyRenderer(r); SDL_DestroyWindow(window);}
    void lines(const string& message,int top,int rows,int& scroll) {
        auto parts=pathLines(message);
        int limit=std::max(0,int(parts.size())-rows);
        scroll=std::clamp(scroll-wheel,0,limit);
        for(int i=0;i<rows && scroll+i<int(parts.size());++i)
            text(margin,top+i*18,parts[scroll+i],0xe4e6ed);
        if(limit) rect(right-3,top-12+(rows*18-14)*scroll/limit,3,14,1,0xffffff);
    }
    // Cache coverage at native resolution. Text keeps its own font rasterization.
    template<class Coverage>
    void mask(int x,int y,int w,int h,int shape,int color,Coverage coverage) {
        bool silhouette=x==0 && y==0;
        auto& texture=masks[{w,h,shape,silhouette}];
        if(!texture) {
            vector<Uint32> pixels(w*h);
            for(int j=0;j<h;j++) for(int i=0;i<w;i++) {
                Uint32 alpha=Uint32(255*coverage(i+.5f,j+.5f)+.5f);
                pixels[j*w+i]=silhouette ? alpha*0x01010101u : 0xffffffu|(alpha<<24);
            }
            auto surface=SDL_CreateSurfaceFrom(w,h,SDL_PIXELFORMAT_ARGB8888,pixels.data(),w*4);
            require(surface,SDL_GetError());
            texture=SDL_CreateTextureFromSurface(r,surface);
            SDL_DestroySurface(surface);
            require(texture,SDL_GetError());
        }
        // Copy premultiplied RGBA for the silhouette, including fully transparent corners.
        SDL_SetTextureBlendMode(texture,silhouette?SDL_BLENDMODE_NONE:SDL_BLENDMODE_BLEND);
        SDL_SetTextureColorMod(texture,color>>16,(color>>8)&255,color&255);
        SDL_FRect dst{float(x),float(y),float(w),float(h)};
        SDL_RenderTexture(r,texture,nullptr,&dst);
    }
    void rect(int x,int y,int w,int h,int radius,int c) {
        mask(x,y,w,h,radius,c,[=](float px,float py){
            return rounded(px,py,w,h,radius);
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
        text(margin,136,"Local",0xbcbec7);
        alignRight(136,"Latest");
        text(margin,162,status.installed.substr(0,26));
        alignRight(162,status.available.substr(0,26),0xffffff);
    }
    void checking(Uint64 elapsed) {
        constexpr int length=92;
        constexpr Uint64 period=2700;
        const int x=int((elapsed%period)*content/period);
        const int rightPiece=std::min(length,content-x);
        const int leftPiece=length-rightPiece;
        progress(0);
        auto piece=[&](int offset,int size) {
            if(size>0) rect(margin+offset,95,size,6,std::min(3,size/2),0xffffff);
        };
        piece(x,rightPiece);
        piece(0,leftPiece);
    }
    void progress(int percent) {
        rect(margin,95,content,6,3,0x414249);
        if(percent<0) rect(margin+int(SDL_GetTicks()/5%(content-80)),95,80,6,3,0xffffff);
        else if(percent>0) rect(margin,95,std::max(6,content*percent/100),6,3,0xffffff);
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
        rect(0,0,width,height,corner,0x191a1e);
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
// One native window for all screens. Create it lazily so forwarding and
// the self-update probe never initialize video or flash a window.
Window& screen() {
    static Window instance;
    instance.click=instance.enter=instance.quit=false;
    instance.wheel=0;
    instance.headerButton=false;
    return instance;
}

struct Choice {
    std::mutex mutex;
    bool busy=false;
    string folder;
};

bool folderBox(Window& w,fs::path& path,const string& prompt,int& scroll,bool& changed) {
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
    constexpr int rows=2, boxHeight=48;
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


}

void notify(const string& msg) {
    auto& w=screen();
    int scroll=0;
    string message=msg;
    for(char& c:message) if(c=='\n' || c=='\r' || c=='\t') c=' ';
    for(;;) {
        w.frame("Launcher");
        w.lines(message,58,7,scroll);
        if(w.quit || w.enter || w.action("OK",true)) {
            w.enter=w.click=false;
            return;
        }
        SDL_RenderPresent(w.r);
    }
}

void fontInfo() { notify(reinterpret_cast<const char*>(fontLicense)); }

ImportResult importOffer(const fs::path& root,const fs::path& selected,bool manual) {
    auto& w=screen();
    PackPlan plan;
    fs::path choice=selected;
    bool scan=true,copying=false;
    Uint64 returnAt=0;
    int scroll=0;
    while(true) {
        if(scan || copying) {
            std::atomic<size_t> count{0};
            bool scanning=scan;
            auto job=std::async(std::launch::async,[&]{
                if(scanning) plan=findPacks(root,choice);
                else copyPacks(plan,[&](size_t n){count+=n;});
            });
            while(job.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready) {
                w.frame("Q3A packs",scanning);
                w.text(margin,72,scanning?"Looking for original packs":"Importing Quake III Arena packs",0xffffff,16);
                w.progress(scanning || !plan.bytes?-1:int(count.load()*100/plan.bytes));
                w.text(margin,144,scanning?"Checking SHA-256":"Copying to q3a/",0xbcbec7);
                SDL_RenderPresent(w.r);
            }
            job.get();
            if(w.quit) return ImportResult::Closed;
            if(scanning) {
                scan=false;
                // Selecting a folder explicitly authorizes importing its verified packs.
                if(!plan.files.empty() && (!manual || !choice.empty())) {copying=true;continue;}
            } else {
                copying=false;
                if(!manual) return ImportResult::Done;
                returnAt=SDL_GetTicks()+1100;
            }
        }
        bool complete=plan.installed+plan.conflicts==9;
        if(!manual && complete) return ImportResult::Done;
        w.frame("Q3A packs");
        if(w.quit) return ImportResult::Closed;
        if(returnAt || complete) {
            w.text(margin,72,returnAt?"Import complete":plan.conflicts?"Existing files kept":"All 9 packs verified",0xffffff,16);
            w.progress(100);
            w.text(margin,144,std::to_string(plan.installed+(returnAt?plan.files.size():0))+
                " of 9 packs verified in q3a/",0xbcbec7);
            if((returnAt && SDL_GetTicks()>=returnAt) || w.action("Back",true)) return ImportResult::Done;
        } else {
            bool changed=false;
            if(!folderBox(w,plan.source,"Select Quake III Arena or baseq3",scroll,changed)) continue;
            if(w.quit) return ImportResult::Closed;
            if(changed) {choice=plan.source;scan=true;continue;}
            string list;
            for(int i:plan.files) list+=(list.empty()?"":" "s)+"pak"+std::to_string(i);
            w.text(margin,122,list.empty()?"No matching original packs found":list);
            w.text(margin,153,"Installed: "+std::to_string(plan.installed)+"   Invalid: "+
                std::to_string(plan.invalid)+"   Conflicts: "+std::to_string(plan.conflicts),0xbcbec7);
            if(!manual) {
                if(w.action("Skip",true)) return ImportResult::Skipped;
            } else {
                if(w.action("Back",false,list.empty())) return ImportResult::Done;
                if(!list.empty() && w.action("Import",true)) copying=true;
            }
        }
        SDL_RenderPresent(w.r);
    }
}

Action home(const std::function<Status()>& poll,bool playable,Options& opts) {
    auto& w=screen();
    bool showImport=!hasStockPacks(opts.root);
    const Uint64 checkStart=SDL_GetTicks();
    int errorScroll=0;
    Uint64 deadline=0;
    while(true) {
        auto status=poll();
        bool countdown=opts.automatic && !status.fresh && !status.detail.empty() &&
            (status.offline ? playable : !status.error && (playable || status.update));
        if(!countdown) deadline=0;
        else if(!deadline) deadline=SDL_GetTicks()+1000;
        auto now=SDL_GetTicks();
        int percent=deadline?int(100-std::min<Uint64>(1000,deadline>now?deadline-now:0)/10):0;
        w.headerButton=showImport;
        w.frame("Launcher");
        if(w.quit) return Action::Quit;
        if(showImport) {
            bool over=w.hit(274,6,142,28);
            w.rect(274,6,142,28,8,over?0x414249:0x303137);
            w.text(281,25,"Import Q3A packs");
            if(over && w.click) {
                try {importOffer(opts.root,{},true);}
                catch(const std::exception& e){notify(e.what());}
                if(w.quit) return Action::Quit;
                showImport=!hasStockPacks(opts.root);
                deadline=0;
                continue;
            }
        }
        w.text(margin,status.update?59:72,countdown && !status.offline?(status.update?"Updating in 1s":"Starting in 1s"):status.title,0xffffff,16);
        bool failed=status.error && !status.offline;
        if(failed) w.lines(status.detail,106,4,errorScroll);
        else if(countdown && status.offline) w.alignRight(71,"Starting in 1s");
        else if(status.update) {
            if(status.bytes) w.alignRight(58,mb(status.bytes));
            w.text(margin,83,status.detail,0xbcbec7);
        }
        else if(!status.detail.empty()) w.alignRight(71,status.detail);
        if(!failed) {
            if(status.detail.empty() && !status.error && !status.update)
                w.checking(now-checkStart);
            else w.progress(countdown?percent:100);
            w.versions(status);
        }
        if(w.autoButton(opts)) deadline=0;
        if(w.quit) return Action::Quit;
        if(deadline && now>=deadline) return status.update?Action::Update:Action::Play;
        bool installing=status.fresh || !playable;
        if(status.update && (w.action(installing?"Install":"Update",installing) || (status.fresh && w.enter)))
            return Action::Update;
        if(status.error && w.action("Retry",false,!playable)) return Action::Retry;
        if(playable && (w.action("Play",!(installing && status.update)) || (!status.fresh && w.enter))) return Action::Play;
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

bool confirmUpgrade(const fs::path& dest,const string& installed,const string& incoming) {
    auto& w=screen();
    auto label=[](const string& stamp) -> string {
        if(stamp.empty()) return "Legacy";
        return stamp.substr(0,4)+"-"+stamp.substr(4,2)+"-"+stamp.substr(6,2)+" "+
               stamp.substr(8,2)+":"+stamp.substr(10,2)+":"+stamp.substr(12,2);
    };
    int scroll=0;
    for(;;) {
        w.frame("Launcher");
        if(w.quit || w.action("Cancel",false)) return false;
        w.text(margin,60,"Update installed launcher?",0xffffff,16);
        w.lines(dest.u8string(),84,2,scroll);
        w.text(margin,135,"Installed",0xbcbec7);
        w.alignRight(135,label(installed),0xffffff);
        w.text(margin,161,"New build",0xbcbec7);
        w.alignRight(161,label(incoming),0xffffff);
        if(w.action("OK",true) || w.enter) return true;
        SDL_RenderPresent(w.r);
    }
}

bool setupDialog(Options& opts) {
    auto& w=screen();
    int scroll=0;
    bool invalid=false;
    while(true) {
        w.frame("Setup");
        bool changed=false;
        if(!folderBox(w,opts.root,"Select your Quake Live folder",scroll,changed)) continue;
        if(changed) {invalid=false;continue;}
        if(w.quit) return false;
        int y=101;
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
        w.toggle(margin,143,"Desktop shortcut",opts.desktop);
        w.toggle(right-124,143,"Autoupdate",opts.automatic);
        w.text(margin,w.footer()+22,invalid?"Missing baseq3/pak00.pk3":hasClient(opts.root)?"Client found":"Client + launcher",0xbcbec7);
        if(w.action("Cancel",false)) return false;
        if(w.action("Install",true) || w.enter) {
            if(fs::is_regular_file(opts.root/"baseq3/pak00.pk3")) return true;
            invalid=true;
        }
        SDL_RenderPresent(w.r);
    }
}

bool transfer(const std::function<void(Progress)>& task,size_t total,const Status& status,Options& opts) {
    auto& w=screen();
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
        bool placing=installing || status.fresh;
        w.text(margin,59,paused?"Paused":placing?"Installing":pct==100?"Verifying files":"Downloading",0xffffff,16);
        w.text(margin,83,status.detail,0xbcbec7);
        w.alignRight(58,std::to_string(pct)+"%  "+mb(bytes)+" / "+mb(total)+"  "+mb(bytes*1000/(SDL_GetTicks()-start+1))+"/s");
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
