#include <memory>
#include <map>
#include "../CFMatrix/src/CFMatrix.cpp"
#include <cassert>
#include <fstream>
#include <filesystem>
#include <iostream>
#include "live.h"
int main(int argc,char** argv){
    testLive();
    assert(argc==2);
    std::filesystem::current_path(argv[1]);
    std::filesystem::create_directories("DATA/Roms");
    for(auto dir:{"Matrix-1000","Matrix-6","User","ROM"})std::filesystem::create_directory(dir);
    std::vector<uint8_t> file{240,16,6,1,0};
    uint8_t p[134]={};os_unpack(MX_PRESET[1],p+8);
    int sum=0;
    for(auto x:p){file.push_back(x&15);file.push_back(x>>4);sum+=x;}
    file.push_back(sum&127);file.push_back(247);
    for(auto path:{"Matrix-1000/one.SYX","Matrix-1000/two.syx","Matrix-6/Six.SYX","User/my.syx","legacy.SYX"})
        std::ofstream(path,std::ios::binary).write((char*)file.data(),file.size());
    std::ofstream("DATA/Roms/OS111.bin",std::ios::binary).write(std::string(32768,0).data(),32768);
    std::vector<uint8_t> image(65536);
    for(int k=0;k<8;k++)memcpy(&image[8192*k],MX_PRESET,8000);
    std::ofstream("DATA/Roms/PATCH.bin",std::ios::binary).write((char*)image.data(),image.size());
    setenv("MPC_PLUGIN_FOLDER",argv[1],1);
    namespace fs=std::filesystem;
    fs::create_directories("DATA/.Hidden");
    for(int i=1;i<=12;i++){
        auto bank="DATA/Bank"+std::to_string(i);
        fs::create_directories(bank);
        for(int j=1;j<=(i==1?12:1);j++)
            std::ofstream(bank+"/Pad"+std::to_string(j)+".SyX",std::ios::binary).write((char*)file.data(),file.size());
    }
    std::ofstream("DATA/Bank2/bad.mid")<<"invalid";
    std::vector<uint8_t> midi={'M','T','h','d',0,0,0,6,0,0,0,1,0,96,'M','T','r','k',0,0,1,26,0,240,130,18};
    midi.insert(midi.end(),file.begin()+1,file.end());midi.insert(midi.end(),{0,255,47,0});
    std::ofstream("DATA/Bank2/Real.MID",std::ios::binary).write((char*)midi.data(),midi.size());
    auto named=[&](const char* name){
        int sum=0;
        memcpy(p,name,8);
        for(int i=0;i<134;i++){file[5+i*2]=p[i]&15;file[6+i*2]=p[i]>>4;sum+=p[i];}
        file[273]=sum&127;return file;
    };
    {
        std::ofstream duo("DATA/Bank1/Pad2.SyX",std::ios::binary);
        for(auto name:{"MY PATCH","NY PATCH"}){auto data=named(name);duo.write((char*)data.data(),data.size());}
    }
    auto snapshot=[](){
        std::map<std::string,std::string> data;
        for(auto& f:fs::recursive_directory_iterator("DATA"))
            if(f.is_regular_file()){std::ifstream in(f.path(),std::ios::binary);data[f.path()]=std::string(std::istreambuf_iterator<char>(in),{});}
        return data;
    };
    auto before=snapshot();
    auto ptr=std::make_unique<CFMatrix>();auto& a=*ptr;
    float left[128],right[128];float* output[]={left,right};
    mpc::ProcessContext ctx{};ctx.numFrames=128;ctx.outputs=output;ctx.numOutputs=2;
    auto step=[&](int i,int v){a.set(i,v);a.process(ctx);};
    step(257,1);assert(a.displayText(259)=="INVALID"&&!a.getInt(257));
    step(253,4);assert(a.getInt(256)==0);
    step(258,1);assert(a.displayText(256)=="Matrix-1000 ROM 2");
    step(254,1);assert(a.displayText(256)=="Matrix-1000 ROM 9");
    step(258,0);assert(a.getInt(0)==0);
    step(203,1);assert(a.getInt(127)==25);
    step(127,87);step(203,0);step(203,1);assert(a.getInt(127)==87);
    auto click=[&](int id){step(id,!a.getInt(id));};
    auto waitFor=[&](int id,std::string part){
        for(int i=0;i<500;i++){
            a.process(ctx);
            if(a.displayText(id).find(part)!=std::string::npos)return;
            usleep(4000);
        }
        std::cerr<<id<<" expected "<<part<<" got "<<a.displayText(id)<<"\n";assert(false);
    };
    waitFor(466,"01 / 12");waitFor(479,"Pad2");
    click(479);waitFor(0,"MY PATCH");
    click(180);waitFor(0,"NY PATCH");click(179);waitFor(0,"MY PATCH");
    click(494);waitFor(477,"12 / 12");waitFor(490,"02/02");
    click(493);waitFor(477,"02 / 12");
    click(479);waitFor(0,"MY PATCH");
    click(468);waitFor(466,"02 / 12");waitFor(477,"01 / 03");
    assert(a.displayText(0)=="MY PATCH");
    click(478);waitFor(491,"Erro");assert(a.displayText(0)=="MY PATCH");
    click(480);waitFor(491,"Real.MID");assert(a.displayText(0)!="MY PATCH");
    click(465);waitFor(465,"0");step(464,65);waitFor(466,"03 / 12");
    click(494);waitFor(466,"12 / 12");
    click(488);waitFor(466,"11 / 12");
    click(489);waitFor(466,"12 / 12");
    assert(snapshot()==before);
    std::ofstream("DATA/Test.syx",std::ios::binary).write((char*)file.data(),file.size());
    click(492);waitFor(466," / 13");
    click(497);waitFor(491,"FAV + OK");
    click(496);waitFor(491,"Favorites");waitFor(477,"01 / 01");
    click(478);waitFor(491,".SYX");
    click(495);waitFor(491,"FAV - OK");
    assert(fs::is_empty("DATA/Favorites"));
    step(498,16);step(501,1);step(502,1);
    auto note=[&](bool on){
        auto e=on?mpc::MidiEvent::noteOn(0,60,100):mpc::MidiEvent::noteOff(0,60);
        ctx.midi=&e;ctx.numMidiEvents=1;a.process(ctx);ctx.numMidiEvents=0;ctx.midi=nullptr;
    };
    for(int i=1;i<=16;i++){
        step(499,i);step(500,i-1);note(true);note(false);
        assert(a.displayText(523)=="1 STEPS");
        assert(a.displayText(601)=="1  C3"&&a.displayText(609).find("C3")!=std::string::npos);
    }
    step(499,1);step(530,1);step(2,31);step(505,4);
    step(499,2);assert(!a.getBool(530));step(531,1);step(2,9);
    step(499,1);assert(a.getBool(530)&&!a.getBool(531)&&a.getInt(2)==31&&a.getInt(505)==4);
    step(499,2);assert(a.getBool(531)&&a.getInt(2)==9&&a.getInt(505)==2);
    waitFor(491,"USER / SAVED");
    for(int j=0;j<300&&std::distance(fs::directory_iterator("DATA/USER"),fs::directory_iterator{})<2;j++){a.process(ctx);usleep(4000);}
    int saved=0;
    for(auto& f:fs::directory_iterator("DATA/USER")){
        std::ifstream stream(f.path(),std::ios::binary);banks::Bytes raw(275);uint8_t v[134];
        stream.read((char*)raw.data(),275);assert(stream&&banks::decode(raw,v));
        if(v[9]==31||v[9]==9)saved++;
    }
    assert(saved==2);
    step(502,0);step(530,1);a.reset();note(true);
    for(int i=0;i<64;i++){a.process(ctx);for(float f:left)assert(std::abs(f)<1e-6);}
    note(false);step(530,0);
    std::cout<<"PASS: mute and solo audio isolation, separate panel edits, timing and USER SYX files\n";
    step(502,0);click(517);waitFor(523,"SAVED");
    click(522);step(531,0);waitFor(523,"0 STEPS");click(518);waitFor(523,"1 STEPS");assert(a.getBool(531));
    for(int i=1;i<=16;i++){step(499,i);assert(a.getInt(500)==i-1);}
    note(true);float peak=0;int meter=0;
    for(int i=0;i<100;i++){a.process(ctx);meter=std::max(meter,a.getInt(586));assert(a.getInt(585)==0);for(float f:left){assert(std::isfinite(f));peak=std::max(peak,std::abs(f));}}
    assert(peak>0.0001f&&meter>0);note(false);step(501,0);
    std::cout<<"PASS: favorite SYX roundtrip, 16 parts, record, save, clear, load and nonzero output\n";
    std::cout<<"PASS: natural sort, both lists, focus, page, encoder, invalid file, SYX/MID, multi-program, refresh and unchanged source files\n";
    const int ids[]={
#include "../CFMatrix/src/selectors.h"
    };
    for(int k=0;k<int(std::size(ids));k++){
        int id=ids[k],lo=a.param(id).min,hi=a.param(id).max;
        step(id,lo);click(304+2*k);assert(a.getInt(id)==hi);
        for(int n=lo;n<=hi;n++){
            click(305+2*k);assert(a.getInt(id)==n);assert(!a.displayText(id).empty());
            if(id==131)assert(a.displayText(id)==std::to_string(n));
        }
    }
    std::cout<<"PASS: 65 inline selectors, Vintage and optional ROM switches\n";
}
