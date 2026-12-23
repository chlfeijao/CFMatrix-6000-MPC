// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "library.h"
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
    Library library;
    // Immutable imported banks are cached on the worker, never the audio thread.
    struct Cached {std::string path;Bytes bytes;};
    std::vector<Cached> cache;
    int tapped=-1;
    static constexpr const char* favs=":FAVORITES";
    static constexpr const char* saved=":LIBRARY";
    std::vector<uint8_t> slots;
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
    void patch(int slot,const Voice& p){
        std::string name=std::to_string(slot)+"   ";
        for(int i=0;i<8;i++)name+=char(p[i]<32?p[i]+64:p[i]<127?p[i]:' ');
        list.push_back({"",name,"PATCH"});voices.push_back(p);slots.push_back(slot);
    }
    bool decodeBank(const std::string& path,Bytes& data){
        auto file=fopen(path.c_str(),"rb");
        if(!file){error="READ ERROR";return false;}
        Bytes bytes(2097153);
        size_t n=fread(bytes.data(),1,bytes.size(),file);
        bool bad=ferror(file);fclose(file);
        if(bad||n==bytes.size()){error=bad?"READ ERROR":"OVER 2 MiB";return false;}
        bytes.resize(n);
        parse(bytes,[&](const Bytes& f){
            Voice p;if(!decode(f,p.data()))return;
            data.push_back(f[4]);data.insert(data.end(),p.begin(),p.end());
        });
        if(data.empty())error="NO MATRIX PATCH";
        return !data.empty();
    }
    void unpack(const Bytes& data){
        for(size_t i=0;i+135<=data.size();i+=135){
            Voice p;memcpy(p.data(),data.data()+i+1,134);patch(data[i],p);
        }
    }
    void stored(){
        bool fav=current.path==favs;
        if(!library.dir().empty())for(auto& file:entries(library.dir())){
            auto name=base(file);
            if(name.size()<14||name.substr(name.size()-4)!=(fav?".cfp":".cfb"))continue;
            if(fav){Bytes data;if(Library::read(file,data)&&data.size()==135)unpack(data);}
            else list.push_back({file,name.substr(0,name.size()-13),"BANK"});
        }
        if(list.empty())error=fav?"NO FAVORITES":"NO SAVED BANKS";
    }
    void save(bool fav){
        int i=current.cursor;Bytes data;
        if(i<0||i>=int(list.size())){error="SELECT ITEM";return;}
        if(library.root.empty())library=Library(plugin,storage);
        if(fav){
            if(!current.bank){error="SELECT PATCH";return;}
            data.push_back(0);data.insert(data.end(),voices[i].begin(),voices[i].end());
            auto msg=library.save(data,"",true);
            if(current.path==favs)read();
            error=msg;return;
        }
        auto path=current.bank?current.path:list[i].path;
        if(!soundFile(path)){error="SELECT SYX / MID";return;}
        if(current.bank){
            for(size_t j=0;j<voices.size();j++){
                data.push_back(slots[j]);data.insert(data.end(),voices[j].begin(),voices[j].end());
            }
        }else if(!decodeBank(path,data))return;
        auto name=base(path);
        error=library.save(data,name.substr(0,name.rfind('.')),false);
    }
    void read(){
        list.clear();voices.clear();slots.clear();error.clear();tapped=-1;
        if(current.path==saved||current.path==favs){stored();return;}
        if(current.bank){
            Bytes data;
            if(soundFile(current.path)){if(decodeBank(current.path,data))unpack(data);}
            else {
                for(auto& bank:cache)if(bank.path==current.path){unpack(bank.bytes);return;}
                if(!Library::read(current.path,data)){error="BAD SAVED BANK";return;}
                unpack(data);
                if(cache.size()==8)cache.erase(cache.begin());
                cache.push_back({current.path,std::move(data)});
            }
            return;
        }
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
        if(current.path==favs||current.path==saved){
            if(!back.empty())travel(-1);else go({});
            return;
        }
        if(current.bank&&!soundFile(current.path)){
            if(!back.empty()&&back.back().path==saved)travel(-1);
            else go({saved});
            return;
        }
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
        else if(item.path==library.dir())go({saved});
        else if(item.type=="BANK")go({item.path,true});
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
        if(current.path==saved)p="LIBRARY";
        if(current.path==favs)p="FAVORITES";
        if(current.bank&&current.path!=favs&&!soundFile(current.path)){
            auto name=base(current.path);p="LIBRARY / "+name.substr(0,name.size()-13);
        }
        if(p.size()>30)p="..."+p.substr(p.size()-27);
        lines[8]=p;
        lines[9]=error.empty()?(loaded?"LOADED":current.cursor<0?"UP":std::to_string(current.cursor+1)+" / "+std::to_string(total)):error;
        lines[18]=std::to_string(std::max(0,current.cursor)/8+1)+" / "+std::to_string(std::max(1,(total+7)/8));
    }
    void handle(int c){
        loaded=false;refreshed=false;
        if(!list.empty())error.clear();
        int previous=tapped;tapped=-1;
        if(c<8){
            int i=current.top+c;
            if(i<int(list.size())){
                current.cursor=i;
                if(current.bank||previous==i)open(i);
                else {tapped=i;error="TAP AGAIN TO OPEN";}
            }
        }
        else if(c==LibraryView)go({saved});
        else if(c==Favorites)go({favs,true});
        else if(c==Import||c==Favorite)save(c==Favorite);
        else if(c==8)up();
        else if(c==9||c==10||c==Page){
            int offset=c==Page?amount:c==9?-1:1;
            int page=std::clamp(std::max(0,current.cursor)/8+offset,0,std::max(0,int(list.size())-1)/8);
            current.top=current.cursor=page*8;
        }else if(c==11){
            cache.clear();
            storage=Storage(plugin);images.scan(storage);refreshed=true;
            if(library.root.empty())library=Library(plugin,storage);
            if(current.path!=saved&&current.path!=favs&&!current.path.empty()&&!directory(current.bank?parent(current.path):current.path)){
                current={};back.clear();forward.clear();
            }
            read();
        }else if(c==Move)current.cursor+=(amount>0)-(amount<0);
        else if(c==Enter&&list.empty()&&current.path.empty()){storage=Storage(plugin);read();}
        else if(c==Enter)open(current.cursor);
        else if(c==History)travel(amount);
        else if(c>=Place&&c<Place+6)shortcut(c-Place);
        if((c==Move||c==Page||c==9||c==10)&&current.bank&&!list.empty()&&current.cursor>=0){
            open(std::min(current.cursor,int(list.size())-1));
        }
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
    enum {Move=12,Enter,Page,History,Place,LibraryView=22,Import,Favorites,Favorite};
    std::string lines[19];
    int row=0;
    bool loaded=false,refreshed=false;
    Images images;
    Voice voice{};
    Browser(std::string location,const Storage& initial):plugin(location),storage(initial),library(location,initial){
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
