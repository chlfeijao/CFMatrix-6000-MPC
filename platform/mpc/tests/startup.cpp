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
    auto render=[&](int blocks,int status=0,int velocity=100){
        mpc::MidiEvent e{};e.size=3;e.data[0]=status;e.data[1]=60;e.data[2]=velocity;
        ctx.midi=&e;ctx.numMidiEvents=status?1:0;
        float peak=0;
        while(blocks--){
            a.process(ctx);ctx.numMidiEvents=0;
            for(auto ch:output)for(int i=0;i<128;i++){
                assert(std::isfinite(ch[i]));
                peak=std::max(peak,std::abs(ch[i]));
            }
        }
        return peak;
    };
    assert(render(700)==0);
    for(int i=0;i<100;i++){
        a.setProgram(i);a.reset();
        assert(render(100)==0);
    }
    a.setProgram(0);a.set(209,1);a.reset();
    assert(render(100,0x90,0)==0);
    assert(render(100,0x80)==0);
    assert(render(100,0x90)>0.001f);
    a.reset();
    assert(render(200)==0);
    assert(render(100,0x90)>0.001f);
    a.reset();a.set(140,1);ctx.transport.playing=true;
    assert(render(200)>0.001f);
    std::cout<<"PASS startup, 100 programs, FX, reset, first note and sequencer\n";
}
