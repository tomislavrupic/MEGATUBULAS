#pragma once
#include "../Source/Editor.h"
#include <fstream>
#include <iostream>

// Native, deterministic off-line demonstration. Both sources must be supplied
// recordings. Each frame reads the processor meters from that exact audio block.
class KhanFilm {
    static constexpr int fs=48000,stride=1600,side=1320;
    struct Cut { int frames; const char *tag,*title,*line; bool bass,dry,pair;
                 float drive,tone,heat,beyond; };
    static constexpr Cut cut[]={
        {54,"","","",false,false,true,76,57,79,63},
        {54,"01   /   GUITAR","Dry guitar","One take. Same pick attack.",false,true,false,42,54,76,0},
        {54,"02   /   GUITAR","Diodes only","Listen to the edge of the chord.",false,false,false,42,54,76,0},
        {54,"03   /   GUITAR","Two 12AX7 stages","Same drive. Both valves in.",false,false,true,42,54,76,0},
        {54,"04   /   GUITAR","Beyond","An inverted second path brings out even harmonics.",false,false,true,42,54,76,93},
        {69,"01   /   BASS","Dry bass","Now listen to the low end.",true,true,false,78,50,73,0},
        {69,"02   /   BASS","Valves on","A little clean signal underneath.",true,false,true,78,50,73,0},
        {139,"03   /   BASS","Turn up the heat","Watch the grid lights as the valves work harder.",true,false,true,78,50,23,0},
        {54,"","","",false,false,true,76,57,79,63}};
    MicroProcessor processor;
    std::unique_ptr<MicroEditor> editor;
    juce::Image poster;
    juce::AudioBuffer<float> guitar,bass;
    std::array<float,side> trace{};
    const juce::Colour mint{0xff75eebb},cream{0xfffaebc8},amber{0xffffb463};
    float energy=0;
    bool read(juce::File source,juce::AudioBuffer<float>& dest,int minSamples){
        juce::AudioFormatManager m;m.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r(m.createReaderFor(source));
        if(!r||r->sampleRate!=fs||r->lengthInSamples<minSamples||r->lengthInSamples>10*fs||r->numChannels!=2)return false;
        dest.setSize(2,int(r->lengthInSamples));return r->read(&dest,0,dest.getNumSamples(),0,true,true);
    }
    void set(const char* key,float value){
        auto* p=processor.state.getParameter(key);
        p->setValueNotifyingHost(p->convertTo0to1(value));
    }
    void paint(juce::Graphics& g,int scene,int index,juce::AudioBuffer<float>& buffer){
        const auto& c=cut[scene];const float pos=float(index)/float(c.frames-1);
        using R=juce::Rectangle<float>;
        auto type=[&](juce::String s,R area,float height,juce::Colour col,bool serif=false,juce::Justification align=juce::Justification::centred){
            const auto family=serif?juce::Font::getDefaultSerifFontName():juce::Font::getDefaultSansSerifFontName();
            g.setColour(col);g.setFont(juce::Font(juce::FontOptions(family,height,juce::Font::bold)));
            g.drawText(s,area,align);
        };
        auto light=[&](float x,float y,float rad,juce::Colour col){
            g.setGradientFill(juce::ColourGradient(col,x,y,col.withAlpha(0.f),x+rad,y,true));
            g.fillEllipse(x-rad,y-rad,2*rad,2*rad);
        };
        g.fillAll(juce::Colour(0xff061311));
        float peak=buffer.getMagnitude(0,stride);
        energy=std::max(energy*.79f,std::min(1.f,peak*2.7f));
        if(scene==0||scene==8){
            g.drawImage(poster,R{0,0,side,side},juce::RectanglePlacement::centred);
            for(float x:{633.f,688.f})for(float y:{344.f,574.f})
                light(x,y,85.f,amber.withAlpha(.49f*energy));
            if(scene==8){
                g.setColour(juce::Colour(0xff04100e));g.fillRect(42,960,1236,308);
                type(juce::String::fromUTF8("It’s MEGATUBELAS now."),{52,982,1216,121},88,cream,true);
                type("P I X E L    R E C O R D S",{54,1142,1212,57},38,mint);
                g.setColour(juce::Colour(0xffcec097));g.fillRect(512.f,1117.f,296.f,1.f);
                if(index>47){g.setColour(juce::Colours::black.withAlpha(float(index-47)/6));g.fillAll();}
            }
            return;
        }
        const auto accent=c.dry?cream:c.pair?amber:mint;
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff0f2c26),0,0,juce::Colour(0xff04100e),float(side),side,true));
        g.fillAll();
        type(c.tag,{65,35,550,42},34,accent,false,juce::Justification::centredLeft);
        type("MEGATUBELAS   /   16x",{675,35,580,42},30,mint,false,juce::Justification::centredRight);
        type(c.title,{62,77,1196,110},90,cream,true,juce::Justification::centredLeft);
        g.setColour(mint.withAlpha(.23f));g.fillRect(66,198,1188,3);
        g.setColour(accent);g.fillRect(66,198,int(1188*pos),3);
        {juce::Graphics::ScopedSaveState saved(g);g.setOrigin(0,218);editor->paintEntireComponent(g,true);}
        type(c.line,{32,1107,1256,60},45,cream);
        // Rolling audio history. Each column covers an equal number of
        // samples and shows the processed signal, before audition trims.
        constexpr int perFrame=60,bars=396;
        std::move(trace.begin()+perFrame,trace.begin()+bars,trace.begin());
        for(int i=0;i<perFrame;i++){
            int start=i*stride/perFrame,end=(i+1)*stride/perFrame;
            trace[bars-perFrame+i]=buffer.getMagnitude(start,end-start);
        }
        for(int i=0;i<bars;i++){
            const float size=std::clamp(std::sqrt(trace[size_t(i)])*67.f,1.f,58.f);
            g.setColour(accent.withAlpha(.35f+.64f*i/bars));g.fillRect(66.f+3*i,1231.f-size,2.f,size*2);
        }
    }
public:
    bool render(juce::File dir) {
        auto folder=dir.getParentDirectory().getParentDirectory();
        poster=juce::ImageFileFormat::loadFrom(folder.getChildFile("Marketing/Khan/Just-a-little-gain.png"));
        if(!poster.isValid()||!read(dir.getChildFile("guitar.wav"),guitar,54*stride)||
           !read(dir.getChildFile("bass.wav"),bass,207*stride))return false;
        set("khan",1);set("master16",1);processor.setNonRealtime(true);
        juce::MidiBuffer midi;juce::AudioBuffer<float> block(2,stride);
        juce::Image im(juce::Image::ARGB,side,side,true);
        std::ofstream video(dir.getChildFile("frames.bgra").getFullPathName().toStdString(),std::ios::binary);
        int startFrame=0;
        for(int scene=0;scene<int(std::size(cut));++scene){
            const auto& c=cut[scene];trace.fill(0);energy=0;
            set("bypass",c.dry);set("khanValves",c.pair);set("drive",c.drive);set("khanTone",c.tone);
            set("khanHeat",c.heat);set("khanBeyond",c.beyond);set("blend",c.bass?80.f:100.f);
            processor.prepareToPlay(fs,stride);
            if(!editor){editor=std::make_unique<MicroEditor>(processor);editor->setSize(side,880);}
            juce::AudioBuffer<float> out(2,c.frames*stride);
            for(int index=0;index<c.frames;++index){
                if(scene==7){
                    const float u=float(index)/float(c.frames-1),curve=u*u*(3.f-2.f*u);
                    set("khanHeat",23.f+73.f*curve);set("khanBeyond",95.f*curve);set("khanTone",50.f+16.f*curve);
                }
                for(int ch=0;ch<2;ch++)block.copyFrom(ch,0,c.bass?bass:guitar,ch,index*stride+(scene==7?110769:0),stride);
                processor.processBlock(block,midi);
                for(int ch=0;ch<2;++ch)out.copyFrom(ch,index*stride,block,ch,0,stride);
                editor->timerCallback();
                {juce::Graphics g(im);paint(g,scene,index,block);}
                const juce::Image::BitmapData pixels(im,juce::Image::BitmapData::readOnly);
                if(pixels.pixelStride!=4)return false;
                for(int y=0;y<side;y++)video.write(reinterpret_cast<const char*>(pixels.getLinePointer(y)),side*4);
                if(!video.good())return false;
            }
            if(processor.pipeline.khan.failures()!=0||processor.activeQuality!=16)return false;
            auto file=dir.getChildFile("pass-"+juce::String(scene)+".wav");
            auto stream=file.createOutputStream();if(!stream||!stream->setPosition(0)||stream->truncate().failed())return false;
            juce::WavAudioFormat format;
            std::unique_ptr<juce::AudioFormatWriter> writer(format.createWriterFor(stream.release(),fs,2,24,{},0));
            if(!writer||!writer->writeFromAudioSampleBuffer(out,0,out.getNumSamples()))return false;
            std::cout<<startFrame<<" "<<scene<<" "<<c.title<<" peak "<<out.getMagnitude(0,out.getNumSamples())<<std::endl;
            startFrame+=c.frames;
        }
        return true;
    }
};
