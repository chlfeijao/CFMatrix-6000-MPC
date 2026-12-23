// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <vector>
#include <cstdint>
#include <string>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <sys/stat.h>
#include <algorithm>
#include <strings.h>
namespace banks {
using Bytes=std::vector<unsigned char>;
inline bool decode(const Bytes& f,unsigned char* p){
    if(f.size()!=275||f[0]!=240||f[1]!=16||f[2]!=6||
       (f[3]!=1&&f[3]!=13)||f[4]>=128||f.back()!=247)return false;
    int sum=0;
    for(int i=0;i<134;i++){
        int a=f[5+i*2],b=f[6+i*2];
        if(a>15||b>15)return false;
        sum+=(p[i]=a+16*b);
    }
    return (sum&127)==f[273];
}
template<class Emit> void parse(const Bytes& b,Emit emit){
    Bytes f;
    if(b.size()<4||memcmp(b.data(),"MThd",4)){
        for(auto c:b){
            if(c==240)f.clear();
            if((!f.empty()||c==240)&&c<248&&f.size()<276)f.push_back(c);
            if(c==247){emit(f);f.clear();}
        }
        return;
    }
    for(size_t i=0;i+8<=b.size();){
        bool track=!memcmp(b.data()+i,"MTrk",4);
        i+=4;size_t len=0;
        for(int k=0;k<4;k++)len=len*256+b[i++];
        if(len>b.size()-i)return;
        size_t end=i+len;
        if(!track){i=end;continue;}
        auto read=[&](size_t& n){
            n=0;
            for(int j=0;j<4&&i<end;j++){
                int v=b[i++];n=n*128+(v&127);
                if(v<128)return true;
            }
            return false;
        };
        int status=0;f.clear();
        while(i<end){
            size_t n;
            if(!read(n)||i==end)return;
            if(b[i]>=128)status=b[i++];
            if(status<128)return;
            if(status<240){
                n=((status&224)==192)?1:2;
                if(n>end-i)return;
                i+=n;continue;
            }
            if(status==255){if(i==end)return;i++;}
            else if(status!=240&&status!=247)return;
            if(!read(n)||n>end-i)return;
            if(status==240)f={240};
            if(status!=255){
                if(n<=275-f.size())f.insert(f.end(),b.begin()+i,b.begin()+i+n);
                else f.clear();
                if(!f.empty()&&f.back()==247){emit(f);f.clear();}
            }
            i+=n;status=0;
        }
    }
}
inline std::vector<std::string> entries(const std::string& path){
    std::vector<std::string> list;
    DIR* d=opendir(path.c_str());
    if(d){
        while(auto* e=readdir(d)){
            if(e->d_name[0]!='.')list.push_back(path+"/"+e->d_name);
            if(list.size()==256)break;
        }
        closedir(d);
    }
    std::sort(list.begin(),list.end());return list;
}
inline std::vector<std::string> roots(){
    std::vector<std::string> paths;
#ifdef CFM_TEST_VOLUME
    paths.push_back(CFM_TEST_VOLUME);
#else
    for(auto root:{"/media","/mnt"})for(auto drive:entries(root))paths.push_back(drive+"/CFMatrix");
#endif
    return paths;
}
inline unsigned crc32(const Bytes& b){
    unsigned v=~0u;
    for(auto x:b){
        v^=x;
        for(int i=0;i<8;i++)v=(v>>1)^((v&1)?0xedb88320u:0u);
    }
    return ~v;
}
inline Bytes image(bool os,bool& invalid){
    size_t size=os?32768:65536;
    for(auto folder:roots()){
        auto path=folder+(os?"/ROM/OS111.bin":"/ROM/PATCH.bin");
        struct stat st{};
        if(lstat(path.c_str(),&st))continue;
        invalid=true;
        if(!S_ISREG(st.st_mode)||st.st_size!=(long)size)continue;
        FILE* fp=fopen(path.c_str(),"rb");if(!fp)continue;
        Bytes b(size);
        auto n=fread(b.data(),1,size,fp);fclose(fp);
        if(n!=size||(os&&crc32(b)!=0x0b56bf5cu))continue;
        if(!os&&std::all_of(b.begin(),b.end(),[&](uint8_t x){return x==b.front();}))continue;
        invalid=false;return b;
    }
    return {};
}
template<class Emit> void scan(Emit emit){
    size_t budget=8*1024*1024;
    for(const auto& folder:roots())for(int i=0;i<4;i++){
        const char* sub[]={"","/Matrix-1000","/Matrix-6","/User"};
        for(auto path:entries(folder+sub[i])){
            auto ext=strrchr(path.c_str(),'.');
            if(!ext||(strcasecmp(ext,".syx")&&strcasecmp(ext,".mid")))continue;
            struct stat st{};
            if(lstat(path.c_str(),&st)||!S_ISREG(st.st_mode)||st.st_size<=0||
               st.st_size>2097152||size_t(st.st_size)>budget)continue;
            FILE* file=fopen(path.c_str(),"rb");if(!file)continue;
            Bytes b(st.st_size);budget-=b.size();
            auto n=fread(b.data(),1,b.size(),file);fclose(file);
            if(n==b.size())parse(b,[&](const Bytes& f){
                unsigned char p[134];
                if(decode(f,p))emit(i?i:3,path,f[4],p);
            });
        }
    }
}
}
