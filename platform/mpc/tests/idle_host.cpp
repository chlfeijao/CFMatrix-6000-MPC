// SPDX-License-Identifier: GPL-3.0-only
// Exercise the built VST binary from a host that has not requested audio.
#include "mpc_vst2_abi.h"
#include <cassert>
#include <dlfcn.h>
#include <iostream>
#include <unistd.h>
#include <atomic>
#include <string>
std::atomic<int> notifications{0};
VstIntPtr callback(AEffect*,VstInt32 op,VstInt32,VstIntPtr,void*,float){
    if(op==audioMasterAutomate)notifications++;
    return op==audioMasterVersion?2400:0;
}
int main(int argc,char** argv){
    assert(argc==2);
    auto handle=dlopen(argv[1],RTLD_NOW);
    if(!handle){std::cerr<<dlerror()<<"\n";return 1;}
    auto create=(AEffect*(*)(audioMasterCallback))dlsym(handle,"VSTPluginMain");
    assert(create);
    auto e=create(callback);
    e->dispatcher(e,effOpen,0,0,nullptr,0);
    auto wait=[&](int param,std::string expected){
        char value[256]={};
        for(int i=0;i<500;i++){
            e->dispatcher(e,effGetParamDisplay,param,0,value,0);
            if(std::string(value)==expected)return;
            usleep(4000);
        }
        std::cerr<<param<<" expected "<<expected<<" received "<<value<<"\n";assert(false);
    };
    auto tap=[&](int id){e->setParameter(e,id,1-e->getParameter(e,id));};
    wait(286,"MPC-SSD");wait(259,"READY");
    void* chunk=nullptr;
    auto size=e->dispatcher(e,effGetChunk,0,0,&chunk,0);
    assert(size>0&&chunk);
    assert(e->dispatcher(e,effSetChunk,0,size,chunk,0));
    usleep(100000);
    tap(274);wait(448,"TAP AGAIN TO OPEN");tap(274);wait(286,"CFMatrix");
    tap(438);wait(286,"Matrix-1000");
    tap(446);wait(286,"OS111.bin");wait(449,"OS 1.11");
    tap(441);wait(286,"MPC-SSD");
    assert(notifications>0);
    e->dispatcher(e,effClose,0,0,nullptr,0);
    dlclose(handle);
    std::cout<<"PASS: native VST binary, SSD, OS111.bin READY, repeated UI input and host redraws before first audio block\n";
}
