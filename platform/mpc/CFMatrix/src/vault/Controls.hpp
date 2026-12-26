#pragma once
#include "Vault.hpp"
#include <cstdio>

namespace spv {
// Adaptador por chave para a aba nativa. A unidade de value é o inteiro já desnormalizado.
class Controls {
    Browser& ui;
    fs::path plugin;
    std::vector<std::string> extensions;
    std::string status;
    int encoder=64;

    static std::string number(int n, int digits=2) {
        char out[32];
        std::snprintf(out,sizeof out,"%0*d",digits,n);
        return out;
    }
    static int slot(const std::string& key,const std::string& prefix) {
        if (key.compare(0,prefix.size(),prefix)!=0) return -1;
        const auto suffix=key.substr(prefix.size());
        if (suffix=="10") return 9;
        if (suffix.size()==1 && suffix[0]>='1' && suffix[0]<='9') return suffix[0]-'1';
        return -1;
    }
    static bool bank(Lane l) {return l==Lane::Banks;}
public:
    Controls(Browser& b, fs::path directory,
             std::vector<std::string> formats={"syx","mid"})
        : ui(b), plugin(std::move(directory)), extensions(std::move(formats)) {}

    void relocate(const std::string& dir){plugin=dir;}
    bool refresh() {
        try {
            ui.replace(scan(plugin,extensions));
            status=ui.catalog().empty()?"DATA / NO BANKS":"";
            return true;
        } catch (const fs::filesystem_error&) {
            status="Falha ao ler DATA";
            return false;
        }
    }
    // O wrapper envia uma vez por toque. Filtrar soltura e repetição antes de chamar.
    bool set(const std::string& key,int value) {
        if (key=="spv_encoder") {
            if (value==encoder || value<0 || value>127) return false;
            const int direction=value>encoder ? 1 : -1;
            encoder=value;
            return ui.step(direction);
        }
        if (value!=1) return false;
        if (key=="spv_refresh") return refresh();
        if (key=="spv_page_prev") return ui.page(-1);
        if (key=="spv_page_next") return ui.page(1);
        if (key=="spv_prev") return ui.step(-1);
        if (key=="spv_next") return ui.step(1);
        if (key=="spv_focus") {
            ui.focus(bank(ui.focus())?Lane::Patches:Lane::Banks);
            return true;
        }
        for (auto l : {Lane::Banks,Lane::Patches}) {
            const int row=slot(key,bank(l)?"spv_bank_":"spv_patch_");
            if (row>=0) return ui.tap(l,row);
        }
        return false;
    }
    // Chamar após devolver 64 ao host em silêncio, sem reenviar um passo.
    void recenter() { encoder=64; }
    std::string get(std::string key) const {
        if (key=="spv_refresh") return "RECARREGAR";
        if (key=="spv_prev" || key=="spv_next" ||
            key=="spv_page_prev" || key=="spv_page_next") return "0";
        const Lane l=ui.focus();
        const int n=ui.size(l);
        if (key=="spv_encoder") return std::to_string(encoder);
        if (key=="spv_focus" || key=="spv_focus_on") return bank(l)?"0":"1";
        if (key=="spv_page") return n ? "PAGE "+number(1+ui.index(l)/10)+"/"+number((n+9)/10) : "PAGE 00/00";
        if (key=="spv_path") {
            if (!status.empty()) return status;
            if (!ui.current()) return ui.catalog().empty()?"DATA / —":"DATA / "+ui.catalog()[ui.index(Lane::Banks)].name+" / EMPTY";
            return "DATA / "+ui.catalog()[ui.index(Lane::Banks)].name+" / "+
                    ui.current()->name+"."+ui.current()->extension;
        }
        const bool on=key.size()>3 && key.compare(key.size()-3,3,"_on")==0;
        if (on) key.resize(key.size()-3);
        for (auto lane : {Lane::Banks,Lane::Patches}) {
            const std::string prefix=bank(lane)?"spv_bank_":"spv_patch_";
            const int count=ui.size(lane);
            if (key==prefix+"count")
                return number(count?ui.index(lane)+1:0)+" / "+number(count);
            const int row=slot(key,prefix);
            if (row<0) continue;
            const int i=ui.start(lane)+row;
            if (on) return (i<count && i==ui.index(lane))?"1":"0";
            if (i>=count) return "";
            if (bank(lane))
                return number(i+1)+"   "+ui.catalog()[i].name;
            const auto& file=ui.catalog()[ui.index(Lane::Banks)].files[i];
            return number(i+1,3)+"   "+file.name+"  ."+file.extension;
        }
        return "";
    }
};
} // namespace spv
