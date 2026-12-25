// SPDX-License-Identifier: GPL-3.0-only
#define CFM_TEST_MOUNTS "."
#include "../CFMatrix/src/banks.h"
#include <filesystem>
#include <cassert>
#include <fstream>
#include <iostream>
namespace fs=std::filesystem;
int main(int argc,char** argv){
    assert(argc==2);
    fs::current_path(argv[1]);
    for(auto name:{"run/media/musician/SSD/CFMatrix/Matrix-1000","mnt/usb/Volume A/cfmatrix/matrix-6",
                   "other/VST2 Plugins/Plugin","other/CFMatrix/User","media/MPC/CFMatrix/rOms",
                   "run/media/USB/cfMatrix/Roms","external/MySSD/CFMatrix/Roms","proc/self"})fs::create_directories(name);
    std::ofstream("proc/self/mounts")<<"/dev/sdb1 /external/MySSD exfat rw 0 0\n/dev/test /mnt/usb/Volume\\040A ext4 rw 0 0\n";
    banks::Bytes f{240,16,6,1,42};f.resize(274);f.push_back(247);
    for(auto path:{"run/media/musician/SSD/CFMatrix/Matrix-1000/Bank.SYX",
                   "mnt/usb/Volume A/cfmatrix/matrix-6/Bank.sYx","other/CFMatrix/User/Bank.syx"})
        std::ofstream(path,std::ios::binary).write((char*)f.data(),f.size());
    std::ofstream("run/media/USB/cfMatrix/Roms/TEST.ZIP")<<"test";
    std::ofstream("media/MPC/CFMatrix/rOms/Patch.ROM")<<"wrong";
    banks::Storage storage("./other/VST2 Plugins/Plugin/");
    assert(storage.folders.size()==6);
    banks::Images images(storage);
    assert(images.invalidPatch&&images.zip);
    int counts[4]={};
    banks::scan(storage,[&](int src,std::string,int n,unsigned char*){assert(n==42);counts[src]++;});
    assert(counts[1]==1&&counts[2]==1&&counts[3]==1);
    std::cout<<"PASS: plugin drive, /media, nested /run/media, /mnt with escaped space, mixed-case folders, three collections, ROM diagnostics\n";
}
