// SPDX-License-Identifier: GPL-3.0-only
// Included in CFMatrix. Parameter IDs 495..523 extend the 1.0.1 map.
using Voice=std::array<uint8_t,134>;
struct Part {
    cf::EndlessSeq seq;
    mx_synth_t engine{};
    Voice voice{};
    uint8_t knobs[11]={2,50,80,0,0,0,3,0,0,60,0};
    float peak=0;
    int volume=100;
    int preset=100,n=0,next=0;
    mpc::MidiEvent events[1024];
    bool awake=false,mute=false,solo=false,external=false;
    void silence(){
        peak=0;seq.resetPlayback();awake=false;
        mx_machine_init(&engine.m,nullptr,nullptr);
        os_ram_power_on(&engine.m);
        memcpy(engine.m.ram+OS_EDIT,voice.data(),134);
        mx_synth_start(&engine);
    }
};
std::unique_ptr<Part[]> parts{new Part[16]};
int focusTrack=0,live=0;
bool arrows[6]{};
std::atomic<char> partName[9]{};
bool edges[9]{};
std::atomic<int> lengthDisplay{0},diskStatus{0};
Voice currentVoice(){
    Voice v{};
    for(int j=0;j<8;j++){
        int c=getBool(303)?getInt(295+j):j<int(names[getInt(0)].size())?names[getInt(0)][j]:32;
        v[j]=c>=64&&c<=95?c-64:c;
    }
    for(int j=0;j<126;j++)v[8+j]=getInt(1+j);
    return v;
}
using Clock=std::chrono::steady_clock;
struct Edit {Voice voice{};Clock::time_point due{};bool pending=false;};
Edit edits[16];
Voice editor{};
int editorId=0;
bool externalEditor=false;
void rememberEditor(){
    editor=currentVoice();editorId=getInt(0);externalEditor=getBool(303);
}
void showPatch(Part& p){
    if(p.preset<100)put(0,p.preset);
    for(int j=0;j<126;j++){
        int v=field[j].lo<0?int(int8_t(p.voice[j+8])):int(p.voice[j+8]);
        put(j+1,std::clamp(v,field[j].lo,field[j].hi));
    }
    for(int j=0;j<8;j++){int c=p.voice[j];put(295+j,c<32?c+64:c<127?c:32);}
    put(303,p.external);
    rememberEditor();notifyHostParameterChanged(0);requestDisplayUpdate();
}
void captureEditor(){
    auto now=currentVoice();
    bool program=getInt(0)!=editorId||externalEditor!=getBool(303);
    if(now==editor&&!program)return;
    auto& p=parts[focusTrack];
    p.voice=now;
    if(program){
        p.external=getBool(303)||getInt(0)>=100;
        p.preset=p.external?100:getInt(0);put(500,p.preset);
    }else{
        auto& edit=edits[focusTrack];edit.voice=now;edit.pending=true;
        edit.due=Clock::now()+std::chrono::milliseconds(750);
    }
    rememberEditor();
}
void flushEdit(){
    if(browser.pending()||count)return;
    for(int i=0;i<16;i++){
        auto& e=edits[i];
        if(!e.pending||Clock::now()<e.due)continue;
        browser.favorite=e.voice;
        if(browser.request(38))e.pending=false;
        break;
    }
}
void showTrack(){
    auto& p=parts[focusTrack];
    put(530,p.mute);put(531,p.solo);showPatch(p);
    put(499,focusTrack+1);put(500,p.preset);
    for(int j=0;j<11;j++)put(505+j,p.knobs[j]);
}
void packSong(){
    auto& b=browser.song;b.clear();
    b.insert(b.end(),{'C','F','S',3,uint8_t(getInt(498)),uint8_t(focusTrack),uint8_t(getInt(503)),uint8_t(getInt(504))});
    for(int i=0;i<16;i++){
        auto& p=parts[i];
        b.push_back(p.preset);
        b.insert(b.end(),p.voice.begin(),p.voice.end());
        b.insert(b.end(),p.knobs,p.knobs+11);
        p.seq.save(b);
    }
    for(int i=0;i<16;i++)b.push_back(parts[i].mute|(parts[i].solo<<1)|(parts[i].external<<2));
    for(int i=0;i<16;i++)b.push_back(parts[i].volume);
}
bool unpackSong(){
    auto& b=browser.song;
    if(b.size()<8||memcmp(b.data(),"CFS",3)||(b[3]<1||b[3]>3)||!b[4]||b[4]>16||b[5]>=b[4])return false;
    size_t off[16],k=8;
    for(auto& o:off){
        o=k;
        if(k+151>b.size()||b[k]>100||memcmp(b.data()+k+146,"END\1",4)||b[k+150]>128)return false;
        for(int j=0;j<11;j++)if(b[k+135+j]<param(505+j).min||b[k+135+j]>param(505+j).max)return false;
        k+=151+14*b[k+150];
    }
    if(k+(b[3]-1)*16!=b.size())return false;
    for(int i=0;i<16;i++){
        auto& p=parts[i];auto d=b.data()+off[i];
        int flags=b[3]>=2?b[k+i]:(*d==100?4:0);
        p.mute=flags&1;p.solo=flags&2;p.external=flags&4;
        p.volume=b[3]==3?std::min(100,int(b[k+16+i])):100;
        if(i<capacity){put(536+3*i,p.volume);put(537+3*i,p.mute);put(538+3*i,p.solo);}
        p.preset=*d;memcpy(p.voice.data(),d+1,134);memcpy(p.knobs,d+135,11);
        p.silence();p.seq.load(d+146,b.size()-off[i]-146);
    }
    put(498,std::min(int(b[4]),capacity));focusTrack=std::min(int(b[5]),capacity-1);put(502,0);put(503,b[6]);put(504,b[7]);showTrack();
    return true;
}
void arrange(){
    captureEditor();
    for(int i=0;i<capacity;i++){
        auto& p=parts[i];int id=536+i*3;
        p.volume=getInt(id);
        if(i==focusTrack){
            if(getBool(530)!=p.mute)put(id+1,getBool(530));
            if(getBool(531)!=p.solo)put(id+2,getBool(531));
        }
        p.mute=getBool(id+1);p.solo=getBool(id+2);
        if(i==focusTrack){put(530,p.mute);put(531,p.solo);}
    }
    for(int j=0;j<11;j++)parts[focusTrack].knobs[j]=getInt(505+j);
    for(int j=0;j<6;j++){
        bool v=getBool(524+j);
        if(arrows[j]==v)continue;
        arrows[j]=v;
        int id=498+j/2,hi=id==499?getInt(498):int(param(id).max),lo=int(param(id).min);
        int n=getInt(id)+(j%2?1:-1);
        put(id,n>hi?lo:n<lo?hi:n);
    }
    int t=std::min(getInt(499),getInt(498))-1;
    if(t!=focusTrack||getInt(499)!=t+1){focusTrack=t;showTrack();}
    auto& p=parts[t];
    for(int j=0;j<11;j++)p.knobs[j]=getInt(505+j);
    int choice=getInt(500);
    if(p.preset!=choice){
        p.preset=choice;
        if(choice==100){p.voice=currentVoice();p.external=true;}
        else{
            p.external=false;
            for(int j=0;j<126;j++)p.voice[8+j]=uint8_t(int(patches[choice][j]));
            for(int j=0;j<8;j++)p.voice[j]=j<int(names[choice].size())?(names[choice][j]>=64&&names[choice][j]<=95?names[choice][j]-64:names[choice][j]):32;
        }
        showPatch(p);
    }
}
void sequence(mpc::ProcessContext& ctx){
    bool tap[4];
    for(int j=0;j<4;j++){
        bool v=getBool(519+j);tap[j]=v!=edges[5+j];edges[5+j]=v;
        if(tap[j])diskStatus=0;
    }
    for(int j=0;j<8;j++){
        auto c=parts[focusTrack].voice[j];partName[j]=c<32?c+64:c<127?c:32;
    }
    int tracks=getBool(501)?getInt(498):0;
    for(int i=tracks;i<live;i++)parts[i].silence();
    live=tracks;
    for(int i=0;i<16;i++){
        auto& p=parts[i];auto a=p.knobs;
        bool selected=i==focusTrack;
        cf::EndlessSettings s;
        s.enabled=i<live;s.rec=s.enabled&&selected&&getBool(502);
        s.hold=getBool(503);s.crank=getBool(504);
        s.overlay=s.enabled&&s.hold&&getBool(584)&&!getBool(502);
        s.monitor=s.overlay&&selected;
        s.noteValue=a[0];s.swing=a[1]*.01f;s.gate=a[2]*.01f;s.direction=a[3];s.pattern=a[4];
        s.rotate=a[5];s.octave=int(a[6])-3;s.velMode=a[7];s.crankPos=a[8];s.root=a[9];s.clockBpm=a[10]?a[10]+19:0;
        s.addRest=selected&&tap[0];s.addTie=selected&&tap[1];s.undo=selected&&tap[2];s.clear=selected&&tap[3];
        bool feed=s.enabled&&(selected||(!getBool(502)&&p.seq.length()>0));
        p.next=0;
        p.n=p.seq.process(s,ctx.transport,ctx.numFrames,ctx.midi,feed?ctx.numMidiEvents:0,p.events,1024);
        if(selected)showSteps(p.seq);
        if(selected&&lengthDisplay.exchange(p.seq.length())!=p.seq.length()){diskStatus=0;requestDisplayUpdate();}
        if(s.enabled){
            auto edit=p.engine.m.ram+OS_EDIT;
            memcpy(edit,p.voice.data(),134);
            for(int j=0;j<126;j++){
                int v=field[j].lo<0?int(int8_t(edit[j+8])):edit[j+8];
                edit[j+8]=uint8_t(std::clamp(v,field[j].lo,field[j].hi));
            }
        }
    }
}
void dispatch(int sample){
    for(int i=0;i<live;i++){
        auto& p=parts[i];
        while(p.next<p.n&&p.events[p.next].sampleOffset<=sample){
            auto& e=p.events[p.next++];
            if(e.isNoteOn())p.awake=true;
            if(e.status()<240&&!e.isProgramChange()){dest=&p.engine;send(e.status(),e.data[1],e.data[2]);}
        }
    }
    dest=&synth;
}
void mixParts(){
    bool solo=false;
    for(int i=0;i<live;i++)solo|=parts[i].solo;
    for(int i=0;i<live;i++){
        auto& p=parts[i];if(!p.awake)continue;
        auto& e=p.engine;
        e.vintage=synth.vintage;e.vintage_filter=synth.vintage_filter;
        e.body=synth.body;e.drive=synth.drive;e.res_comp=synth.res_comp;
        float tmp[32];mx_synth_render(&e,tmp,32);
        if(p.mute||(solo&&!p.solo))continue;
        const float gain=p.volume*.01f, scale=gain/std::sqrt(float(live));
        for(int j=0;j<32;j++){
            p.peak=std::max(p.peak,std::fabs(tmp[j]*gain));
            block[j]+=tmp[j]*scale;
        }
    }
}

// UI snapshots, never read the mutable sequencer from the display thread.
std::atomic<int> pad[8]{}, chord[6]{}, cursorStep{0};
int meterTime=0;
void showSteps(const cf::EndlessSeq& seq){
    int pos=seq.cursor(),base=std::max(0,pos)/8*8;
    bool changed=cursorStep.exchange(pos+1)!=pos+1;
    for(int j=0;j<8;j++){
        int index=base+j;
        auto st=seq.preview(index);
        int code=st.count?1+st.note[0]+(st.count>1?128:0):
            index>=seq.length()?0:st.type==cf::EndlessSeq::kStepTie?258:257;
        changed|=pad[j].exchange(code)!=code;
        if(index==std::max(pos,0))for(int k=0;k<6;k++){
            int n=k<st.count?1+st.note[k]:0;
            changed|=chord[k].exchange(n)!=n;
        }
        int led=index==pos&&(seq.isRunning()||(getBool(501)&&getBool(502)));
        if(getInt(610+j)!=led){set(610+j,led);changed=true;}
    }
    if(changed)requestDisplayUpdate();
}
void updateMeters(int frames){
    meterTime+=frames;
    if(meterTime<2205)return;
    meterTime=0;
    bool changed=false;
    for(int i=0;i<capacity;i++){
        auto& p=parts[i];
        int level=p.peak>0.001f?std::clamp(20+int(std::floor(20.f*std::log10(p.peak)/3.f)),1,20):0;
        p.peak=0;
        int now=getInt(585+i);
        level=std::max(level,now-2);
        if(level!=now){set(585+i,level);changed=true;}
    }
    if(changed)requestDisplayUpdate();
}
