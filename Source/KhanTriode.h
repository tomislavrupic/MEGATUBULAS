#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace micro {
// Dempwolf & Zölzer, DAFx-11, eqs. 10–12 and Table 1. SI units.
// Only the two smooth constitutive laws are tabulated, never the circuit response.
class TriodeLaw {
public:
    struct Pair { double value, slope; };
    struct Fit { double G, mu, gamma, c, Gg, xi, cg, i0; };
    static constexpr Fit rsd1{.002242,103.2,1.26,3.40,.0006177,1.314,9.901,8.025e-8};
    static constexpr Fit rsd2{.002173,100.2,1.28,3.19,.0005911,1.358,11.76,4.527e-8};

    static Pair exact(double x,double scale,double power,double shape,double offset) noexcept {
        const double e=std::exp(-std::abs(shape*x));
        const double soft=std::max(0.,x)+std::log1p(e)/shape;
        const double d=(x>=0 ? 1.:e)/(1.+e);
        const double k=scale*std::pow(soft,power-1.);
        return {offset+k*soft,power*k*d};
    }
private:
    struct Curve {
        static constexpr int steps=256, count=12*steps;
        double scale,power,shape,offset;
        std::array<Pair,count+1> p{};
        Curve(double a,double b,double c,double d):scale(a),power(b),shape(c),offset(d) {
            for(int i=0;i<=count;++i) p[size_t(i)]=exact(i/double(steps)-6.,a,b,c,d);
        }
        Pair at(double x) const noexcept {
            if(!(x>=-6. && x<6.)) return exact(x,scale,power,shape,offset);
            const double t=(x+6.)*steps;
            const auto i=std::min(size_t(count-1),size_t(t));
            const double u=t-double(i);
            const auto& a=p[i];const auto& b=p[i+1];
            const double d=(b.value-a.value)*steps;
            const double c2=3*d-2*a.slope-b.slope,c3=a.slope+b.slope-2*d;
            return {a.value+(u/steps)*(a.slope+u*(c2+u*c3)),a.slope+u*(2*c2+3*u*c3)};
        }
    };
    Curve cathodeCurve,gridCurve;
    explicit TriodeLaw(Fit f):cathodeCurve(f.G,f.gamma,f.c,0),gridCurve(f.Gg,f.xi,f.cg,f.i0),inverseMu(1/f.mu){}
public:
    const double inverseMu;
    Pair cathode(double y) const noexcept {return cathodeCurve.at(y);}
    Pair grid(double x) const noexcept {return gridCurve.at(x);}
    // First call in prepare(), never initialised in the sample loop.
    static const TriodeLaw& model(bool second) {
        static const TriodeLaw a(rsd1),b(rsd2);
        return second?b:a;
    }
};

// A pre-factored implicit nodal solve for a common-cathode stage. The state of
// each capacitor is its trapezoidal companion history. See docs/KHAN.md.
class KhanTriode {
public:
    struct Nodes {double g=0,a=0,k=0;};
    struct Point {Nodes v; double ig=0,ia=0;};
private:
    static constexpr double supply=300.,ra=100e3,rk=1500.,rg=1e6,rs=68e3,rl=470e3;
    static constexpr double cinF=22.e-9,coutF=22.e-9;
    struct System {
        Nodes invG,invA,invK,fromIg,fromIk;
        double xg,xk,yg,yk;
        Nodes apply(Nodes v)const noexcept {
            return {v.g*invG.g+v.a*invA.g+v.k*invK.g,
                    v.g*invG.a+v.a*invA.a+v.k*invK.a,
                    v.g*invG.k+v.a*invA.k+v.k*invK.k};
        }
        void prepare(double gi,double go,double gak,double ggk,double gag,double gk,double m) noexcept {
            const double a=1/rg+gi+ggk+gag,b=-gag,c=-ggk,d=1/ra+go+gak+gag,e=-gak,f=1/rk+gk+gak+ggk;
            const double u=d*f-e*e,v=c*e-b*f,w=b*e-c*d,inv=1./(a*u+b*v+c*w);
            invG={u*inv,v*inv,w*inv};
            invA={v*inv,(a*f-c*c)*inv,(b*c-a*e)*inv};
            invK={w*inv,invA.k,(a*d-b*b)*inv};
            fromIg=apply({-1.,1.,0.});fromIk=apply({0.,-1.,1.});
            xg=fromIg.g-fromIg.k; xk=fromIk.g-fromIk.k;
            yg=xg+m*(fromIg.a-fromIg.k); yk=xk+m*(fromIk.a-fromIk.k);
        }
    } system{};
    const TriodeLaw* tube=nullptr;
    double gi=0,go=0,ri=0,ro=0,gak=0,ggk=0,gag=0,gk=0;
    double hi=0,ho=0,hak=0,hgk=0,hag=0,hk=0;
    Point dc{},now{};
    unsigned faults=0;
    // The nonlinear unknowns are x=Vgk, y=Vgk+Vak/mu. All linear branch
    // equations including grid-plate feedback are eliminated exactly first.
    bool solve(const System& s,Nodes rhs,Point& point) const noexcept {
        const Nodes z=s.apply(rhs);
        const double m=tube->inverseMu;
        const double bx=z.g-z.k,by=bx+m*(z.a-z.k);
        double x=point.v.g-point.v.k,y=x+m*(point.v.a-point.v.k);
        for(int iter=0;iter<14;++iter){
            const auto g=tube->grid(x),k=tube->cathode(y);
            const double f1=x-bx-s.xg*g.value-s.xk*k.value;
            const double f2=y-by-s.yg*g.value-s.yk*k.value;
            if(std::max(std::abs(f1),std::abs(f2))<2.e-10){
                const auto& l=s.fromIg; const auto& r=s.fromIk;
                point={{z.g+l.g*g.value+r.g*k.value,z.a+l.a*g.value+r.a*k.value,z.k+l.k*g.value+r.k*k.value},g.value,k.value-g.value};
                return std::isfinite(point.v.a);
            }
            const double a=1.-s.xg*g.slope,b=-s.xk*k.slope,c=-s.yg*g.slope,d=1.-s.yk*k.slope;
            const double inv=1./(a*d-b*c);
            x-=(d*f1-b*f2)*inv;
            y-=(a*f2-c*f1)*inv;
        }
        return false;
    }
    void prime() noexcept {
        now=dc;
        hi=-dc.v.g;ho=dc.v.a;
        hak=gak*(dc.v.a-dc.v.k);hgk=ggk*(dc.v.g-dc.v.k);hag=gag*(dc.v.a-dc.v.g);hk=gk*dc.v.k;
    }
public:
    void prepare(double rate,bool second) noexcept {
        tube=&TriodeLaw::model(second);
        System steady;
        steady.prepare(0,0,0,0,0,0,tube->inverseMu);
        dc={{-.06,203.,1.45}};
        const bool ok=solve(steady,{0,supply/ra,0},dc);
        const double twoFs=2.*rate;
        ri=1./(twoFs*cinF);ro=1./(twoFs*coutF);
        gi=1./(rs+ri);go=1./(rl+ro);
        gak=twoFs*.9e-12;ggk=twoFs*2.3e-12;gag=twoFs*2.4e-12;gk=twoFs*(second?4.7e-6:1.e-6);
        system.prepare(gi,go,gak,ggk,gag,gk,tube->inverseMu);
        reset();if(!ok) ++faults;
    }
    void reset() noexcept {prime();faults=0;}
    double process(double input) noexcept {
        if(!std::isfinite(input)){++faults;prime();return 0.;}
        const double source=std::clamp(input,-30.,30.);
        if(!solve(system,{gi*(source-hi)+hgk-hag,supply/ra+go*ho+hak+hag,hk-hak-hgk},now)){
            ++faults;prime();return 0.;
        }
        const auto v=now.v;
        const double outputCurrent=go*(v.a-ho);
        hi+=2*ri*gi*(source-v.g-hi);ho+=2*ro*outputCurrent;
        hak=2*gak*(v.a-v.k)-hak;hgk=2*ggk*(v.g-v.k)-hgk;
        hag=2*gag*(v.a-v.g)-hag;hk=2*gk*v.k-hk;
        return rl*outputCurrent;
    }
    const Point& point() const noexcept {return now;}
    const Point& bias() const noexcept {return dc;}
    unsigned failures() const noexcept {return faults;}
};
}
