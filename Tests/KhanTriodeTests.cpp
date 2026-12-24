#include "KhanTriode.h"
#include <iostream>
#include <complex>
#include <numbers>
#include <random>
using namespace micro;
int main(){
 int checks=0,fails=0;
 const auto check=[&](bool ok,const char* message){++checks;if(!ok){std::cerr<<"FAIL "<<message<<"\n";++fails;}};
 using C=std::complex<double>;
 // Independent continuous 5-node linearisation evaluated at the trapezoidal
 // frequency (fs / pi) tan(pi * f / fs) using triode_reference.small_signal.
 const C targets[2][4]={
  {{-26.994928230,-16.743841404},{-57.438748568,-4.492486975},{-47.28704764,22.90445771},{-28.808381713,29.19909090}},
  {{-43.76035204,-24.31911352},{-57.00685437,.837557338},{-46.16075506,22.3918843},{-28.62076900,28.51846433}}};
 for(int s=0;s<2;++s){
    const auto& law=TriodeLaw::model(s==1);
    auto fit=s==1?TriodeLaw::rsd2:TriodeLaw::rsd1;
    double maxErr=0.;
    for(int i=-60123;i<=60123;i++){
        double x=i*.0001;
        auto kg=law.exact(x,fit.Gg,fit.xi,fit.cg,fit.i0);
        auto kk=law.exact(x,fit.G,fit.gamma,fit.c,0);
        maxErr=std::max({maxErr,std::abs(kg.value-law.grid(x).value),std::abs(kk.value-law.cathode(x).value)});
    }
    std::cout<<"RSD-"<<s+1<<" max interpolation error (A) "<<maxErr<<"\n";
    check(maxErr<1.e-12,"compact law interpolation");
    constexpr int fs=192000;
    KhanTriode stage;stage.prepare(fs,s!=0);auto dc=stage.bias();
    std::cout<<"Bias "<<dc.v.g<<" "<<dc.v.a<<" "<<dc.v.k<<"\n";
    check(std::abs(dc.v.a-(s?201.620909017148:204.353443482887))<1e-6&&
          std::abs(dc.v.k-(s?1.475754269744:1.434818722882))<1.e-7&&
          std::abs(dc.v.g-(s?-.045270000587:-.080250083582))<1.e-7,"DC point");
    double leak=0;for(int n=0;n<fs;++n)leak=std::max(leak,std::abs(stage.process(0)));
    check(leak<1.e-6,"quiescent capacitor priming");
    int index=0;
    for(int f:{82,1000,8000,16000}){
        stage.reset();C out{};
        constexpr double amp=.0001;
        for(int i=-fs/2;i<fs/2;++i){
            const double a=(2*std::numbers::pi*f/fs)*i;
            const double y=stage.process(amp*std::cos(a));
            if(i>=0)out+=C(std::cos(a),-std::sin(a))*y;
        }
        out*=4./(amp*fs);
        const auto rel=std::abs(out/targets[s][index++]-1.);
        std::cout<<f<<" Hz "<<out<<" relative complex error "<<rel<<"\n";
        check(rel<1.e-5 && stage.failures()==0,"AC transfer vs 5-node reference");
    }
    for(int rate:{128000,176400,192000,384000,768000,1536000}){
       stage.prepare(rate,s!=0); std::minstd_rand rng(4751);
       double peak=0,grid=0,low=300;
       for(int i=0;i<60000;++i){
          double v=stage.process((double(rng())/rng.max()-.5)*18.);
          peak=std::max(peak,std::abs(v));grid=std::max(grid,stage.point().ig);
          low=std::min(low,stage.point().v.a-stage.point().v.k);
       }
       if(stage.failures())std::cout<<"Faults "<<stage.failures()<<" at "<<rate<<" Hz\n";
       check(peak<300&&grid>2.e-6&&stage.failures()==0,"stress and grid conduction");
       stage.reset();double shifted=0;
       for(int i=0;i<rate/8;++i)stage.process(5.*std::sin(2*std::numbers::pi*150*i/rate));
       for(int i=0;i<rate/500;++i)stage.process(0.);
       shifted=stage.point().v.g-stage.bias().v.g;
       for(int i=0;i<rate/2;++i)stage.process(0.);
       check(shifted<-.05&&std::abs(stage.point().v.g-stage.bias().v.g)<1.e-6&&stage.failures()==0,"grid blocking and recovery");
    }
 }
 std::cout<<checks<<" valve checks, "<<fails<<" failures\n";return fails?1:0;
}
