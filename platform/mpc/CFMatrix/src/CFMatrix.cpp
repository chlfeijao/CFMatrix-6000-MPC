// SPDX-License-Identifier: GPL-3.0-only
#ifndef _FILE_OFFSET_BITS
#define _FILE_OFFSET_BITS 64
#endif
#include "mpc_plugin.h"
#include "browser.h"
#include <memory>
#include <chrono>
#include "endless_seq.h"
#include <array>
#include <cmath>
extern "C" {
#include "mx_synth.h"
#include "os_ram.h"
#include "../ui/presets.h"
#include "../ui/perform.h"
void* cf_fx_new();
void cf_fx_reset(void*);
void cf_fx_run(void*,const uint8_t*,const uint8_t*,float,const float*,const float*,float*,float*);
}
namespace {
struct Field{const char* name;int lo,hi;};
constexpr Field field[]={
#include "fields.h"
};
static_assert(std::size(field)==126,"Matrix patch");
using Patch=std::array<int,126>;
thread_local mx_synth_t* dest=nullptr;
void send(uint8_t st,uint8_t a,uint8_t b){
    auto byte=[](uint8_t x){if(dest->m.rom)mx_midi_put(&dest->m,x);else os_midi_byte(&dest->os,&dest->m,x);};
    byte(st&240);byte(a&127);
    if((st&224)!=192)byte(b&127);
}
enum { Age=127,Level,Arp,Mode,Range,Div,Gate,Latch,Chord,Scale,Type,Key,Voicing,Seq,SeqDiv,SeqGate,Tracks };
}
class CFMatrix:public mpc::Plugin {
#if defined(__arm__) || defined(CFM_GEN1_TEST)
    static constexpr int capacity=4;
#else
    static constexpr int capacity=16;
#endif
    bool romButton=false;
    struct Bank {int source,first,end;std::string title;};
    std::vector<Bank> library;
    std::vector<int> location;
    std::string pluginDir=banks::resolvePlugin(mpc::detail::computePluginFolder());
    banks::Storage media{pluginDir};
    banks::Images images{media};
    banks::Bytes& rom=images.os;
    banks::Bytes& sounds=images.patch;
    bool reopenPatch=false;
    bool original=false,romBanks=false;
    int active=0,lastSource=0,prevKey=0,nextKey=0,boot=0,settle=0;
    uint8_t sent[134]{};
    void beginBank(int source,std::string title){
        library.push_back({source,int(patches.size()),int(patches.size()),title});
    }
    void put(int id,int value){
        if(getInt(id)!=value){set(id,value);notifyHostParameterChanged(id);}
    }
    void activate(int index){
        active=index;
        if(index>=0)select(library[index].first);
        else digits=number=timeout=0;
    }
    void changeBank(int dir){
        int id=active,size=int(library.size());
        for(int i=0;i<size;i++){
            id=(id+dir+size)%size;
            if(library[id].source==lastSource&&(lastSource!=4||romBanks)){
                activate(id);return;
            }
        }
        activate(-1);
    }
    void startBoard(){
        original=getInt(257)&&!rom.empty();
        romBanks=getInt(258)&&!sounds.empty();
        mx_machine_init(&synth.m,original?rom.data():nullptr,romBanks?sounds.data():nullptr);
        os_ram_power_on(&synth.m);
        for(int i=0;i<100;i++)memcpy(synth.m.ram+8192+i*80,MX_PRESET[i],80);
        boot=original?44100:0;
        memset(sent,255,sizeof sent);settle=0;
        apply();mx_synth_start(&synth);
        cursor=32;pos=0;phase=0;
        for(auto& c:stereo)std::fill_n(c,128,0.f);
        pf_init(&perf,&cfg,0,send);playing=false;
    }
    void romEdit(const uint8_t* data){
        if(boot>0||settle>0||mx_midi_room(&synth.m)<MX_RX_RING-32||!memcmp(sent,data,134))return;
        memcpy(sent,data,134);
        for(int v:{240,16,6,13,0})mx_midi_put(&synth.m,v);
        int sum=0;
        for(uint8_t v:sent){sum+=v;mx_midi_put(&synth.m,v&15);mx_midi_put(&synth.m,v>>4);}
        mx_midi_put(&synth.m,sum&127);mx_midi_put(&synth.m,247);
        settle=6700;
    }
    struct FxParam{const char* label;int byte,low,high,initial,offset;};
    static constexpr FxParam effects[]={
#include "fx.h"
    };
    struct Slot {
        void* dsp=cf_fx_new();
        float mix=0;
        ~Slot(){std::free(dsp);}
        void reset(){cf_fx_reset(dsp);mix=0;}
    };
    Slot slots[8];
    int pos=0;
    float in[128]{},stereo[2][128]{},wet=0;
    void runEffects(){
        static constexpr int switches[]={261,209,262,263,264,265,266,267};
        for(auto& c:stereo)std::copy_n(in,128,c);
        wet=0;
        for(int n=0;n<8;n++){
            auto& slot=slots[n];
            bool on=getInt(switches[n]);
            if(!slot.dsp||(!on&&!slot.mix))continue;
            uint8_t patch[256]{},shim[9]{};
            patch[186]=127;
            patch[220]=patch[223]=patch[224]=patch[119]=64;
            auto copy=[&](int first,int last){
                for(int id=first;id<=last;id++){
                    auto& f=effects[id-209];int b=f.byte;
                    (b<256?patch[b]:shim[b-256])=getInt(id)+f.offset;
                }
            };
            switch(n){
            case 0:copy(222,223);break;
            case 1:copy(218,221);copy(228,229);break;
            case 2:copy(211,217);patch[112]=getInt(210)?getInt(210)+4:1;break;
            case 3:
                copy(226,227);patch[112]=2+getInt(268);patch[113]=getInt(269);
                patch[186]=getInt(270);patch[114]=getInt(271);patch[115]=getInt(272);break;
            case 4:
                copy(241,249);shim[6]=(shim[6]&1)|((shim[8]^5)<<1);
                patch[112]=2;patch[113]=getInt(273);patch[116]=65;patch[117]=36;break;
            case 5:copy(230,236);break;
            case 6:copy(237,240);copy(250,252);break;
            case 7:copy(224,225);break;
            }
            float out[2][128];
            cf_fx_run(slot.dsp,patch,shim,cfg.arp.bpm,stereo[0],stereo[1],out[0],out[1]);
            for(int k=0;k<128;k++){
                slot.mix=std::clamp(slot.mix+(on?1.f:-1.f)/256.f,0.f,1.f);
                for(int c=0;c<2;c++){
                    float& y=stereo[c][k];
                    if(std::isfinite(out[c][k]))y+=slot.mix*(out[c][k]-y);
                }
            }
            wet=1;
            if(!on&&!slot.mix)slot.reset();
        }
    }
    mx_synth_t synth{};
    perform_t perf{};
    pf_cfg_t cfg{};
    std::vector<Patch> patches;
    std::vector<std::string> names;
    float block[32]{},gain=.75f;
    int cursor=32;
    double step=1,phase=0;
    bool playing=false;
    static mpc::PluginInfo infoForHost(){
        mpc::PluginInfo i;
        i.name="CFMatrix 6000";i.vendor="Synth Patch Vault";
        i.uniqueId=MPC_FOURCC('C','f','M','6');i.version=1004;i.latencySamples=160;
        i.isInstrument=true;i.numInputs=0;i.numOutputs=2;return i;
    }
    void append(std::string name,const uint8_t* bytes){
        Patch p{};
        for(int i=0;i<126;i++){
            int v=field[i].lo<0?(int8_t)bytes[i]:int(bytes[i]);
            p[i]=std::clamp(v,field[i].lo,field[i].hi);
        }
        location.push_back(int(library.size())-1);library.back().end++;names.push_back(name);patches.push_back(p);
    }
    void refreshCurves(){
        auto pair=[this](int index,int a,int b){
            int v=(getInt(a-7)/4)*16+getInt(b-7)/4;
            put(index,v);
        };
        for(int j=0;j<3;j++){
            int offset=9*j;
            pair(159+j*2,52+offset,53+offset);
            pair(160+j*2,54+offset,53+offset);
        }
        for(int j=0;j<4;j++)pair(165+j,77+j,78+j);
    }
    int lastKeys[22]{},digits=0,number=0,timeout=0,lastPatch=-1;
    void select(int next){
        int count=int(patches.size());
        next=(next%count+count)%count;
        if(library[location[next]].source==4&&!romBanks)next=0;
        set(0,next);notifyHostParameterChanged(0);
        digits=number=timeout=0;
    }
    static constexpr int selectors[]={
#include "selectors.h"
    };
    banks::Browser browser{pluginDir};
    static constexpr int Vault=464,scrollMax=512;
    int lastNav[31]{},vaultPot[3]{64,64,64};
    std::atomic<float> scrollValue{0};
    std::atomic<int> scrollTicks{0};
    struct Request {int cmd,delta,track;};
    Request pending[16]{};
    int head=0,count=0;
    void enqueue(int cmd,int delta=0){
        if(count){
            auto& last=pending[(head+count-1)%16];
            if(last.cmd==cmd&&cmd==0&&(last.delta>0)==(delta>0)){
                last.delta=std::clamp(last.delta+delta,-32768,32768);return;
            }
        }
        // Reserve room for the push after a rapid spin.
        if(count<(cmd==0?15:16)){
            pending[(head+count)%16]={cmd,delta,focusTrack};++count;
        }
    }
    std::atomic<unsigned char> text[31][128]{};
    bool keys[12+2*std::size(selectors)]{};
    int keyId(int k)const{return k<12?274+k:304+k-12;}
    void cacheLine(int row,const char* line){
        int j=0;
        for(;j<127&&line[j];j++)text[row][j].store(line[j]);
        text[row][j].store(0);
    }
    bool staleRequest=false;
    // The MPC may suspend process() on a silent track. The existing disk
    // worker can dispatch touches and publish the view while audio is idle.
    std::atomic_flag navigating=ATOMIC_FLAG_INIT;
    std::atomic<bool> inputPending{false};
    std::atomic<unsigned> audioBlocks{0};
    unsigned observedBlocks=0,quietTicks=0;
    bool idleRestore=false;
    #include "tracks.h"
    void syncBrowser(){
        for(int j=0;j<3;j++)vaultPot[j]=getInt(532+j);
        for(int j=0;j<6;j++)arrows[j]=getBool(524+j);
        for(int j=0;j<9;j++)edges[j]=getBool(j<3?495+j:514+j);
        romButton=getBool(535);
        inputPending=false;
        staleRequest=browser.pending();head=count=0;
        scrollValue.store(getNormalised(Vault));
        scrollTicks.store(0);
        for(int i=0;i<31;i++)lastNav[i]=getInt(Vault+i);
    }
    void idleBrowser(){
        // During playback leave dispatch to process(). In particular, never
        // mistake the host restoring an entire chunk for a burst of taps.
        auto now=audioBlocks.load();
        if(now!=observedBlocks){idleRestore=false;observedBlocks=now;quietTicks=0;return;}
        if(quietTicks<12){++quietTicks;return;}
        if(stateLoadPending_.load()&&!idleRestore){
            if(navigating.test_and_set())return;
            syncBrowser();
            idleRestore=true;
            navigating.clear();
            return;
        }
        if(!inputPending.load()&&!browser.ready()){
            if(!navigating.test_and_set()){flushEdit();navigating.clear();}
            return;
        }
        if(navigating.test_and_set())return;
        inputPending.store(false);
        browse(true);
        navigating.clear();
    }
    void browse(bool idle=false){
        arrange();
        if(romButton!=getBool(535)){romButton=getBool(535);enqueue(42,!sounds.empty());}
        if(browser.ready()){
            if(idle&&(browser.completed==36||browser.completed==37))return;
            if(!staleRequest&&(browser.completed==36||browser.completed==37))
                diskStatus=browser.success&&(browser.completed==36||unpackSong())?browser.completed:-1;
            for(int j=0;j<31;j++)cacheLine(j,browser.lines[j].c_str());
            if(!staleRequest){
                for(int j=1;j<31;j++){
                    bool toggle=j==1||(j>=3&&j<=12)||(j>=14&&j<=23);
                    bool label=j==2||j==13||j==26||j==27;
                    if(!toggle&&!label)continue;
                    int v=toggle?int(browser.selected[j]):!getBool(Vault+j);
                    // Do not overwrite a new touch while publishing an older snapshot.
                    if(getInt(Vault+j)==lastNav[j]){
                        lastNav[j]=v;
                        put(Vault+j,v);
                    }
                }
                if(browser.refreshed){
                    auto& fresh=browser.images;
                    // Only install an absent system image. Never free an active board's memory.
                    if(rom.empty())rom.swap(fresh.os);
                    images.invalidOS=fresh.invalidOS;images.invalidPatch=fresh.invalidPatch;
                    images.zip=fresh.zip;
                    // Program counts are fixed for the lifetime of a VST instance.
                    reopenPatch=sounds.empty()&&!fresh.patch.empty();
                    if(rom.empty()||!original)put(259,rom.empty()?(images.invalidOS?1:images.zip?5:0):2);
                    if(reopenPatch)put(260,6);
                }
            }
            if(!staleRequest&&browser.romNumber&&sounds.size()==65536){
                int index=browser.romNumber-200;
                auto& part=parts[browser.target];
                part.preset=100;part.external=true;
                auto name=banks::patchNames[index];
                for(int j=0;j<8;j++)part.voice[j]=j<int(strlen(name))?name[j]:32;
                os_unpack(sounds.data()+8192*(index/100)+80*(index%100),part.voice.data()+8);
                if(browser.target==focusTrack){put(500,100);showPatch(part);}
            }
            if(browser.loaded&&!staleRequest){
                auto& part=parts[browser.target];
                part.voice=browser.voice;part.external=true;part.preset=100;
                if(browser.target==focusTrack){put(500,100);showPatch(part);}
                digits=number=timeout=0;notifyHostParameterChanged(0);
            }
            browser.release();staleRequest=false;requestDisplayUpdate();
        }
        if(!idle)for(int k=12;k<int(std::size(keys));k++){
            bool pressed=getBool(keyId(k));
            if(keys[k]==pressed)continue;
            keys[k]=pressed;
            int id=selectors[(k-12)/2],n=getInt(id)+(k%2?1:-1);
            int lo=int(param(id).min),hi=int(param(id).max);
            put(id,n<lo?hi:n>hi?lo:n);
        }
        for(int i=0;i<3;i++){
            int v=getInt(532+i);
            if(v==vaultPot[i])continue;
            enqueue(39+i,v>vaultPot[i]?1:-1);
            vaultPot[i]=v;
            if(v==0||v==127){vaultPot[i]=64;put(532+i,64);}
        }
        int ticks=std::clamp(scrollTicks.exchange(0),-1024,1024);
        if(ticks){
            enqueue(0,ticks);
            int v=getInt(Vault);
            if(v==0||v==127){
                scrollValue.store(64.f/127.f);
                put(Vault,64);
            }
        }
        for(int j=1;j<31;j++){
            if(j==2||j==13||j==26||j==27)continue;
            int v=getInt(Vault+j);
            if(v!=lastNav[j]){lastNav[j]=v;enqueue(j);}
        }
        for(int j=0;j<(idle?3:5);j++){
            bool v=getBool(j<3?495+j:514+j);
            if(v!=edges[j]){edges[j]=v;enqueue(33+j,getInt(516));}
        }
        flushEdit();
        if(count&&!browser.pending()){
            if(idle&&(pending[head].cmd==36||pending[head].cmd==37))return;
            if(pending[head].cmd==36)packSong();
            if(pending[head].cmd==33||pending[head].cmd==35)
                browser.favorite=getBool(501)?parts[focusTrack].voice:currentVoice();
            auto r=pending[head];browser.target=r.track;
            if(browser.request(r.cmd,r.delta)){
                head=(head+1)%16;--count;
            }
        }
    }
    void navigation(int samples){
        if(navigating.test_and_set())return;
        struct Release { std::atomic_flag& flag; ~Release(){flag.clear();} } release{navigating};
        browse();
        if(original!=bool(getInt(257)&&!rom.empty())||romBanks!=bool(getInt(258)&&!sounds.empty()))startBoard();
        if(rom.empty())put(257,0);
        if(sounds.empty())put(258,0);
        put(259,rom.empty()?(images.invalidOS?1:images.zip?5:0):original?(boot>0?3:4):2);
        put(260,sounds.empty()?(reopenPatch?6:images.invalidPatch?1:images.zip?5:0):romBanks?4:2);
        int patch=getInt(0);
        if(!romBanks&&library[location[patch]].source==4){select(0);patch=0;}
        if(patch!=lastPatch){
            active=location[patch];lastSource=library[active].source;put(253,lastSource);
        }
        if(getInt(253)!=lastSource||(lastSource==4&&(active>=0)!=romBanks)){
            lastSource=getInt(253);active=-1;changeBank(1);
        }
        if(prevKey!=getInt(254)){prevKey=getInt(254);changeBank(-1);}
        if(nextKey!=getInt(255)){nextKey=getInt(255);changeBank(1);}
        if(timeout>0&&(timeout-=samples)<=0)select(number);
        for(int k=0;k<22;k++){
            int v=getInt(169+k);
            if(v==lastKeys[k])continue;
            lastKeys[k]=v;
            int n=getInt(0);
            if((k==10||k==11)&&getBool(303)){enqueue(k==10?31:32);inputPending=true;continue;}
            if(k<10){
                number=number*10+k;timeout=44100;
                if(++digits==(names.size()>1000?4:3))select(number);
            }else if(active>=0){
                const auto& b=library[active];
                int len=b.end-b.first;
                int rel=(n>=b.first&&n<b.end)?n-b.first:0;
                int page=rel/8*8;
                if(k<12)select(b.first+(rel+(k==10?-1:1)+len)%len);
                else if(k<20){
                    int j=page+k-12;
                    if(j<len)select(b.first+j);
                }else if(k==20)select(b.first+(page?page-8:(len-1)/8*8));
                else select(b.first+(page+8>=len?0:page+8));
            }
        }
        patch=getInt(0);
        if(patch!=lastPatch){
            active=location[patch];lastSource=library[active].source;put(253,lastSource);
            lastPatch=patch;requestDisplayUpdate();
        }
        captureEditor();
        put(256,active+1);
        for(int j=0;j<8;j++){
            int row=3000;
            if(active>=0){
                auto& b=library[active];
                row=b.first+(patch-b.first)/8*8+j;
                if(row>=b.end)row=3000;
            }
            put(191+j,row);
        }
        for(int i=199,base=1000;i<=202;i++,base/=10)
            put(i,i==199&&patch<1000?10:patch/base%10);
    }
    void apply(){
        uint8_t buffer[134]{};auto* edit=original?buffer:synth.m.ram+OS_EDIT;
        for(int i=0;i<126;i++)edit[i+8]=(uint8_t)getInt(1+i);
        for(int i=104;i<134;i+=3)if(!edit[i]||!edit[i+2])edit[i]=edit[i+1]=edit[i+2]=0;
        if(original)romEdit(edit);
    }
public:
    CFMatrix():mpc::Plugin(infoForHost()){
        beginBank(0,"CFMatrix Factory");
        for(int n=0;n<100;n++){
            uint8_t bytes[126];os_unpack(MX_PRESET[n],bytes);
            append(MX_PRESET_NAME[n],bytes);
        }
        if(!sounds.empty())for(int b=0;b<8;b++){
            beginBank(4,"Matrix-1000 ROM "+std::to_string(b+2));
            for(int j=0;j<100;j++){
                uint8_t values[126];os_unpack(sounds.data()+8192*b+80*j,values);
                append(banks::patchNames[b*100+j],values);
            }
        }
        addParam(mpc::intParam("patch","Patch",0,int(patches.size())-1,0));
        for(int i=0;i<126;i++)
            addParam(mpc::intParam(("mx"+std::to_string(i+8)).c_str(),field[i].name,field[i].lo,field[i].hi,patches[0][i]));
        auto add=[&](const char* label,int lo,int hi,int def){
            int i=numParams();
            auto id="c"+std::to_string(i);
            if((i>=274&&i<=285)||(i>=438&&i<447))
                addParam(mpc::boolParam(id.c_str(),label,false));
            else addParam(mpc::intParam(id.c_str(),label,lo,hi,def));
        };
        add("Vintage",0,100,25);add("Volume",0,100,75);
        add("Arp",0,1,0);add("Arp Mode",0,4,0);add("Octaves",1,4,1);
        add("Division",0,5,3);add("Gate",10,100,65);add("Latch",0,1,0);
        add("Chord",0,1,0);add("Scale",0,9,0);add("Type",0,9,0);add("Key",0,11,0);
        add("Voicing",0,5,0);add("Sequence",0,1,0);add("Seq Div",0,5,3);add("Seq Gate",10,100,55);
        for(int i=0;i<4;i++){
            auto s="T"+std::to_string(i+1)+" ";
            add((s+"Steps").c_str(),1,32,16);add((s+"Pulses").c_str(),0,32,3+i);
            add((s+"Rotate").c_str(),0,31,0);add((s+"Note").c_str(),0,127,48+i*5);
        }
        for(int k=0;k<10;k++)add(("Graph "+std::to_string(k+1)).c_str(),0,255,0);
        for(int i=0;i<22;i++)add(("Panel Key "+std::to_string(i)).c_str(),0,1,0);
        for(int i=0;i<8;i++)add(("List Row "+std::to_string(i)).c_str(),0,3000,i);
        for(int k=0;k<4;k++)add(("LED "+std::to_string(k)).c_str(),0,10,k?0:10);
        add("Vintage On",0,1,0);add("Res Comp",0,1,1);
        add("DCO Age",0,100,100);add("VCF Age",0,100,100);
        add("Body",0,100,55);add("Drive",0,100,30);
        for(auto& f:effects)add(f.label,f.low,f.high,f.initial);
        add("Collection",0,4,0);add("Prev Bank",0,1,0);add("Next Bank",0,1,0);
        add("Bank Name",0,2100,1);add("OS ROM",0,1,0);add("Patch ROM",0,1,0);
        add("OS Status",0,6,rom.empty()?(images.invalidOS?1:0):2);
        add("ROM Status",0,6,sounds.empty()?(images.invalidPatch?1:0):2);
        for(auto name:{"Dist On","Delay On","Reverb On","Shimmer On","Phaser On","EQ On","Boost On"})add(name,0,1,0);
        add("Reverb Mode",0,2,0);add("Reverb Send",0,127,32);add("Reverb Dry",0,127,127);
        add("Rev Predelay",0,127,5);add("Rev Feedback",0,127,35);add("Shim Send",0,127,40);
        for(int k=0;k<12;k++)add(("SSD key "+std::to_string(k)).c_str(),0,1,0);
        for(int k=0;k<9;k++)add(("SSD line "+std::to_string(k)).c_str(),0,9999,0);
        for(int k=0;k<8;k++)add(("SSD char "+std::to_string(k)).c_str(),32,126,32);
        add("SSD active",0,1,0);
        for(int id:selectors)for(auto suffix:{" prev"," next"})
            add(("Choice "+std::to_string(id)+suffix).c_str(),0,1,0);
        for(auto label:{"Scroll 1x","Scroll 1.5x","Scroll 2x","Scroll 3x"})
            add(label,0,scrollMax,scrollMax/2);
        for(auto key:{"Open","Back","Forward","Drives","CFMatrix","Matrix 1000","Matrix 6","User","ROM"})
            add((std::string("Files ")+key).c_str(),0,1,0);
        add("Selection",0,8,0);
        for(int i=9;i<19;i++)add(("File Info "+std::to_string(i)).c_str(),0,9999,0);
        for(auto name:{"Row Up","Row Down","Library","Import Bank","Favorites","Toggle Favorite"})
            addParam(mpc::boolParam(("c"+std::to_string(numParams())).c_str(),name,false));
        // Keep the first 464 IDs for project compatibility. The old file
        // controls have no actions, including all previous disk writes.
        for(int j=0;j<31;j++){
            auto key=banks::vaultKeys[j];
            addParam(mpc::intParam(key,key,0,j?1:127,j?int(browser.selected[j]):64));
        }
        add("Fav Minus",0,1,0);add("Favorites",0,1,0);add("Fav Plus",0,1,0);
        add("Parts",1,capacity,1);add("Part",1,capacity,1);add("Part Patch",0,100,100);
        for(auto name:{"Step Sequencer","Record","Hold","Crank"})add(name,0,1,0);
        add("Note Value",0,6,2);add("Swing",50,75,50);add("Step Gate",10,100,80);
        add("Direction",0,3,0);add("Pattern",0,15,0);add("Rotate",0,127,0);
        add("Octave",0,6,3);add("Velocity",0,2,0);add("Crank Pos",0,127,0);
        add("Root",0,127,60);add("Clock",0,221,0);add("Seq File",1,99,1);
        for(auto name:{"Save","Load","Rest","Tie","Undo","Clear","Steps"})add(name,0,1,0);
        for(auto name:{"Parts Down","Parts Up","Track Prev","Track Next","Sound Prev","Sound Next"})add(name,0,1,0);
        add("Mute",0,1,0);add("Solo",0,1,0);
        for(auto name:{"Vault Bank","Vault Patch","Vault Page"})add(name,0,127,64);
        add("Patch ROM browser",0,1,0);
        for(int i=0;i<16;i++){
            add("Track Volume",0,100,100);add("Track Mute",0,1,0);add("Track Solo",0,1,0);
        }
        add("Live over Hold",0,1,0);
        for(int i=0;i<16;i++)add("Track meter",0,20,0);
        for(int i=0;i<8;i++)add("Step note",0,1,0);
        add("Chord",0,1,0);
        for(int i=0;i<8;i++)add("Playhead",0,1,0);
        for(int i=0;i<16;i++){
            parts[i].voice=currentVoice();mx_synth_init(&parts[i].engine,nullptr,nullptr);
        }
        refreshCurves();
        for(size_t n=0;n<patches.size();n++){
            std::vector<float> vals{float(n)};
            vals.insert(vals.end(),patches[n].begin(),patches[n].end());
            addProgram(names[n].c_str(),vals);
        }
        for(int j=0;j<31;j++)cacheLine(j,browser.lines[j].c_str());
        mx_synth_init(&synth,nullptr,nullptr);
        reset();
        browser.listen(this,[](void* p){static_cast<CFMatrix*>(p)->idleBrowser();});
    }
    ~CFMatrix() override {browser.stop();}
    bool formatValue(int i,float value,std::string& out) override {
        int n=int(value+.5f);
        if(i==584){out=n?"ON":"OFF";return true;}
        if(i>=601&&i<=609){
            auto pitch=[](int k){char b[12];cf::endlessNoteName(k,b,sizeof b);return std::string(b);};
            int pos=cursorStep.load();
            if(i==609){
                out=pos?"STEP "+std::to_string(pos)+"   ":"READY";
                for(auto& v:chord){int c=v.load();if(c)out+=" "+pitch(c-1);}
            }else{
                int k=i-601,code=pad[k].load();
                out=std::to_string(std::max(0,pos-1)/8*8+k+1)+"  ";
                out+=!code?"–":code==258?"TIE":code==257?"REST":pitch((code-1)%128)+(code>128?"+":"");
            }
            return true;
        }
        if(i>=585)return false;
        if(i>=536){
            out=(i-536)/3>=capacity?"--":(i-536)%3==0?std::to_string(n)+"%":n?"ON":"OFF";
            return true;
        }
        if(i==530||i==531){out=n?"ON":"OFF";return true;}
        if(i>=495){
            if(i==500){
                out=names.at(n==100?0:std::clamp(n,0,99));
                if(n==100&&partName[0].load()){out.clear();for(int j=0;j<8;j++)out+=partName[j].load();}
            }
            else if(i==505)out=cf::kEndlessNoteValues[std::clamp(n,0,6)].name;
            else if(i==508)out=cf::endlessDirectionNames()[std::clamp(n,0,3)];
            else if(i==509)out=cf::kEndlessPatterns[std::clamp(n,0,15)];
            else if(i==511)out=std::to_string(n-3);
            else if(i==512)out=cf::endlessVelModeNames()[std::clamp(n,0,2)];
            else if(i==514){char b[16];cf::endlessNoteName(n,b,sizeof b);out=b;}
            else if(i==515)out=n?std::to_string(n+19):"MPC";
            else if(i==523)out=diskStatus<0?"FILE ERROR":diskStatus==36?"SAVED":std::to_string(lengthDisplay.load())+" STEPS";
            else if(i>=501&&i<=504)out=n?"ON":"OFF";
            else out=std::to_string(n);
            return true;
        }
        if(i==131)--n;
        if(i>=Vault&&i<Vault+31){
            int row=i-Vault;
            out.clear();
            for(auto& c:text[row]){auto ch=c.load();if(!ch)break;out+=char(ch);}
            if(i==Vault+27&&!browser.available())out="VAULT OFFLINE";
            return true;
        }
        if(i==0&&numParams()>303&&getBool(303)){
            out.clear();for(int k=295;k<=302;k++)out+=char(getInt(k));
            return true;
        }
        if(i==256){
            out=n>0&&n<=int(library.size())?library[n-1].title:"EMPTY / ROM OFF";
            return true;
        }
        if(i==259||i==260){
            static const char* status[]={"MISSING","INVALID","READY","BOOTING","ACTIVE","UNZIP","REOPEN"};
            out=status[std::clamp(n,0,6)];return true;
        }
        if(i>=191&&i<199){
            out=n>=0&&n<int(names.size())?std::to_string(n)+"  "+names[n]:"-";return true;
        }
        if(i==0){out=names[n%names.size()];return true;}
        switch(i){
#include "display.h"
        }
        return false;
    }
    void parameterChanged(int i,float v) override {
        if(i==Vault){
            float raw=getNormalised(i);
            float last=scrollValue.exchange(raw);
            if(raw!=last)scrollTicks.fetch_add(raw>last?1:-1);
        }
        if((i>=Vault&&i<498)||(i>=524&&i<=584)||i<=126||(i>=498&&i<=500))inputPending.store(true);
        if(i==Age&&numParams()>203)set(203,v>0.f?1:0);
        if(i==203&&v>.5f&&getInt(Age)==0)set(Age,25);
        if(i==0&&!patches.empty()){
            if(numParams()>303)set(303,0);
            const auto index=size_t(v+.5f)%patches.size();
            const auto& p=patches[index];
            if(numParams()>253)set(253,library[location[index]].source);
            for(int j=0;j<126;j++)set(j+1,p[j]);
        }
    }
    void prepare(double sr,int) override {step=sr>0?44100./sr:1;reset();}
    void reset() override {
        while(navigating.test_and_set())usleep(50);
        syncBrowser();rememberEditor();
        // During host restore the parameter block owns the visible editor.
        // Never replay an earlier track selection over the restored patch.
        focusTrack=std::min(getInt(498),getInt(499))-1;
        auto& restored=parts[focusTrack];
        restored.voice=editor;restored.external=externalEditor;
        restored.preset=getInt(500);
        restored.mute=getBool(530);restored.solo=getBool(531);
        for(int j=0;j<11;j++)restored.knobs[j]=getInt(505+j);
        for(auto& edit:edits)edit.pending=false;
        for(int i=0;i<16;i++){parts[i].seq.setSampleRate(44100./step);parts[i].silence();}
        live=0;
        for(auto& slot:slots)slot.reset();
        pos=0;wet=0;
        gain=get(Level)*.01f;
        synth.body=get(207)*.01f;synth.drive=get(208)*.01f;
        synth.res_comp=get(204);
        synth.vintage=synth.vintage_filter=0;
        startBoard();prevKey=getInt(254);nextKey=getInt(255);
        pf_defaults(&cfg);pf_init(&perf,&cfg,0,send);
        cursor=32;phase=0;playing=false;
        digits=number=timeout=0;
        lastPatch=getInt(0);active=location[lastPatch];
        lastSource=getInt(253);
        if(library[active].source!=lastSource)active=-1;
        for(int k=0;k<int(std::size(keys));k++)keys[k]=getBool(keyId(k));
        for(int k=0;k<22;k++)lastKeys[k]=getInt(169+k);
        navigating.clear();
    }
    void process(mpc::ProcessContext& ctx) override {
        ++audioBlocks;
        dest=&synth;
        if(boot>0)boot-=ctx.numFrames;
        if(settle>0)settle-=ctx.numFrames;
        int oldLive=live;
        navigation(ctx.numFrames);sequence(ctx);
        if(oldLive&&!live){startBoard();dest=&synth;}
        apply();refreshCurves();
        cfg.arp.bpm=std::clamp(int(ctx.transport.tempoValid?ctx.transport.bpm+.5:120),40,240);
        cfg.arp.mode=getInt(Mode);cfg.arp.range=getInt(Range);cfg.arp.div=getInt(Div);
        cfg.arp.gate=getInt(Gate);cfg.arp.latch=getInt(Latch);
        cfg.chord.scale=getInt(Scale);cfg.chord.type=getInt(Type);cfg.chord.key=getInt(Key);
        cfg.chord.voicing=getInt(Voicing);cfg.seq.div=getInt(SeqDiv);cfg.seq.gate=getInt(SeqGate);
        for(int i=0;i<4;i++){
            auto& t=cfg.seq.t[i];int a=Tracks+4*i;
            t.steps=getInt(a);t.pulses=std::min(int(t.steps),getInt(a+1));
            t.rotate=getInt(a+2)%t.steps;t.note=getInt(a+3);
        }
        pf_config(&perf,&cfg);
        if(perf.arp.on!=getInt(Arp))pf_arp(&perf,getInt(Arp));
        if(perf.chord.on!=getInt(Chord))pf_chord(&perf,getInt(Chord));
        bool run=ctx.transport.playing&&getInt(Seq);
        if(run!=playing){pf_seq(&perf,run);playing=run;}
        pf_run(&perf,0);
        int ev=0;
        float vol=get(Level)*.01f,age=getInt(203)?get(Age)*.01f:0.f;
        const float pitch=age*get(205)*.01f,filter=age*get(206)*.01f,comp=get(204);
        const float body=get(207)*.01f,drive=get(208)*.01f;
        for(int i=0;i<ctx.numFrames;i++){
            if(live)dispatch(i);
            while(!live&&ev<ctx.numMidiEvents&&ctx.midi[ev].sampleOffset<=i){
                auto& e=ctx.midi[ev++];
                if(e.isProgramChange()){select(e.data[1]);apply();}
                else if(e.status()<240)pf_midi(&perf,e.status(),e.data[1]&127,e.data[2]&127);
            }
            while(cursor>=32){
                synth.vintage+=(pitch-synth.vintage)*.08f;
                synth.vintage_filter+=(filter-synth.vintage_filter)*.08f;
                synth.res_comp+=(comp-synth.res_comp)*.08f;
                synth.body+=(body-synth.body)*.05f;
                synth.drive+=(drive-synth.drive)*.05f;
                if(pos==128){runEffects();pos=0;}
                if(live){
                    std::fill_n(block,32,0.f);mixParts();
                }else{pf_run(&perf,32);mx_synth_render(&synth,block,32);}
                cursor-=32;
                std::copy_n(block,32,in+pos);pos+=32;
            }
            gain+=(vol-gain)*.002f;
            for(int c=0;c<ctx.numOutputs;c++){
                float y=stereo[c&1][pos-32+cursor]*gain;
                float a=std::fabs(y);
                if(a>.87f&&wet>0)y=std::copysign(.87f+.13f*(a-.87f)/(a-.74f),y);
                ctx.outputs[c][i]=a<1.e-25f?0.f:std::clamp(y,-1.f,1.f);
            }
            phase+=step;int advance=int(phase);cursor+=advance;phase-=advance;
        }
        updateMeters(ctx.numFrames);
        dest=nullptr;
    }
};
MPC_PLUGIN_ENTRY(CFMatrix)
