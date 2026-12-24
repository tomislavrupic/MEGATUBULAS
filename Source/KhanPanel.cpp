#include "Editor.h"
namespace {
const auto gold=juce::Colour(0xffffd795), jade=juce::Colour(0xff6bf4bf),
           ivory=juce::Colour(0xfff6ebd7), fire=juce::Colour(0xffff943b);
juce::Font face(float height,bool bold=true){
    return juce::Font(juce::FontOptions(height,bold?juce::Font::bold:juce::Font::plain));
}
}
void MicroEditor::syncKhan(){
    const bool active=processor.state.getRawParameterValue("khan")->load()>.5f;
    const bool pair=processor.state.getRawParameterValue("khanValves")->load()>.5f;
    if(active!=khanActive||previousValves!=pair){
        khanActive=active;previousValves=pair;
        lattice.setVisible(!active);mode.setVisible(!active);
        freeze.setVisible(!active);explore.setVisible(!active);valves.setVisible(active);
        khanSwitch.setButtonText(active?"RETURN TO CLASSIC":"GAIN-GHIS KHAN");
        valves.setButtonText(pair?"12AX7 PAIR   ON":"PEDAL ONLY");
        advanced.setButtonText(active?"ADVANCED":"ENTROPY / ADVANCED");
        motion.setButtonText(active?"Animate tube glow":"Animate lattice");
        knobs[0].setTooltip(active?"Set resistance in the diode feedback loop, 51 to 551 kilohms.":"Three nonlinear stages. More drive compresses peaks.");
        for(size_t i=0;i<knobs.size();++i){
            auto& k=knobs[i];
            const bool show=active?i!=1&&i!=2&&i!=9:i<14;
            k.setVisible(show);labels[i].setVisible(show);
            if(!active)k.setTextBoxStyle(juce::Slider::TextBoxBelow,false,90,22);
            if(!active)labels[i].setFont(face(i<5||i==12?14.f:11.f));
            k.getProperties().set("jade",active);
            k.setColour(juce::Slider::rotarySliderFillColourId,
                active?(i==15||i==0?fire:i==16?gold:jade):
                i==0||i==4?juce::Colour(0xffffa747):i==1||i==3||i==10?juce::Colour(0xff63dfff):juce::Colour(0xffac80ff));
            k.setEnabled(i<15||pair);labels[i].setEnabled(k.isEnabled());
        }
        fmRatio.setVisible(!active);fmStatus.setVisible(!active);
        plateDisplay={};gridDisplay={};resized();
    }
    if(!active)return;
    for(size_t j=0;j<2;++j){
        const float anode=processor.platePeak[j].load(),grid=processor.gridPeak[j].load();
        plateDisplay[j]+=(anode-plateDisplay[j])*(anode>plateDisplay[j]?.7f:.24f);
        gridDisplay[j]+=(grid-gridDisplay[j])*(grid>gridDisplay[j]?.85f:.26f);
    }
}
void MicroEditor::layoutKhan(){
    const auto t=contentTransform();const float s=t.getScaleFactor();
    auto place=[t](juce::Component& c,float x,float y,float w,float h){
        c.setBounds(juce::Rectangle<float>{x,y,w,h}.transformedBy(t).toNearestInt());
    };
    auto dial=[&](size_t k,float centre,float top,float d,float height,float labelSize){
        const int tw=juce::roundToInt(98*s),th=juce::roundToInt(22*s);
        knobs[k].setTextBoxStyle(juce::Slider::TextBoxBelow,false,tw,th);

        place(knobs[k],centre-d*.5f,top,d,height);
        place(labels[k],centre-d*.5f-14,top+height, d+28,21);
        labels[k].setFont(face(labelSize*s));
    };
    dial(14,427,94,160,157,15);dial(15,660,94,160,157,15);dial(16,893,94,160,157,15);
    dial(0,660,318,225,222,17);
    constexpr size_t row[]{10,5,6,7,8,3,4};
    for(size_t i=0;i<7;++i)dial(row[i],175.f+float(i)*161.66f,600,122,109,13);
    place(quality,414,759,100,33);place(match,526,759,110,33);
    place(valves,648,759,151,33);place(bypass,811,759,107,33);place(preset,932,759,262,33);
    place(khanSwitch,830,805,169,30);place(advanced,1008,805,110,30);place(resetButton,1128,805,78,30);
    place(status,117,805,705,30);
    for(auto* c:std::array<juce::Component*,7>{&source,&seed,&seedButton,&importButton,&detail,&ablate,&lattice})c->setVisible(false);
    for(auto* c:std::array<juce::Component*,12>{&knobs[11],&labels[11],&preLow,&preHigh,&motion,&knobs[12],&labels[12],&fmRatio,&fmStatus,&knobs[13],&labels[13],&fmHelp})c->setVisible(expanded);
    if(expanded){
        dial(11,180,901,135,125,14);dial(12,180,1052,145,129,14);dial(13,399,1052,145,129,14);
        place(preLow,323,942,222,38);place(preHigh,568,942,222,38);place(motion,901,942,260,38);
        place(fmRatio,560,1090,145,33);place(fmStatus,505,1132,256,32);place(fmHelp,797,1060,448,138);
    }
}
void MicroEditor::drawKhan(juce::Graphics& g){
    using Rect=juce::Rectangle<float>;
    auto type=[&](const juce::String& s,Rect box,juce::Font f,juce::Colour c){
        g.setColour(c);g.setFont(f);g.drawText(s,box,juce::Justification::centred);
    };
    auto glow=[&](float x,float y,float r,juce::Colour c){
        g.setGradientFill(juce::ColourGradient(c,x,y,c.withAlpha(0.f),x+r,y,true));
        g.fillEllipse(x-r,y-r,2*r,2*r);
    };
    g.drawImage(khanFrame,{0,0,1320,880},juce::RectanglePlacement::centred);
    if(expanded){
        g.setColour(juce::Colour(0xff0a1918));g.fillRoundedRectangle(23,879,1274,338,10);
        g.setColour(gold.withAlpha(.44f));g.drawRoundedRectangle(23,879,1274,338,10,1);
        g.drawHorizontalLine(1044,55,1265);
        type("INPUT COLOUR",{347,905,415,22},face(14),gold);
    }
    type("P I X E L    R E C O R D S      /      M E G A T U B E L A S",{340,24,640,18},face(14),jade);
    auto serif=juce::Font(juce::FontOptions(juce::Font::getDefaultSerifFontName(),48.f,juce::Font::bold));
    type("GAIN-GHIS KHAN",{343,42,634,51},serif,gold);
    const bool on=previousValves,animate=processor.state.getRawParameterValue("motion")->load()>.5f;
    const float beyond=on?processor.state.getRawParameterValue("khanBeyond")->load()/100:0;
    for(size_t j=0;j<2;++j){
        const float x=j==0?365.f:955.f;
        const float grid=juce::jlimit(0.f,1.f,std::log1p(gridDisplay[j]*.55f)/3.f);
        const float swing=juce::jlimit(0.f,1.f,(plateDisplay[j]-.96f)*.75f);
        const float light=on?(animate?.11f+.52f*swing+.35f*grid:.39f):0.f;
        const float base=j==0?113.f:1151.f;
        for(int i=0;i<4;i++){
            const float xx=base+float(i)*18.5f;
            g.setGradientFill(juce::ColourGradient(fire.withAlpha(light*.77f),xx,438,fire.withAlpha(0.f),xx,317,true));
            g.fillRoundedRectangle(xx,324,3,231,1.5f);
        }
        juce::Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(219,309,882,260);
        glow(x,433,133,fire.withAlpha(.35f*light));
        g.setOpacity(on?1.f:.29f);
        g.drawImage(tubeArt,Rect{x-78,310,156,234},juce::RectanglePlacement::centred);
        g.setOpacity(1.f);
        for(float y:{388.f,459.f})for(float off:{-17.f,17.f}){
            glow(x+off,y,31.f,juce::Colour(0xffff7417).withAlpha(.68f*light));
            glow(x+off,y,10.f,juce::Colour(0xffffd36a).withAlpha(light));
        }
        const float meterX=x+(j==0?94.f:-94.f);
        for(int n=0;n<27;++n){
            const auto bar=n<17?jade:n<23?gold:fire;
            g.setColour(on&&float(n)<plateDisplay[j]*9?bar:juce::Colour(0xff27302d));
            g.fillRoundedRectangle(meterX-5.f,500.f-5.f*n,10,3,1.f);
        }
        const bool conduction=on&&gridDisplay[j]>.1f;
        g.setColour(conduction?fire:juce::Colour(0xff4b3929));g.fillEllipse(meterX-4,350,8,8);
        if(conduction)glow(meterX,354,15,fire.withAlpha(.45f));
        type("GRID",{meterX-32,328,64,16},face(11),gold);
        const auto label=juce::String(j==0?"V1  /  ":"V2  /  ")+(on?juce::String(plateDisplay[j],2)+" mA":"OFF");
        type(label,{x-95,543,190,20},face(15),on?gold:ivory.withAlpha(.55f));
    }
    // Even-order indicator, a separate colour from the valves' amber grid lights.
    for(int dir:{-1,1})for(int j=0;j<8;++j){
        const float x=660.f+float(dir)*(116.f+float(j)*6.f);
        g.setColour(j<8*beyond?gold:jade.withAlpha(.21f));
        const float h=4.f+float(j%3)*3;
        g.fillRoundedRectangle(x-1,420-h*.5f,2,h,1);
    }
    for(int m=0;m<2;++m){
        const float y=754+float(m)*22,level=(m?processor.outMeter:processor.inMeter).load();
        const float db=juce::Decibels::gainToDecibels(level,-96.f);
        type(m?"OUT":"IN",{109,y,46,22},face(13),ivory);
        for(int n=0;n<28;++n){
            g.setColour((db+54)*28>(n*60)?(n>=25?fire:jade):juce::Colour(0xff273b36));
            g.fillRoundedRectangle(160.f+n*5.7f,y+6,3.8f,10,1);
        }
        type(db<=-96?"-- dB":juce::String(db,1)+" dB",{320,y,83,22},face(13),db>0?fire:ivory);
    }
}
