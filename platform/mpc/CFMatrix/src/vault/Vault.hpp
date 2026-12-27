#pragma once
#include "../banks.h"
// Synth Patch Vault | C++17. Uma instância por instrumento, na thread de controle.
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

namespace spv {
namespace fs = std::filesystem;
struct File {
    fs::path path;
    std::string name, extension;
};
struct Bank {
    std::string name;
    std::vector<File> files;
};
using Catalog = std::vector<Bank>;

inline std::string normalize(std::string s) {
    if (!s.empty() && s.front()=='.') s.erase(0,1);
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

// Compara os números sem converter cadeias longas em inteiros.
inline bool natural(const std::string& a, const std::string& b) {
    std::size_t i=0, j=0;
    while (i<a.size() && j<b.size()) {
        if (std::isdigit((unsigned char)a[i]) && std::isdigit((unsigned char)b[j])) {
            auto x=a.find_first_not_of("0123456789",i);
            auto y=b.find_first_not_of("0123456789",j);
            if (x==std::string::npos) x=a.size();
            if (y==std::string::npos) y=b.size();
            while (i<x && a[i]=='0') ++i;
            while (j<y && b[j]=='0') ++j;
            if (x-i!=y-j) return x-i<y-j;
            const int diff=a.compare(i,x-i,b,j,y-j);
            if (diff) return diff<0;
            i=x; j=y;
        } else {
            int l=std::tolower((unsigned char)a[i++]);
            int r=std::tolower((unsigned char)b[j++]);
            if (l!=r) return l<r;
        }
    }
    if (i==a.size() && j==b.size()) return a<b;
    return i==a.size();
}

// pluginDir é o diretório do plugin, não o diretório corrente do processo.
// Executar fora do áudio. Uma falha de leitura é comunicada por filesystem_error.
inline fs::path dataRoot(const fs::path& plugin){
    if(plugin.empty())return {};
    auto data=banks::child(plugin.string(),"DATA");
    return data.empty()?plugin/"DATA":fs::path(data);
}
// Use the same POSIX volume reader as the ROM loader. Ignore individual
// inaccessible entries instead of discarding the entire catalog on error.
inline Catalog scan(const fs::path& pluginDir,
                    const std::vector<std::string>& formats={"syx","mid"}) {
    auto root=dataRoot(pluginDir);
    Catalog result;
    if(root.empty())return result;
    std::set<std::string> allowed;
    for(auto& ext:formats)allowed.insert(normalize(ext));
    Bank loose{"DATA",{}};
    auto visit=[&](auto& self,Bank& bank,const std::string& dir,const std::string& prefix,int depth)->void{
        for(auto& path:banks::entries(dir)){
            struct stat st{};
            if(lstat(path.c_str(),&st))continue;
            auto name=banks::base(path);
            if(S_ISDIR(st.st_mode)){
                if(depth>=24)continue;
                if(!depth){
                    if(normalize(name)=="ROMS")continue;
                    Bank group{name,{}};
                    self(self,group,path,"",1);
                    result.push_back(std::move(group));
                }else self(self,bank,path,prefix+name+"/",depth+1);
            }else if(S_ISREG(st.st_mode)){
                auto dot=name.rfind('.');
                if(dot==std::string::npos)continue;
                auto ext=normalize(name.substr(dot+1));
                if(allowed.count(ext))bank.files.push_back({path,prefix+name.substr(0,dot),ext});
            }
        }
    };
    visit(visit,loose,root.string(),"",0);
    if (!loose.files.empty()) result.push_back(std::move(loose));
    for (auto& b : result)
        std::sort(b.files.begin(),b.files.end(),[](const File& a,const File& b){
            return a.name==b.name ? a.path<b.path : natural(a.name,b.name);
        });
    std::sort(result.begin(),result.end(),[](const Bank& a,const Bank& b){
        return natural(a.name,b.name);
    });
    return result;
}

enum class Lane { Banks, Patches };
class Browser {
public:
    static constexpr int rows=10;
    using Loader=bool (*)(void*,const fs::path&);
    Browser(Loader fn,void* object) : load(fn), context(object) {}
    // O catálogo pode ser criado no worker e transferido aqui na thread de controle.
    void replace(Catalog data) {

        const auto old=current() ? current()->path : fs::path{};
        banks=std::move(data);
        bank=patch=0;
        follow(old);
    }
    bool follow(const fs::path& path) {
        for (int b=0;b<size(Lane::Banks);++b) {
            const auto& files=banks[b].files;
            for (std::size_t p=0;p<files.size();++p)
                if (files[p].path==path) {bank=b; patch=int(p); return true;}
        }
        return false;
    }
    int size(Lane l) const {
        if (l==Lane::Banks) return int(banks.size());
        return banks.empty()?0:int(banks[bank].files.size());
    }
    int index(Lane l) const {return l==Lane::Banks ? bank : patch;}
    int start(Lane l) const {return index(l)/rows*rows;}
    Lane focus() const {return side;}
    void focus(Lane l) {side=l;}
    const File* current() const {return !size(Lane::Patches)?nullptr:&banks[bank].files[patch];}
    const Catalog& catalog() const {return banks;}
    bool choose(Lane l,int n) {
        focus(l);
        if (n<0 || n>=size(l)) return false;
        if (l==Lane::Banks) {
            if (bank!=n) {bank=n;patch=0;}
            return true;
        }
        if (!load || !load(context,banks[bank].files[n].path)) return false;
        patch=n;
        return true;
    }
    bool tap(Lane l,int row) {
        focus(l);
        return row>=0 && row<rows && choose(l,start(l)+row);
    }
    // Mantém a linha relativa e limita a seleção à última linha disponível.
    bool page(int direction) {
        if (!direction) return false;
        const int first=start(side)+(direction>0 ? rows : -rows);
        if (first<0 || first>=size(side)) return false;
        const int target=std::min(first+index(side)%rows,size(side)-1);
        return choose(side,target);
    }

    bool step(int delta) {
        if (!delta) return false;
        return choose(side,index(side)+(delta>0?1:-1));
    }
private:
    Catalog banks;
    Loader load;
    void* context;
    int bank=0,patch=0;
    Lane side=Lane::Patches;
};
} // namespace spv
