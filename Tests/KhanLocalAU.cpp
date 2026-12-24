// macOS only. Load this exact AU in the current process without installing it.
#include <AudioToolbox/AudioToolbox.h>
#include <AudioUnit/AudioUnit.h>
#include <dlfcn.h>
#include <vector>
#include <cmath>
#include <cstdio>
#include <cstdlib>
static void require(OSStatus s,const char *label){
    if(s){std::fprintf(stderr,"%s: %d\n",label,int(s));std::exit(2);}
}
static OSStatus probe(void*,AudioUnitRenderActionFlags*,const AudioTimeStamp *t,UInt32,UInt32 count,AudioBufferList* dst){
    for(UInt32 c=0;c<dst->mNumberBuffers;++c){
        auto* p=static_cast<float*>(dst->mBuffers[c].mData);
        if(!p)return -1;
        for(UInt32 n=0;n<count;++n)p[n]=float(.29*std::sin((t->mSampleTime+n)*.174));
    }
    return noErr;
}
int main(int argc,char** argv){
    if(argc!=2)return 1;
    auto* handle=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!handle){std::fprintf(stderr,"%s\n",dlerror());return 2;}
    auto make=reinterpret_cast<AudioComponentFactoryFunction>(dlsym(handle,"MEGATUBULASAUFactory"));
    if(!make)return 3;
    AudioComponentDescription test{'aufx','KQ04','PxRc',0,0};
    auto component=AudioComponentRegister(&test,CFSTR("Pixel Records: Khan test"),0x400,make);
    if(!component)return 4;
    AudioUnit u=nullptr;require(AudioComponentInstanceNew(component,&u),"instance");
    const auto global=kAudioUnitScope_Global;
    AudioStreamBasicDescription fmt{48000,kAudioFormatLinearPCM,kAudioFormatFlagsNativeFloatPacked|kAudioFormatFlagIsNonInterleaved,4,1,4,2,32,0};
    for(auto scope:{kAudioUnitScope_Input,kAudioUnitScope_Output})require(AudioUnitSetProperty(u,kAudioUnitProperty_StreamFormat,scope,0,&fmt,sizeof fmt),"format");
    AURenderCallbackStruct cb{probe,nullptr};
    require(AudioUnitSetProperty(u,kAudioUnitProperty_SetRenderCallback,kAudioUnitScope_Input,0,&cb,sizeof cb),"probe");
    require(AudioUnitInitialize(u),"init");
    CFArrayRef programs=nullptr;
    UInt32 bytes=sizeof programs;require(AudioUnitGetProperty(u,kAudioUnitProperty_FactoryPresets,global,0,&programs,&bytes),"factory list");
    auto n=CFArrayGetCount(programs);
    require(AudioUnitGetPropertyInfo(u,kAudioUnitProperty_ParameterList,global,0,&bytes,nullptr),"parameter count");
    std::printf("%ld programs, %zu parameters\n",long(n),bytes/sizeof(AudioUnitParameterID));
    if(n!=8||bytes<29*sizeof(AudioUnitParameterID))return 5;
    constexpr int frames=256;
    struct Stereo {UInt32 num=2;AudioBuffer buffers[2];} data;
    float samples[2][frames]{};
    for(int c=0;c<2;++c)data.buffers[c]={1,frames*4,samples[c]};
    double prior=0;
    for(int i=0;i<n;++i){
        auto* preset=static_cast<const AUPreset*>(CFArrayGetValueAtIndex(programs,i));
        require(AudioUnitSetProperty(u,kAudioUnitProperty_PresentPreset,global,0,preset,sizeof(AUPreset)),"preset");
        char name[256]{};if(!CFStringGetCString(preset->presetName,name,sizeof name,kCFStringEncodingUTF8))return 6;
        double power=0;
        for(int j=0;j<90;++j){
            AudioTimeStamp stamp{};stamp.mFlags=kAudioTimeStampSampleTimeValid;stamp.mSampleTime=(90*i+j)*frames;
            AudioUnitRenderActionFlags flags=0;
            require(AudioUnitRender(u,&flags,&stamp,0,frames,reinterpret_cast<AudioBufferList*>(&data)),"render");
            for(auto& channel:samples)for(float x:channel)power+=x*x;
        }
        const double rms=std::sqrt(power/(180*frames));
        std::printf("%s: %.6f RMS\n",name,rms);
        if(!std::isfinite(rms)||rms<.001||rms>2.||std::abs(rms-prior)<1.e-6)return 7;
        prior=rms;
    }
    CFRelease(programs);AudioUnitUninitialize(u);AudioComponentInstanceDispose(u);
    return 0;
}
