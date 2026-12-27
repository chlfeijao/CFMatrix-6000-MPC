// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <fstream>
#include "banks.h"
#include "vault/Controls.hpp"
#include <atomic>
#include <array>
#include <pthread.h>
#include <unistd.h>

namespace banks {
inline constexpr const char* patchNames[]={
#include "patchbook.inc"
};
static_assert(std::size(patchNames)==800);
inline constexpr const char* vaultKeys[]={
#include "vault/keys.inc"
};
static_assert(std::size(vaultKeys)==31);
// One worker owns the kit's catalog and decoder. The host only reads a
// completed snapshot until it acknowledges it through release().
class Browser {
    using Voice=std::array<uint8_t,134>;
    std::string plugin;
    std::vector<Voice> banksByTrack[16];
    size_t positions[16]{};

    bool failed=false,romView=false;
    void openROM(){
        spv::Catalog catalog;
        for(int bank=2;bank<=9;bank++){
            spv::Bank row{"ROM "+std::to_string(bank)+"00",{}};
            for(int j=0;j<100;j++){
                int n=bank*100+j;
                row.files.push_back({std::to_string(n),patchNames[n-200],"ROM"});
            }
            catalog.push_back(std::move(row));
        }
        vault.replace(std::move(catalog));vault.focus(spv::Lane::Patches);
        romView=true;
    }
    spv::Browser vault{load,this};
    spv::Controls controls;
    std::atomic<int> command{-1};
    std::atomic<bool> stopping{false};
    pthread_t thread{};
    bool started=false;
    int amount=0;

    static bool load(void* owner,const spv::fs::path& path){
        auto& b=*static_cast<Browser*>(owner);
        if(b.romView){
            b.romNumber=atoi(path.c_str());
            return b.romNumber>=200&&b.romNumber<=999;
        }
        b.failed=true;
        struct stat st{};
        if(lstat(path.c_str(),&st)||!S_ISREG(st.st_mode)||st.st_size<=0||st.st_size>2097152)return false;
        Bytes bytes(st.st_size);
        auto f=fopen(path.c_str(),"rb");
        if(!f)return false;
        size_t n=fread(bytes.data(),1,bytes.size(),f);
        fclose(f);
        if(n!=bytes.size())return false;
        std::vector<Voice> next;
        parse(bytes,[&](const Bytes& msg){
            Voice v;
            if(decode(msg,v.data()))next.push_back(v);
        });
        if(next.empty())return false;
        auto& programs=b.banksByTrack[b.target];programs.swap(next);b.positions[b.target]=0;
        b.voice=programs[0];b.loaded=true;b.failed=false;
        return true;
    }
    void publish(){
        for(int i=0;i<31;i++){
            lines[i]=controls.get(vaultKeys[i]);
            selected[i]=controls.get(std::string(vaultKeys[i])+"_on")=="1";
        }
        if(romView){
            int start=200+vault.index(spv::Lane::Banks)*100+vault.start(spv::Lane::Patches);
            for(int i=0;i<10;i++)lines[14+i]=std::to_string(start+i)+"   "+patchNames[start+i-200];
            lines[27]="PATCH ROM / "+vault.current()->path.string()+" "+vault.current()->name;
        }
        if(!romView&&vault.catalog().empty()&&!plugin.empty()){
            auto data=spv::dataRoot(plugin);
            lines[27]=banks::directory(data.string())?"DATA EMPTY / CHECK FOLDERS":"NO DATA / "+plugin;
        }
        if(plugin.empty()&&!romView)lines[27]="DATA / PLUGIN NOT FOUND";
        if(failed)lines[27]="Erro ao carregar / "+lines[27];
    }
    void disk(int c){
        namespace fs=std::filesystem;
        if(plugin.empty())return;
        auto root=spv::dataRoot(plugin);
        if(!fs::is_directory(fs::symlink_status(root)))return;
        if(c==36||c==37){
            auto path=root/("Sequence-"+std::to_string(amount)+".cfs");
            if(c==36){
                auto tmp=path.string()+".tmp";
                auto f=fopen(tmp.c_str(),"wbx");
                if(!f)return;
                bool ok=fwrite(song.data(),1,song.size(),f)==song.size();
                success=!fclose(f)&&ok&&!rename(tmp.c_str(),path.c_str());
                if(!success)unlink(tmp.c_str());
            }else if(fs::is_regular_file(fs::symlink_status(path))&&fs::file_size(path)<=40000){
                std::ifstream f(path,std::ios::binary);
                song.resize(fs::file_size(path));
                success=bool(f.read((char*)song.data(),song.size()));
            }
            return;
        }
        auto dir=root/(c==38?"USER":"Favorites");

        fs::create_directory(dir);
        if(!fs::is_directory(fs::symlink_status(dir)))return;
        if(c!=34){
            Bytes b{240,16,6,1,0};
            int sum=0;std::string name;
            for(auto v:favorite){
                if(b.size()<21){int c=v<32?v+64:v;name+=isalnum(c)?char(c):'_';}
                sum+=v;b.push_back(v&15);b.push_back(v>>4);
            }
            b.push_back(sum&127);b.push_back(247);
            auto path=dir/(name+"-"+std::to_string(crc32(b))+".syx");
            if(fs::is_regular_file(fs::symlink_status(path))){
                std::ifstream f(path,std::ios::binary);
                Bytes check(b.size());
                if(fs::file_size(path)!=b.size()||!f.read((char*)check.data(),check.size())||check!=b)return;
                if(c==33)fs::remove(path);
            }else if(c==35||c==38){
                auto f=fopen(path.c_str(),"wbx");if(!f)return;
                bool ok=fwrite(b.data(),1,b.size(),f)==b.size();
                if(fclose(f)||!ok){unlink(path.c_str());return;}
            }else return;
        }
        if(romView&&c!=34){success=true;return;}
        romView=false;
        success=controls.refresh();
        if(c==34||c==33)for(int i=0;i<vault.size(spv::Lane::Banks);i++)
            if(vault.catalog()[i].name=="Favorites"){
                vault.choose(spv::Lane::Banks,i);vault.focus(spv::Lane::Patches);break;
            }
    }
    void handle(int c){
        loaded=refreshed=failed=false;
        completed=c;success=false;
        romNumber=0;
        if(c==42){
            if(!amount){publish();lines[27]="PATCH ROM MISSING";return;}
            openROM();publish();return;
        }
        if(c>=39){
            if(c==41)vault.page(amount);
            else{
                vault.focus(c==39?spv::Lane::Banks:spv::Lane::Patches);
                vault.step(amount);
            }
            publish();return;
        }
        if(c>=33){
            try{disk(c);}catch(...){success=false;}
            publish();
            if(c==38)lines[27]=success?"USER / SAVED":"USER / SAVE ERROR";
            if(c<36)lines[27]=success?(c==35?"FAV + OK":c==33?"FAV - OK":"DATA / Favorites"):"FAVORITES ERROR";
            return;
        }
        if(c==31||c==32){
            auto& programs=banksByTrack[target];auto& slot=positions[target];
            if(programs.empty())return;
            slot=(slot+(c==31?programs.size()-1:1))%programs.size();
            voice=programs[slot];loaded=true;
            return;
        }
        if(c==28){
            romView=false;
            plugin=resolvePlugin(plugin);controls.relocate(plugin);
            images.scan(Storage(plugin));refreshed=true;
        }
        if(c==0){
            // Relative encoder events, as in the kit's PluginVault adapter.
            for(int i=0;i<std::abs(amount);++i)
                if(!vault.step(amount>0?1:-1))break;
        }else if(c!=28||!plugin.empty())controls.set(vaultKeys[c],1);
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
    std::string lines[31];
    bool selected[31]{};
    bool loaded=false,refreshed=false;
    Images images;
    Voice voice{},favorite{};
    Bytes song;
    int completed=-1,target=0,romNumber=0;
    bool success=false;
    explicit Browser(std::string location):plugin(std::move(location)),
        controls(vault,plugin.empty()?"/":plugin,{"syx","mid","midi"}){
        song.reserve(40000);if(!plugin.empty())controls.refresh();
        publish();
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
