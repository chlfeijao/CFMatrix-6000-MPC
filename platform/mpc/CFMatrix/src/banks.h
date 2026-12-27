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
                // SMF F7 escape events can contain several complete SYX messages.
                for(size_t k=i;k<i+n;k++){
                    auto v=b[k];
                    if(v==240)f={240};
                    else if(!f.empty()&&v<248){
                        if(f.size()>=275){f.clear();continue;}
                        f.push_back(v);
                        if(v==247){emit(f);f.clear();}
                    }
                }
            }
            i+=n;status=0;
        }
    }
}
inline std::string base(const std::string& p){return p.substr(p.rfind('/')+1);}
inline std::string parent(const std::string& p){
    auto n=p.rfind('/');
    return n==std::string::npos?".":n?p.substr(0,n):"/";
}
inline std::vector<std::string> entries(const std::string& path){
    std::vector<std::string> list;
    DIR* d=opendir(path.c_str());
    if(d){
        while(auto* e=readdir(d))if(e->d_name[0]!='.')list.push_back(path+"/"+e->d_name);
        closedir(d);
    }
    std::sort(list.begin(),list.end(),[](const auto& a,const auto& b){
        int n=strcasecmp(a.c_str(),b.c_str());return n?n<0:a<b;
    });
    return list;
}
inline bool directory(const std::string& path){
    struct stat st{};
    return !stat(path.c_str(),&st)&&S_ISDIR(st.st_mode);
}
inline std::string child(const std::string& root,const char* name){
    std::string direct=root+"/"+name;
    if(directory(direct))return direct;
    for(auto& p:entries(root))if(!strcasecmp(base(p).c_str(),name)&&directory(p))return p;
    return {};
}
inline bool soundFile(const std::string& p){
    auto ext=strrchr(p.c_str(),'.');
    return ext&&(!strcasecmp(ext,".syx")||!strcasecmp(ext,".mid")||!strcasecmp(ext,".midi"));
}
// Resolve the instance directory first. Some hosts load a cached VST copy.
inline std::string resolvePlugin(std::string path){
    while(path.size()>1&&path.back()=='/')path.pop_back();
    auto candidate=path;
    for(int i=0;i<4&&!candidate.empty()&&candidate!="/"&&candidate!=".";i++){
        if(!child(candidate,"DATA").empty())return candidate;
        candidate=parent(candidate);
    }
    std::vector<std::string> roots;
    for(auto parentDir:{"/media","/mnt","/run/media"}){
        for(auto& dir:entries(parentDir)){
            roots.push_back(dir);
            if(!strcmp(parentDir,"/run/media"))
                for(auto& volume:entries(dir))roots.push_back(volume);
        }
    }
    if(auto mounts=fopen("/proc/self/mounts","r")){
        char line[8192],pathbuf[4096];
        while(fgets(line,sizeof line,mounts))if(sscanf(line,"%*s %4095s",pathbuf)==1){
            std::string p=pathbuf;
            if(p.find("/media/")&&p.find("/mnt/")&&p.find("/run/media/")&&strncmp(line,"/dev/",5))continue;
            for(size_t k;(k=p.find("\\040"))!=std::string::npos;)p.replace(k,4," ");
            roots.push_back(p);
        }
        fclose(mounts);
    }
    std::string found;
    for(auto& root:roots){
        auto dir=root+"/VST2 Plugins/Synth Patch Vault - VST - CFMatrix 6000";
        if(child(dir,"DATA").empty())continue;
        if(!found.empty()&&found!=dir)return path; // Never write to an ambiguous fallback.
        found=dir;
    }
    return found.empty()?path:found;
}
struct Storage {
    std::vector<std::string> drives,folders;
    void add(const std::string& path){
        struct stat s{};
        if(stat(path.c_str(),&s)||!S_ISDIR(s.st_mode))return;
        for(const auto& v:drives){
            struct stat t{};
            if(v==path||(!stat(v.c_str(),&t)&&s.st_dev==t.st_dev&&s.st_ino==t.st_ino))return;
        }
        drives.push_back(path);
        auto folder=child(path,"CFMatrix");
        if(!folder.empty())folders.push_back(folder);
    }
    void mounts(const std::string& root,bool nested){
        for(auto& p:entries(root))if(directory(p)){
            if(nested){
                if(!child(p,"CFMatrix").empty()){add(p);continue;}
                for(auto& v:entries(p))add(v);
            }else add(p);
        }
    }
    explicit Storage(std::string plugin={}){
#ifndef CFM_TEST_MOUNTS
#ifdef CFM_TEST_VOLUME
        plugin=CFM_TEST_VOLUME;
#endif
        if(!plugin.empty()){auto data=child(plugin,"DATA");if(!data.empty())folders.push_back(data);}
        return;
#endif
#ifdef CFM_TEST_VOLUME
        drives.push_back(CFM_TEST_VOLUME);
        folders.push_back(CFM_TEST_VOLUME);
#else
        while(plugin.size()>1&&plugin.back()=='/')plugin.pop_back();
        // The host may mount the plugin volume outside /media.
        if(!plugin.empty()&&!strcasecmp(base(parent(plugin)).c_str(),"VST2 Plugins"))
            add(parent(parent(plugin)));
#ifdef CFM_TEST_MOUNTS
        std::string prefix=CFM_TEST_MOUNTS;
#else
        std::string prefix;
#endif
        // A mounted disk can itself be the root. Some MPC installations
        // expose the drive by path even when its parent cannot be listed.
        for(auto suffix:{"/media/MPC-SSD","/media/SSD","/mnt/SSD","/media","/mnt","/run/media"})
            if(!child(prefix+suffix,"CFMatrix").empty())add(prefix+suffix);
        mounts(prefix+"/media",false);
        mounts(prefix+"/mnt",false);
        mounts(prefix+"/run/media",true);
        // Resolve nested mount points and escaped spaces on Linux.
        if(auto f=fopen((prefix+"/proc/self/mounts").c_str(),"r")){
            char line[8192],mount[4096];
            while(fgets(line,sizeof line,f))if(sscanf(line,"%*s %4095s",mount)==1){
                std::string p;
                for(size_t i=0;mount[i];i++){
                    if(mount[i]=='\\'&&strspn(mount+i+1,"01234567")>=3){
                        p+=char((mount[i+1]-48)*64+(mount[i+2]-48)*8+mount[i+3]-48);i+=3;
                    }else p+=mount[i];
                }
                if(p.rfind("/media/",0)==0||p.rfind("/mnt/",0)==0||p.rfind("/run/media/",0)==0)
                    add(prefix+p);
                else if(p.size()>1&&p.front()=='/'&&!strncmp(line,"/dev/",5)
                        &&!child(prefix+p,"CFMatrix").empty())add(prefix+p);
            }
            fclose(f);
        }
#endif
    }
};
inline unsigned crc32(const Bytes& b){
    unsigned v=~0u;
    for(auto x:b){
        v^=x;
        for(int i=0;i<8;i++)v=(v>>1)^((v&1)?0xedb88320u:0u);
    }
    return ~v;
}
enum class ImageType { Unknown,OS,Patch,InvalidOS,InvalidPatch,Zip };
inline ImageType loadImage(const std::string& path,Bytes& b){
    auto ext=strrchr(path.c_str(),'.');
    if(!ext)ext="";
    if(!strcasecmp(ext,".zip"))return ImageType::Zip;
    bool known=!strcasecmp(ext,".bin")||!strcasecmp(ext,".rom")||!strcasecmp(ext,".eprom");
    if(!known&&soundFile(path))return ImageType::Unknown;
    struct stat st{};
    if(lstat(path.c_str(),&st)||!S_ISREG(st.st_mode))return ImageType::Unknown;
    auto name=base(path);
    bool patch=!strcasecmp(name.c_str(),"PATCH.bin")||!strcasecmp(name.c_str(),"PATCH.rom");
    // Identify the supplied 1C image even after a rename.
    if(!patch&&known&&st.st_size==65536){
        auto f=fopen(path.c_str(),"rb");if(!f)return ImageType::InvalidPatch;
        b.resize(65536);auto n=fread(b.data(),1,b.size(),f);fclose(f);
        return n==b.size()&&crc32(b)==0x63cafe10u?ImageType::Patch:ImageType::InvalidPatch;
    }
    auto invalid=patch?ImageType::InvalidPatch:ImageType::InvalidOS;
    if(st.st_size!=(patch?65536:32768))return known?invalid:ImageType::Unknown;
    FILE* f=fopen(path.c_str(),"rb");if(!f)return invalid;
    b.resize(st.st_size);
    auto n=fread(b.data(),1,b.size(),f);fclose(f);
    if(n!=b.size())return invalid;
    if(patch)return std::all_of(b.begin(),b.end(),[&](uint8_t x){return x==b.front();})?invalid:ImageType::Patch;
    return crc32(b)==0x0b56bf5cu?ImageType::OS:known?invalid:ImageType::Unknown;
}
struct Images {
    Bytes os,patch;
    bool invalidOS=false,invalidPatch=false,zip=false;
    void scan(const Storage& storage){
        os.clear();patch.clear();invalidOS=invalidPatch=zip=false;
        Bytes b;
        for(auto& folder:storage.folders){
            auto dir=child(folder,"Roms");if(dir.empty())continue;
            // Known filenames remain usable with search-only directory permissions.
            auto files=entries(dir);
            files.insert(files.begin(),{dir+"/OS111.bin",dir+"/PATCH.bin"});
            for(auto& file:files){
                switch(loadImage(file,b)){
                case ImageType::OS:if(os.empty())os.swap(b);break;
                case ImageType::Patch:if(patch.empty())patch.swap(b);break;
                case ImageType::InvalidOS:invalidOS=true;break;
                case ImageType::InvalidPatch:invalidPatch=true;break;
                case ImageType::Zip:zip=true;break;
                default:break;
                }
            }
        }
    }
    explicit Images(const Storage& storage){scan(storage);}
    Images()=default;
};
template<class Emit> void scan(const Storage& storage,Emit emit){
    size_t budget=8*1024*1024;
    for(const auto& folder:storage.folders)for(int i=0;i<4;i++){
        const char* sub[]={"","Matrix-1000","Matrix-6","User"};
        auto dir=i?child(folder,sub[i]):folder;
        if(dir.empty())continue;
        for(auto path:entries(dir)){
            if(!soundFile(path))continue;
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
