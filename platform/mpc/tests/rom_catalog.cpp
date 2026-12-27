#include <memory>
#include "../CFMatrix/src/CFMatrix.cpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
int main(int argc,char** argv){
    namespace fs=std::filesystem;
    auto dir=fs::absolute(argv[1]);
    auto rom=dir/"DATA/Roms/228552035-Oberheim-Matrix-1000-Presets-1C.BIN";
    fs::create_directories(rom.parent_path());
    if(argc>2)fs::copy_file(argv[2],rom);
    else{
        rom=dir/"DATA/Roms/PATCH.bin";
        std::ofstream f(rom,std::ios::binary);
        for(int j=0;j<8;j++){f.write((char*)MX_PRESET,8000);f.write(std::string(192,0).data(),192);}
    }
    setenv("MPC_PLUGIN_FOLDER",dir.c_str(),1);
    auto instance=std::make_unique<CFMatrix>();
    auto& a=*instance;a.prepare(44100,128);
    a.set(498,16);a.set(499,16);
#ifdef CFM_GEN1_TEST
    assert(a.getInt(498)==4&&a.getInt(499)==4);
#else
    assert(a.getInt(498)==16&&a.getInt(499)==16);
#endif
    float l[128],r[128];float* out[]={l,r};mpc::ProcessContext ctx{};
    ctx.numFrames=128;ctx.outputs=out;ctx.numOutputs=2;
    auto tap=[&](int key){a.set(key,!a.getBool(key));a.process(ctx);for(int z=0;z<4;z++){usleep(2000);a.process(ctx);}};
    auto wait=[&](int key,std::string label){
        for(int k=0;k<400;k++){
            a.process(ctx);if(a.displayText(key)==label)return;
            usleep(2000);
        }
        std::cerr<<key<<" expected "<<label<<" got "<<a.displayText(key)<<"\n";abort();
    };
    tap(535);wait(466,"01 / 08");
    for(int i=0;i<8;i++){
        tap(467+i);wait(478,std::to_string(200+i*100)+"   "+banks::patchNames[i*100]);
        tap(465);wait(465,"1");
        for(int p=0;p<10;p++){
            if(p)tap(494);
            for(int j=0;j<10;j++){
                int n=i*100+p*10+j;
                wait(478+j,std::to_string(n+200)+"   "+banks::patchNames[n]);
                uint8_t vals[126];std::ifstream f(rom,std::ios::binary);uint8_t record[80];
                f.seekg(i*8192+(p*10+j)*80);f.read((char*)record,80);assert(f);os_unpack(record,vals);
                tap(478+j);usleep(6000);a.process(ctx);wait(491,"PATCH ROM / "+std::to_string(n+200)+" "+banks::patchNames[n]);
                for(int q=0;q<126;q++){
                    auto& def=a.param(q+1);int v=def.min<0?int(int8_t(vals[q])):vals[q];
                    if(a.getInt(q+1)!=std::clamp(v,int(def.min),int(def.max))){std::cerr<<n<<" param "<<q+1<<" got "<<a.getInt(q+1)<<" raw "<<v<<"\n";abort();}
                }
            }
        }
    }
    tap(492);wait(466,"00 / 00");
    std::cout<<"PASS: ROM 200-999, 800 names and 100800 parameter checks, tracks "<<a.getInt(498)<<"\n";
}
