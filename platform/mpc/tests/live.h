// Exercise the MIDI stream directly, before the voice allocator.
static void testLive(){
    cf::EndlessSeq seq;
    cf::EndlessSettings s;
    mpc::Transport t{};
    mpc::MidiEvent out[128];
    s.enabled=s.rec=true;
    s.clockBpm=120;
    s.noteValue=2;
    auto key=[&](int note,bool down){
        auto e=down?mpc::MidiEvent::noteOn(0,note,100):mpc::MidiEvent::noteOff(0,note);
        return seq.process(s,t,128,&e,1,out,128);
    };
    key(60,true);key(64,true);
    assert(seq.preview(0).count==2);
    key(60,false);key(64,false);
    assert(seq.length()==1);
    s.rec=false;s.hold=true;
    key(62,true);key(62,false);
    s.overlay=s.monitor=true;
    int count=key(73,true);
    assert(count==1&&out[0].isNoteOn()&&out[0].note()==73);
    count=key(73,false);
    assert(count==1&&out[0].isNoteOff()&&out[0].note()==73);
    int notes=0;
    for(int j=0;j<200;j++){
        int n=seq.process(s,t,128,nullptr,0,out,128);
        for(int k=0;k<n;k++)if(out[k].isNoteOn()){
            assert(out[k].note()==62||out[k].note()==66);notes++;
        }
    }
    assert(notes>=2&&seq.length()==1);
    s.monitor=false;
    assert(key(75,true)==0);
    key(75,false);
    s.monitor=true;
    key(71,true);s.overlay=false;
    count=seq.process(s,t,128,nullptr,0,out,128);
    assert(count>0&&out[0].isNoteOff()&&out[0].note()==71);
    std::cout<<"PASS: HOLD + LIVE preserves loop pitch, monitors only selected track and releases held notes\n";
}
