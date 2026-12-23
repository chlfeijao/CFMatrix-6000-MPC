// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "banks.h"
#include <atomic>
#include <array>
#include <pthread.h>
#include <unistd.h>
namespace banks {
// Only the worker owns paths and file buffers. Audio consumes a fixed size result.
class Browser {
    struct Item {std::string path,label;bool folder;};
    using Voice=std::array<uint8_t,134>;
    std::vector<Item> list;
    std::vector<Voice> voices;
    std::vector<std::string> path;
    std::vector<size_t> history;
    size_t page=0;
    bool bank=false;
    std::string error;
    std::atomic<int> command{-1};
    std::atomic<bool> stopping{false};
    pthread_t thread{};
    bool started=false;
    static std::string base(const std::string& p){return p.substr(p.rfind('/')+1);}
    void read(){
        list.clear();voices.clear();error.clear();
        if(bank){
            auto file=fopen(path.back().c_str(),"rb");
            if(!file){error="READ ERROR - UP";return;}
            Bytes bytes(2097153);
            size_t n=fread(bytes.data(),1,bytes.size(),file);
            bool bad=ferror(file);fclose(file);
            if(bad||n==bytes.size()){error=bad?"READ ERROR":"OVER 2 MiB";return;}
            bytes.resize(n);
            parse(bytes,[&](const Bytes& f){
                Voice p;
                if(!decode(f,p.data()))return;
                std::string name=std::to_string(f[4])+"  ";
                for(int i=0;i<8;i++)name+=char(p[i]<32?p[i]+64:p[i]<127?p[i]:' ');
                list.push_back({"",name,false});voices.push_back(p);
            });
            if(list.empty())error="NO VALID MATRIX PATCH";
            return;
        }
        auto scanDir=[&](std::string dir,bool drives){
            DIR* d=opendir(dir.c_str());
            if(!d){if(!drives)error="UNAVAILABLE - UP";return;}
            while(!stopping.load()){
                auto* e=readdir(d);if(!e)break;
                if(e->d_name[0]=='.')continue;
                auto name=dir+"/"+e->d_name;
                struct stat st{};
                if(lstat(name.c_str(),&st))continue;
                if(S_ISDIR(st.st_mode))list.push_back({name,"[+] "+(drives?name:base(name)),true});
                else if(!drives&&S_ISREG(st.st_mode)){
                    auto ext=strrchr(e->d_name,'.');
                    if(ext&&(!strcasecmp(ext,".syx")||!strcasecmp(ext,".mid")||!strcasecmp(ext,".midi")))
                        list.push_back({name,base(name),false});
                }
            }
            closedir(d);
        };
        if(path.empty()){
#ifdef CFM_TEST_VOLUME
            list.push_back({CFM_TEST_VOLUME,"[+] TEST SSD",true});
#else
            for(auto dir:{"/media","/mnt","/run/media"})scanDir(dir,true);
#endif
        }else scanDir(path.back(),false);
        std::sort(list.begin(),list.end(),[](const Item& a,const Item& b){
            return a.folder!=b.folder?a.folder>b.folder:a.path<b.path;
        });
        if(list.empty()&&error.empty())error=path.empty()?"NO DRIVE - RESCAN":"EMPTY";
    }
    void handle(int c){
        loaded=false;
        size_t i=page+c;
        if(c<8&&i<list.size()){
            if(bank){voice=voices[i];loaded=true;}
            else{
                history.push_back(page);path.push_back(list[i].path);
                bank=!list[i].folder;page=0;read();
            }
        }else if(c==8&&!path.empty()){
            path.pop_back();bank=false;page=history.back();history.pop_back();read();
        }else if(c==9&&page>=8)page-=8;
        else if(c==10&&page+8<list.size())page+=8;
        else if(c==11||(c==8&&path.empty()))read();
        if(page>=list.size())page=0;
        auto title=path.empty()?std::string("DRIVES"):base(path.back());
        lines[8]=error.empty()?title.substr(0,24)+"  "+std::to_string(page/8+1)+"/"+std::to_string((list.size()+7)/8):error;
        for(size_t k=0;k<8;k++)lines[k]=page+k<list.size()?((loaded&&i==page+k?"> ":"")+list[page+k].label):"";
    }
    static void* run(void* ptr){
        auto& b=*static_cast<Browser*>(ptr);
        while(!b.stopping.load()){
            int c=b.command.load();
            if(c>=0){b.handle(c);b.command.store(-2);}
            else usleep(15000);
        }
        return nullptr;
    }
public:
    std::string lines[9];
    bool loaded=false;
    Voice voice{};
    Browser(){
        // Publish the initial drive list before the host can save the first state.
        handle(11);
        started=pthread_create(&thread,nullptr,run,this)==0;
    }
    bool pending()const{return command.load()!=-1;}
    ~Browser(){if(started){stopping=true;pthread_join(thread,nullptr);}}
    bool available()const{return started;}
    bool request(int c){if(!started||command.load()!=-1)return false;command.store(c);return true;}
    bool ready()const{return command.load()==-2;}
    void release(){command.store(-1);}
};
}
