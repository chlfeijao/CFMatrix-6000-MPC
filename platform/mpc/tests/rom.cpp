#include <memory>
#include "../CFMatrix/src/CFMatrix.cpp"
#include <cassert>
#include <iostream>
int main(){
    auto plugin=std::make_unique<CFMatrix>();
    auto& a=*plugin;
    a.prepare(44100,128);
    float left[128],right[128];float* output[]={left,right};
    mpc::ProcessContext ctx{};ctx.numFrames=128;ctx.outputs=output;ctx.numOutputs=2;
    a.process(ctx);assert(a.displayText(259)=="MISSING");
    assert(!rename("test-image","DATA/Roms/Oberheim Matrix 1000 1.11"));
    a.setNormalised(492,1);
    for(int j=0;j<500&&a.displayText(259)!="READY";j++){usleep(4000);}
    assert(a.displayText(259)=="READY");
    std::cout<<"PASS: live rescan, OS 1.11 detected by contents under a nonstandard filename\n";
    a.set(257,1);a.reset();
    mpc::MidiEvent e{};e.size=3;e.data[0]=0x90;e.data[1]=60;e.data[2]=100;
    ctx.midi=&e;
    for(int j=0;j<6;j++){
        float peak=0;
        for(int i=0;i<345;i++){
            ctx.numMidiEvents=(i==0&&(j==3||j==4));
            if(j==4)e.data[0]=0x80;
            a.process(ctx);
            for(float x:left){assert(std::isfinite(x));peak=std::max(peak,std::abs(x));}
        }
        std::cout<<"OS 1.11 "<<a.displayText(259)<<" second "<<j<<" peak "<<peak<<"\n";
        if(j==3)assert(peak>.001f);
    }
}
