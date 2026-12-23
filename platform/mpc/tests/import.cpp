// SPDX-License-Identifier: GPL-3.0-only
#include "../CFMatrix/src/banks.h"
#include <cassert>
#include <iostream>
#include <fstream>
using namespace banks;
static Bytes chunk(const char* name,Bytes payload){
    Bytes c(name,name+4);
    for(int shift:{24,16,8,0})c.push_back((payload.size()>>shift)&255);
    c.insert(c.end(),payload.begin(),payload.end());return c;
}
static int count(const Bytes& b,bool test=true){
    int n=0;
    parse(b,[&](const Bytes& f){unsigned char p[134];if(decode(f,p)){
        n++;if(test)for(int i=0;i<134;i++)assert(p[i]==(i*17&255));
    }});
    return n;
}
int main(int argc,char** argv){
    Bytes f={240,16,6,1,4};
    int sum=0;
    for(int i=0;i<134;i++){
        int a=i*17&255;sum+=a;f.push_back(a&15);f.push_back(a>>4);
    }
    f.push_back(sum&127);f.push_back(247);
    assert(count(f)==1);
    Bytes bank;
    for(int i=0;i<100;i++)bank.insert(bank.end(),f.begin(),f.end());
    assert(count(bank)==100);
    Bytes mid=chunk("MThd",{0,1,0,2,0,96}),tr=chunk("MTrk",{0,255,47,0});
    mid.insert(mid.end(),tr.begin(),tr.end());
    Bytes ev={0,240,100};
    ev.insert(ev.end(),f.begin()+1,f.begin()+101);
    ev.insert(ev.end(),{0,247,129,46});
    ev.insert(ev.end(),f.begin()+101,f.end());
    ev.insert(ev.end(),{0,255,47,0});tr=chunk("MTrk",ev);
    mid.insert(mid.end(),tr.begin(),tr.end());
    assert(count(mid)==1);mid.pop_back();assert(!count(mid));
    for(int i:{273,2,7}){auto bad=f;bad[i]^=32;assert(!count(bad));}
    std::cout<<"PASS: single, 100-program bank, SMF1 continued SysEx, truncation, checksum, nibble, family\n";
    for(int i=1;i<argc;i++){
        std::ifstream in(argv[i],std::ios::binary);
        Bytes b(std::istreambuf_iterator<char>(in),{});
        std::string name=argv[i];std::cout<<name.substr(name.rfind('/')+1)<<" valid patches: "<<count(b,false)<<"\n";
    }
}
