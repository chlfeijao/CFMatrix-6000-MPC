#include <memory>
#include "../CFMatrix/src/CFMatrix.cpp"
#include <cassert>
#include <fstream>
#include <filesystem>
#include <iostream>
int main(int argc,char** argv){
    assert(argc==2);
    std::filesystem::current_path(argv[1]);
    for(auto dir:{"Matrix-1000","Matrix-6","User","ROM"})std::filesystem::create_directory(dir);
    std::vector<uint8_t> file{240,16,6,1,0};
    uint8_t p[134]={};os_unpack(MX_PRESET[1],p+8);
    int sum=0;
    for(auto x:p){file.push_back(x&15);file.push_back(x>>4);sum+=x;}
    file.push_back(sum&127);file.push_back(247);
    for(auto path:{"Matrix-1000/one.SYX","Matrix-1000/two.syx","Matrix-6/Six.SYX","User/my.syx","legacy.SYX"})
        std::ofstream(path,std::ios::binary).write((char*)file.data(),file.size());
    std::ofstream("ROM/OS111.bin",std::ios::binary).write(std::string(32768,0).data(),32768);
    std::vector<uint8_t> image(65536);
    for(int k=0;k<8;k++)memcpy(&image[8192*k],MX_PRESET,8000);
    std::ofstream("ROM/PATCH.bin",std::ios::binary).write((char*)image.data(),image.size());
    auto ptr=std::make_unique<CFMatrix>();auto& a=*ptr;
    float left[128],right[128];float* output[]={left,right};
    mpc::ProcessContext ctx{};ctx.numFrames=128;ctx.outputs=output;ctx.numOutputs=2;
    auto step=[&](int i,int v){a.set(i,v);a.process(ctx);};
    step(253,1);assert(a.displayText(256)=="one.SYX");
    step(255,1);assert(a.displayText(256)=="two.syx");
    step(253,2);assert(a.displayText(256)=="Six.SYX");
    step(253,3);assert(a.displayText(256)=="legacy.SYX");
    step(255,0);assert(a.displayText(256)=="my.syx");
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
    waitFor(286,"TEST SSD");
    // Drive from normalized host writes only, with no intervening audio.
    auto idleTap=[&](int id,int label,const char* target){
        a.setNormalised(id,a.getBool(id)?0.f:1.f);
        for(int i=0;i<500;i++){
            if(a.displayText(label).find(target)!=std::string::npos)return;
            usleep(4000);
        }
        std::cerr<<"idle "<<id<<" -> "<<a.displayText(label)<<" expected "<<target<<"\n";assert(false);
    };
    idleTap(274,448,"TAP AGAIN");idleTap(274,286,"Matrix-1000");
    idleTap(444,286,"Six.SYX");
    idleTap(438,449,"PATCH");
    idleTap(439,286,"Six.SYX");
    idleTap(441,286,"TEST SSD");
    idleTap(274,448,"TAP AGAIN");idleTap(274,286,"Matrix-1000");
    std::cout<<"PASS: no audio callbacks during drive, shortcut, Enter, back and repeated touch actions\n";
    std::filesystem::create_directories("A New/Deep");
    memcpy(p,"MY PATCH",8);
    sum=0;
    for(int i=0;i<134;i++){file[5+2*i]=p[i]&15;file[6+2*i]=p[i]>>4;sum+=p[i];}
    file[273]=sum&127;
    for(int i=0;i<10;i++)std::ofstream("A New/Deep/Sound"+std::to_string(i)+".SyX",std::ios::binary).write((char*)file.data(),file.size());
    std::ofstream("A New/Deep/Zbad.mid")<<"invalid";
    click(285);waitFor(286,"A New");
    click(274);waitFor(448,"TAP AGAIN");click(274);waitFor(286,"Deep");
    click(274);waitFor(448,"TAP AGAIN");click(274);waitFor(286,"Sound0");
    // Fractions previously lost to rounding, repeated values and multiple
    // writes inside a single audio block.
    a.setNormalised(434,.5001f);waitFor(448,"2 / 11");
    a.setNormalised(434,.5001f);
    a.setNormalised(434,.5002f);a.setNormalised(434,.5003f);
    waitFor(448,"4 / 11");
    for(int i=0;i<3;i++)step(434,255-i);
    waitFor(448,"1 / 11");
    step(435,257);waitFor(448,"2 / 11");
    step(435,258);waitFor(448,"4 / 11");
    step(436,257);waitFor(448,"6 / 11");
    step(437,257);waitFor(448,"9 / 11");
    step(437,256);waitFor(448,"6 / 11");
    step(436,256);waitFor(448,"4 / 11");
    step(435,257);waitFor(448,"2 / 11");
    step(435,256);waitFor(448,"1 / 11");
    std::cout<<"PASS: sub-step rotary events, host echo, grouped writes and 1x/1.5x/2x/3x in both directions\n";
    // Every wheel event moves one line, even for large host deltas.
    for(int i=1;i<=9;i++){
        step(434,i==1?400:a.getInt(434)+1);
        waitFor(448,std::to_string(i+1)+" / 11");
        assert(a.getInt(447)==std::min(i+1,8));
        assert(a.displayText(286)=="Sound"+std::to_string(std::max(0,i-7))+".SyX");
    }
    step(434,0);waitFor(448,"9 / 11");assert(a.getInt(447)==7);
    step(434,255);waitFor(448,"8 / 11");assert(a.getInt(447)==6);
    click(284);waitFor(286,"Sound8");
    click(276);waitFor(448,"TAP AGAIN");click(276);waitFor(448,"NO MATRIX PATCH");
    click(282);waitFor(286,"Sound8");
    click(283);waitFor(286,"Sound0");
    for(int i=0;i<9;i++)step(434,a.getInt(434)+1);
    step(434,a.getInt(434)-1);
    click(438);waitFor(294,"Sound8.SyX");waitFor(286,"MY PATCH");
    click(439);waitFor(286,"Sound2");
    assert(a.getInt(447)==7);
    click(440);waitFor(294,"Sound8.SyX");
    click(439);waitFor(286,"Sound2");
    click(440);waitFor(294,"Sound8.SyX");
    click(282);waitFor(286,"Sound2");
    click(283);waitFor(286,"Sound0");
    click(284);waitFor(286,"Sound8");
    std::vector<uint8_t> midi={'M','T','h','d',0,0,0,6,0,0,0,1,0,96,'M','T','r','k',0,0,1,26,0,240,130,18};
    midi.insert(midi.end(),file.begin()+1,file.end());midi.insert(midi.end(),{0,255,47,0});
    std::ofstream("User/MIDI.MID",std::ios::binary).write((char*)midi.data(),midi.size());
    click(445);waitFor(286,"MIDI.MID");waitFor(449,"MIDI");
    click(438);waitFor(286,"MY PATCH");
    step(434,a.getInt(434)-1);waitFor(448,"UP");
    click(438);waitFor(286,"MIDI.MID");
    click(446);waitFor(449,"INVALID");waitFor(450,"ROM");
    click(444);waitFor(286,"Six.SYX");
    click(445);waitFor(286,"MIDI.MID");
    click(438);waitFor(286,"MY PATCH");
    std::cout<<"PASS: single-step wheel, edge scrolling, direction reversal, rapid spin + Enter, page, history, shortcuts and SMF0 MID\n";
    click(274);waitFor(0,"MY PATCH");
    assert(a.getInt(303)==1);
    click(274);a.reset();usleep(45000);a.process(ctx);assert(a.displayText(0)=="MY PATCH");
    a.reset();a.process(ctx);assert(a.displayText(0)=="MY PATCH");
    click(461);waitFor(448,"BANK SAVED");
    click(461);waitFor(448,"ALREADY SAVED");
    click(463);waitFor(448,"FAV ADDED");
    std::filesystem::remove("User/MIDI.MID");
    click(460);waitFor(286,"MIDI");waitFor(449,"BANK");
    click(438);waitFor(286,"MY PATCH");
    click(462);waitFor(294,"FAVORITES");waitFor(286,"MY PATCH");
    click(180);assert(!a.getInt(303));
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
    auto reopened=std::make_unique<CFMatrix>();
    auto command=[&](int id,int label,std::string part){
        reopened->set(id,!reopened->getBool(id));
        for(int n=0;n<500;n++){
            reopened->process(ctx);
            if(reopened->displayText(label).find(part)!=std::string::npos)return;
            usleep(4000);
        }
        std::cerr<<id<<" got "<<reopened->displayText(label)<<" expected "<<part<<"\n";assert(false);
    };
    command(460,449,"BANK");command(438,286,"MY PATCH");command(438,0,"MY PATCH");
    command(462,294,"FAVORITES");command(463,448,"FAV REMOVED");
    command(462,448,"NO FAVORITES");
    command(443,286,"one.SYX");command(459,448,"2 / 2");command(458,448,"1 / 2");
    command(461,448,"BANK SAVED");
    std::filesystem::remove("Matrix-1000/one.SYX");
    command(460,287,"one");command(459,448,"2 / 2");command(438,449,"PATCH");
    // Two new patches, only their names differ. Verify immediate recall on scroll.
    std::ofstream duo("User/Duo.syx",std::ios::binary);
    duo.write((char*)file.data(),file.size());
    file[5]=('N'&15);file[273]=(file[273]+1)&127;
    duo.write((char*)file.data(),file.size());duo.close();
    command(445,286,"Duo.syx");command(438,287,"NY PATCH");
    command(459,0,"NY PATCH");command(458,0,"MY PATCH");
    std::cout<<"PASS: immediate patch change in both directions inside a two-patch bank\n";
    std::cout<<"PASS: decoded SYX and MIDI imports, duplicate protection, favorites and loading after source removal and instance recreation\n";
    std::cout<<"PASS: SSD rescan, nested directories, pagination, invalid file, load and "<<std::size(ids)<<" inline selectors\n";
    std::cout<<"PASS: bank selection and wrap, legacy folder, invalid OS rejected, synthetic Patch ROM and Vintage switch\n";
}
