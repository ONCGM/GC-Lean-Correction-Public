#include "arcs.h"
#include "parser.h"
#include "planner.h"
#include "surface.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace lean::detail {
namespace {
constexpr double pi = std::numbers::pi;
double sweep(double a, double b, bool clockwise) {
    double d=b-a;
    if(clockwise) {while(d>=0)d-=2*pi;} else {while(d<=0)d+=2*pi;}
    return d;
}
}
std::pair<double,double> Arc::point(double t) const {
    if(t==0)return {x0,y0}; if(t==1)return {x1,y1};
    return {cx+radius*std::cos(angle+turn*t),cy+radius*std::sin(angle+turn*t)};
}
double Arc::length() const { return radius*std::abs(turn); }
std::array<double,4> Arc::bounds() const {
    std::array<double,4> b{std::min(x0,x1),std::max(x0,x1),std::min(y0,y1),std::max(y0,y1)};
    for(int k=-8;k<=8;++k) {
        const double t=(k*pi/2-angle)/turn;
        if(t>0 && t<1) {auto [x,y]=point(t);b[0]=std::min(b[0],x);b[1]=std::max(b[1],x);b[2]=std::min(b[2],y);b[3]=std::max(b[3],y);}
    }
    return b;
}
Arc read_arc(const Line& l,double x0,double y0,std::size_t n) {
    Arc a; a.x0=x0;a.y0=y0;a.x1=*l.x;a.y1=*l.y;
    const auto *iw=find_word(l,'I'),*jw=find_word(l,'J'),*rw=find_word(l,'R');
    const bool cw=l.motion==2;
    if(rw) {
        if(iw || jw)throw Failure(n,"Specify I/J or R for an arc, not both.");
        a.radius=std::abs(rw->value);
        const double dx=a.x1-x0,dy=a.y1-y0,chord=std::hypot(dx,dy);
        if(chord==0 || a.radius==0 || chord>2*a.radius)
            throw Failure(n,"Invalid radius arc: R must reach distinct endpoints; full circles require I/J.");
        const double h=std::sqrt(std::max(0.0,(a.radius-chord/2)*(a.radius+chord/2)));
        for(double sign:{1.,-1.}) {
            a.cx=(x0+a.x1)/2-sign*dy*h/chord; a.cy=(y0+a.y1)/2+sign*dx*h/chord;
            a.angle=std::atan2(y0-a.cy,x0-a.cx);
            a.turn=sweep(a.angle,std::atan2(a.y1-a.cy,a.x1-a.cx),cw);
            if((rw->value>=0 && std::abs(a.turn)<=pi+1e-12) || (rw->value<0 && std::abs(a.turn)>=pi-1e-12))break;
        }
    } else {
        if(!iw && !jw)throw Failure(n,"Native G2/G3 needs incremental I/J offsets or R; no center is guessed.");
        a.cx=x0+(iw?iw->value:0);a.cy=y0+(jw?jw->value:0);
        a.radius=std::hypot(x0-a.cx,y0-a.cy);
        a.radial_error=std::abs(a.radius-std::hypot(a.x1-a.cx,a.y1-a.cy));
        // Accept at most 5 micrometers of source rounding without rewriting XY.
        // This uncertainty is included in the surface-fit certificate.
        if(a.radius==0 || a.radial_error>0.005)
            throw Failure(n,"Invalid native arc: start/end radii differ by more than 0.005 mm or radius is zero. Fix I/J or the endpoint in the source; Continue cannot repair XY.");
        a.angle=std::atan2(y0-a.cy,x0-a.cx);
        a.turn=sweep(a.angle,std::atan2(a.y1-a.cy,a.x1-a.cx),cw);
    }
    const auto b=a.bounds();
    if(!std::isfinite(a.radius) || !std::isfinite(a.length()) ||
       std::max({std::abs(b[0]),std::abs(b[1]),std::abs(b[2]),std::abs(b[3]),std::abs(a.cx),std::abs(a.cy)})>max_coordinate)
        throw Failure(n,"Native arc exceeds supported coordinate magnitudes.");
    return a;
}

ArcMatch match_arc(const Arc& arc,const SurfaceModel& surface,const Settings& s,
                   double z0,double z1,double w0,double w1,bool drawing,std::stop_token stop) {
    auto bounds=arc.bounds();
    bounds[0]-=arc.radial_error;bounds[1]+=arc.radial_error;bounds[2]-=arc.radial_error;bounds[3]+=arc.radial_error;
    const auto gradient=surface.arc_gradient_bound(bounds);
    if(!gradient)return {false,0,0,"the arc crosses an area discontinuity or an uncertified slope extension"};
    const double base0=drawing?s.override_down.value_or(z0):s.contact_z+s.clearance;
    const double base1=drawing?s.override_down.value_or(z1):base0;
    const double lipschitz=std::abs(base1-base0)+*gradient*arc.length()+std::abs(w1-w0);
    const double roundoff=64*std::numeric_limits<double>::epsilon()*
        std::max({1.,std::abs(arc.cx),std::abs(arc.cy),arc.radius,std::abs(base0),std::abs(base1),std::abs(w0),std::abs(w1)});
    const double uncertainty=*gradient*(arc.radial_error+roundoff)+roundoff;
    const double tolerance=drawing?s.arc_z_tolerance:1e-9;
    const auto error=[&](double t) {
        const auto [x,y]=arc.point(t);
        const double delta=std::lerp(base0,base1,t)+surface.offset(x,y)-std::lerp(w0,w1,t);
        return drawing?std::abs(delta):delta;
    };
    ArcMatch match; match.observed=std::max(error(0),error(1));
    std::vector<std::pair<double,double>> pending{{0,1}};
    std::size_t steps=0;
    while(!pending.empty()) {
        check_cancel(stop);
        if(++steps>32768) {match.reason="the full-arc error bound could not be certified within the refinement limit";return match;}
        auto [a,b]=pending.back();pending.pop_back();const double m=(a+b)/2;
        const double e=error(m);match.observed=std::max(match.observed,e);
        const double upper=e+lipschitz*(b-a)/2+uncertainty;
        if(!std::isfinite(upper)) {match.reason="the arc error bound is not finite";return match;}
        if(match.observed>tolerance) {match.bound=upper;match.reason="the requested Z differs from the single-arc helix";return match;}
        if(upper<=tolerance) {match.bound=std::max(match.bound,upper);continue;}
        if(m==a || m==b || uncertainty>tolerance) {match.reason="coordinate precision exceeds the requested Z tolerance";return match;}
        pending.push_back({m,b});pending.push_back({a,m});
    }
    match.matched=true;return match;
}

Result native_arcs(const Source& source,const Settings& s,std::stop_token stop) {
    const auto p=parse(source.text,s.assume_mm_absolute,stop,true);
    const bool has_z=std::any_of(p.lines.begin(),p.lines.end(),[](const auto& l){return l.has_z;});
    bool servo_active=false,drawing=false;
    std::optional<double> servo;
    std::optional<bool> pen_up;
    if(s.servo_pen)for(std::size_t i=0;i<p.lines.size();++i) {
        check_cancel(stop);const auto& l=p.lines[i];bool m3=false;
        for(const auto& w:l.words) {
            if(w.letter=='M' && w.value==3){servo_active=true;m3=true;}
            if(w.letter=='M' && (w.value==4 || w.value==5))throw Failure(i+1,"M4/M5 has no configured servo pen state.");
            if(w.letter=='S')servo=w.value;
        }
        if(m3 || (servo_active && find_word(l,'S'))) {
            if(!servo || (*servo!=s.servo_up && *servo!=s.servo_down))throw Failure(i+1,"Unmapped servo S value; configure pen up/down before processing.");
            pen_up=*servo==s.servo_up;
        }
        if(l.has_x || l.has_y || l.arc) {
            if(!pen_up)throw Failure(i+1,"XY motion needs an established M03 servo pen state.");
            if(!*pen_up){drawing=true;if(l.motion==0)throw Failure(i+1,"Rapid G0 while servo pen-down is unsupported.");}
            if(has_z && (!l.z || (*pen_up!=(std::abs(*l.z-s.source_up)<0.001)) || (!*pen_up && *l.z>s.drawing_z_max)))
                throw Failure(i+1,"Servo and Z pen states disagree.");
        }
    }
    Result r;
    if(s.servo_pen && !has_z) {
        if(!drawing)throw Failure(0,"No servo pen-down drawing moves found.");
        r.success=true;r.output=source.text;r.line_count=p.lines.size();r.diagnostics=p.diagnostics;
        for(const auto& l:p.lines) {
            if(l.x){r.x_min=std::min(r.x_min.value_or(*l.x),*l.x);r.x_max=std::max(r.x_max.value_or(*l.x),*l.x);}
            if(l.y){r.y_min=std::min(r.y_min.value_or(*l.y),*l.y);r.y_max=std::max(r.y_max.value_or(*l.y),*l.y);}
            if(l.arc){const auto b=l.arc->bounds();r.x_min=std::min(*r.x_min,b[0]);r.x_max=std::max(*r.x_max,b[1]);r.y_min=std::min(*r.y_min,b[2]);r.y_max=std::max(*r.y_max,b[3]);}
        }
        r.diagnostics.push_back({0,false,"Native servo arcs preserved. No Z compensation or clearance is applied to servo-only input."});
    } else {
        if(s.surface!=Surface::plane && !corners_confirmed(s.grid))throw Failure(0,"Inspect and confirm all four grid corners before calculating.");
        r=plan(source,s,stop);
    }
    r.native_arc_settings=std::make_shared<const Settings>(s);
    return r;
}
void validate_native_arcs(const Source& source,const Result& r,std::stop_token stop) {
    if(!r.native_arc_settings)throw Failure(0,"Missing native arc settings.");
    const auto& s=*r.native_arc_settings;const auto expected=calculate(source,s,stop);check_cancel(stop);
    if(!r.success || !expected.success || r.output!=expected.output ||
       make_report(source,s,r,stop)!=make_report(source,s,expected,stop))
        throw Failure(0,"Native arc validation failed: XY, arc words, Z or report changed.");
}
}
