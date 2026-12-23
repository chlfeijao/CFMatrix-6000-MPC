// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "banks.h"
#include <atomic>
#include <array>
#include <pthread.h>
#include <unistd.h>
namespace banks {
// The worker owns all paths and file buffers. A release/acquire mailbox publishes
// a complete view until process() acknowledges it. Never open files in process().
class Browser {
    struct Item {std::string path,label,type;};
    struct View {std::string path;bool bank=false;int cursor=0,top=0;};
    using Voice=std::array<uint8_t,134>;
    std::string plugin;
    Storage storage;
    std::vector<Item> list;
    std::vector<Voice> voices;
    View current;
    std::vector<View> back,forward;
    std::string error;
    std::atomic<int> command{-1};
    std::atomic<bool> stopping{false};
    pthread_t thread{};
    bool started=false;
    int amount=0;
    static void remember(std::vector<View>& stack,const View& v){
        if(stack.size()==64)stack.erase(stack.begin());
        stack.push_back(v);
    }
    bool drive()const{
        return std::find(storage.drives.begin(),storage.drives.end(),current.path)!=storage.drives.end();
    }
    void bankItems(){
        auto file=fopen(current.path.c_str(),"rb");
        if(!file){error="READ ERROR";return;}
        Bytes bytes(2097153);
        size_t n=fread(bytes.data(),1,bytes.size(),file);
        bool bad=ferror(file);fclose(file);
        if(bad||n==bytes.size()){error=bad?"READ ERROR":"OVER 2 MiB";return;}
        bytes.resize(n);
        parse(bytes,[&](const Bytes& f){
            Voice p;
            if(!decode(f,p.data()))return;
            std::string name=std::to_string(f[4])+"   ";
            for(int i=0;i<8;i++)name+=char(p[i]<32?p[i]+64:p[i]<127?p[i]:' ');
            list.push_back({"",name,"PATCH"});voices.push_back(p);
        });
        if(list.empty())error="NO MATRIX PATCH";
    }
    void read(){
        list.clear();voices.clear();error.clear();
        if(current.bank){bankItems();return;}
        if(current.path.empty()){
            for(auto& p:storage.drives)
                list.push_back({p,p=="."?"TEST SSD":base(p),"DRIVE"});
            if(list.empty())error="NO DRIVE / RESCAN";
            return;
        }
        if(!directory(current.path)){error="UNAVAILABLE";return;}
        bool isROM=!strcasecmp(base(current.path).c_str(),"ROM");
        for(auto& name:entries(current.path)){
            if(stopping.load())return;
            struct stat st{};
            if(lstat(name.c_str(),&st))continue;
            if(S_ISDIR(st.st_mode))list.push_back({name,base(name),"FOLDER"});
            else if(S_ISREG(st.st_mode)&&soundFile(name)){
                auto ext=strrchr(name.c_str(),'.');
                list.push_back({name,base(name),!strcasecmp(ext,".syx")?"SYX":"MIDI"});
            }else if(isROM&&S_ISREG(st.st_mode)){
                Bytes data;
                const char* type=nullptr;
                switch(loadImage(name,data)){
                    case ImageType::OS:type="OS 1.11";break;
                    case ImageType::Patch:type="ROM";break;
                    case ImageType::Zip:type="UNZIP";break;
                    case ImageType::InvalidOS:case ImageType::InvalidPatch:type="INVALID";break;
                    default:break;
                }
                if(type)list.push_back({name,base(name),type});
            }
        }
        std::stable_partition(list.begin(),list.end(),[](const Item& a){return a.type=="FOLDER";});
        if(list.empty())error="EMPTY";
    }
    void go(View where){
        if(where.path!=current.path){
            remember(back,current);forward.clear();
        }
        current=where;read();
    }
    void up(){
        if(current.path.empty())return;
        auto old=current.path;
        if(!back.empty()&&back.back().path==parent(old)){
            travel(-1);return;
        }
        auto dest=drive()?std::string():parent(old);
        if(dest==old||dest=="/"||!directory(dest))dest.clear();
        go({dest});
        for(int i=0;i<int(list.size());i++)if(list[i].path==old)current.cursor=i;
    }
    void travel(int dir){
        auto& from=dir<0?back:forward;
        auto& to=dir<0?forward:back;
        if(from.empty())return;
        remember(to,current);current=from.back();from.pop_back();read();
    }
    void shortcut(int place){
        if(!place||place==5||storage.folders.empty())storage=Storage(plugin);
        if(place==5){images.scan(storage);refreshed=true;}
        if(!place){go({});return;}
        static const char* names[]={"","","Matrix-1000","Matrix-6","User","ROM"};
        std::string choice;
        for(auto& dir:storage.folders){
            auto dest=place==1?dir:child(dir,names[place]);
            if(dest.empty())continue;
            if(choice.empty())choice=dest;
            auto root=parent(dir);
            if(current.path==root||current.path.find(root+"/")==0){choice=dest;break;}
        }
        if(choice.empty()){error="FOLDER NOT FOUND";return;}
        go({choice});
    }
    void open(int i){
        if(i<0){up();return;}
        if(i>=int(list.size()))return;
        current.cursor=i;
        auto& item=list[i];
        if(current.bank){voice=voices[i];loaded=true;}
        else if(item.type=="FOLDER"||item.type=="DRIVE")go({item.path});
        else if(item.type=="SYX"||item.type=="MIDI")go({item.path,true});
        else if(item.type=="UNZIP")error="UNZIP ON COMPUTER";
        else if(item.type=="INVALID")error="UNSUPPORTED ROM";
        else error="USE ROM SWITCH";
    }
    void publish(){
        int total=int(list.size());
        current.cursor=std::clamp(current.cursor,current.path.empty()?0:-1,std::max(0,total-1));
        if(!total&&!current.path.empty())current.cursor=-1;
        // Scroll by one line only at a viewport edge. Keep the same window
        // on direction changes, refresh and Back/Forward.
        current.top=std::clamp(current.top,std::max(0,current.cursor-7),std::max(0,current.cursor));
        int start=current.top;
        row=current.cursor<0?0:current.cursor-start+1;
        if(!total)row=0;
        for(int k=0;k<8;k++){
            int i=start+k;
            lines[k]=i<total?list[i].label:"";
            lines[10+k]=i<total?list[i].type:"";
        }
        auto p=current.path.empty()?std::string("DRIVES"):current.path;
        if(p.size()>30)p="..."+p.substr(p.size()-27);
        lines[8]=p;
        lines[9]=error.empty()?(loaded?"LOADED":current.cursor<0?"UP":std::to_string(current.cursor+1)+" / "+std::to_string(total)):error;
        lines[18]=std::to_string(std::max(0,current.cursor)/8+1)+" / "+std::to_string(std::max(1,(total+7)/8));
    }
    void handle(int c){
        loaded=false;refreshed=false;
        if(!list.empty())error.clear();
        if(c<8)open(current.top+c);
        else if(c==8)up();
        else if(c==9||c==10||c==Page){
            int offset=c==Page?amount:c==9?-1:1;
            int page=std::clamp(std::max(0,current.cursor)/8+offset,0,std::max(0,int(list.size())-1)/8);
            current.top=current.cursor=page*8;
        }else if(c==11){
            storage=Storage(plugin);images.scan(storage);refreshed=true;
            if(!current.path.empty()&&!directory(current.bank?parent(current.path):current.path)){
                current={};back.clear();forward.clear();
            }
            read();
        }else if(c==Move)current.cursor+=(amount>0)-(amount<0);
        else if(c==Enter&&list.empty()&&current.path.empty()){storage=Storage(plugin);read();}
        else if(c==Enter)open(current.cursor);
        else if(c==History)travel(amount);
        else if(c>=Place&&c<Place+6)shortcut(c-Place);
        publish();
    }
    using Pump=void(*)(void*);
    std::atomic<Pump> pump{nullptr};
    void* owner=nullptr;
    static void* run(void* ptr){
        auto& b=*static_cast<Browser*>(ptr);
        while(!b.stopping.load()){
            int c=b.command.load();
            if(c>=0){b.handle(c);b.command.store(-2);}
            else {
                if(auto fn=b.pump.load())fn(b.owner);
                usleep(2000);
            }
        }
        return nullptr;
    }
public:
    enum {Move=12,Enter,Page,History,Place};
    std::string lines[19];
    int row=0;
    bool loaded=false,refreshed=false;
    Images images;
    Voice voice{};
    Browser(std::string location,const Storage& initial):plugin(location),storage(initial){
        read();publish();
        started=pthread_create(&thread,nullptr,run,this)==0;
    }
    bool pending()const{return command.load()!=-1;}
    void listen(void* p,Pump f){owner=p;pump.store(f);}
    void stop(){if(started){stopping=true;pthread_join(thread,nullptr);started=false;}}
    ~Browser(){stop();}
    bool available()const{return started;}
    bool request(int c,int delta=0){
        if(!started||pending())return false;
        amount=delta;command.store(c);return true;
    }
    bool ready()const{return command.load()==-2;}
    void release(){command.store(-1);}
};
}
