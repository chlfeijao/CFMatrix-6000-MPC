// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "banks.h"
#include <fcntl.h>
#include <cctype>
#include <unistd.h>
namespace banks {
// CFB1: magic, little endian payload CRC, followed by (slot, 134 decoded bytes).
// No source path is needed to replay an imported bank.
struct Library {
    std::string root;
    explicit Library(const std::string& plugin,const Storage& media){
        auto path=plugin;
        while(path.size()>1&&path.back()=='/')path.pop_back();
        if(!strcasecmp(base(parent(path)).c_str(),"VST2 Plugins")){
            auto drive=parent(parent(path));
            root=child(drive,"CFMatrix");
            if(root.empty())root=drive+"/CFMatrix";
        }else if(!media.folders.empty())root=media.folders.front();
    }
    std::string dir()const{return root.empty()?"":root+"/Library";}
    static bool folder(const std::string& path){
        struct stat st{};
        return !mkdir(path.c_str(),0755)||(!lstat(path.c_str(),&st)&&S_ISDIR(st.st_mode));
    }
    static bool read(const std::string& path,Bytes& data){
        struct stat st{};
        if(lstat(path.c_str(),&st)||!S_ISREG(st.st_mode)||st.st_size<143||
           st.st_size>2097160||(st.st_size-8)%135)return false;
        FILE* f=fopen(path.c_str(),"rb");if(!f)return false;
        uint8_t h[8];data.resize(st.st_size-8);
        bool ok=fread(h,1,8,f)==8&&!memcmp(h,"CFB1",4)&&fread(data.data(),1,data.size(),f)==data.size();
        fclose(f);
        unsigned crc=crc32(data);
        for(int i=0;i<4&&ok;i++)ok=h[i+4]==uint8_t(crc>>(8*i));
        return ok;
    }
    std::string save(const Bytes& data,std::string name,bool fav){
        if(data.empty())return "NO MATRIX PATCH";
        if(root.empty()||!folder(root)||!folder(dir()))return "NOT WRITABLE";
        char hash[12];snprintf(hash,sizeof hash,"%08x",crc32(data));
        for(char& c:name)if(!isalnum((unsigned char)c)&&c!='-'&&c!='_')c='_';
        auto path=dir()+"/"+(fav?"Fav":name.substr(0,48))+"-"+hash+(fav?".cfp":".cfb");
        Bytes old;
        if(read(path,old)){
            if(data!=old)return "NAME CONFLICT";
            if(!fav)return "ALREADY SAVED";
            return unlink(path.c_str())?"WRITE ERROR":"FAV REMOVED";
        }
        int fd=open(path.c_str(),O_WRONLY|O_CREAT|O_EXCL,0644);
        if(fd<0)return "WRITE ERROR";
        Bytes out={'C','F','B','1'};
        unsigned crc=crc32(data);
        for(int i=0;i<4;i++)out.push_back(crc>>(8*i));
        out.insert(out.end(),data.begin(),data.end());
        bool ok=write(fd,out.data(),out.size())==ssize_t(out.size())&&!fsync(fd);
        if(close(fd)||!ok){unlink(path.c_str());return "WRITE ERROR";}
        return fav?"FAV ADDED":"BANK SAVED";
    }
};
}
