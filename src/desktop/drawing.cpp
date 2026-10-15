#include "drawing.h"
#include "core/parser.h"
#include "core/compatibility.h"
#include <algorithm>
#include <cmath>
namespace lean::drawing {
Plot prepare(const Source& source, const Settings& settings, const std::vector<std::size_t>& mapping, std::stop_token stop) {
    Plot out;
    try {
        std::vector<std::size_t> converted;
        auto input=source;
        if(settings.convert_paths && !settings.preserve_arcs)
            input=detail::preview_source(source,settings,converted,stop);
        const auto program=detail::parse(input.text,settings.assume_mm_absolute,stop,true);
        const auto count=program.lines.size();
        std::size_t total=0;
        for(const auto& line:program.lines) if(line.moves) total+=line.arc?64:1;
        const auto stride=std::max<std::size_t>(1,(total+19999)/20000);
        out.sampled=stride>1;
        std::optional<double> x,y,z,spindle;
        std::optional<bool> servo_down;
        bool servo_active=false;
        std::size_t index=0;
        const auto bounds=[](std::optional<double>& low,std::optional<double>& high,double v){
            low=low?std::min(*low,v):v; high=high?std::max(*high,v):v;
        };
        const auto source_line=[&](std::size_t i){
            auto n=converted.empty()?i+1:converted[i];
            return mapping.empty()?n:(n<=mapping.size()?mapping[n-1]:n);
        };
        const double denominator=static_cast<double>(count?source_line(count-1):1);
        std::size_t first=0,last=0;
        for(std::size_t i=0;i<count;++i){
            detail::check_cancel(stop);
            const auto& line=program.lines[i];
            if(auto* w=detail::find_word(line,'S')) spindle=w->value;
            for(const auto& w:line.words) if(w.letter=='M') {
                if(w.value==3) servo_active=true;
                if(w.value==4 || w.value==5){servo_active=false;servo_down.reset();}
            }
            if(settings.servo_pen && servo_active && spindle) {
                if(*spindle==settings.servo_down)servo_down=true;
                else if(*spindle==settings.servo_up)servo_down=false;
                else servo_down.reset();
            }
            // Distribute generated blocks inside their original source block.
            if(i==last){first=i;last=i+1;while(last<count && source_line(last)==source_line(i))++last;}
            const double group=static_cast<double>(last-first);
            const double end=(source_line(i)-1+static_cast<double>(i-first+1)/group)/denominator;
            const double begin=(source_line(i)-1+static_cast<double>(i-first)/group)/denominator;
            if(line.moves){
                if(line.x)bounds(out.xmin,out.xmax,*line.x);
                if(line.y)bounds(out.ymin,out.ymax,*line.y);
                if(line.z)bounds(out.zmin,out.zmax,*line.z);
                if(line.arc){auto b=line.arc->bounds();bounds(out.xmin,out.xmax,b[0]);bounds(out.xmin,out.xmax,b[1]);bounds(out.ymin,out.ymax,b[2]);bounds(out.ymin,out.ymax,b[3]);}
                const bool draw=settings.servo_pen?servo_down.value_or(false):
                    (line.z && *line.z<=settings.drawing_z_max && std::abs(*line.z-settings.source_up)>0.001);
                const int steps=line.arc?64:1;
                for(int j=0;j<steps;++j){
                    const bool retain=index++%stride==0;
                    if(!retain)continue;
                    const bool xy_known=x && y && line.x && line.y;
                    const double t0=static_cast<double>(j)/steps,t1=static_cast<double>(j+1)/steps;
                    const auto point=[&](double t){
                        auto xy=line.arc?line.arc->point(t):std::pair{x.value_or(0)+(line.x.value_or(0)-x.value_or(0))*t,y.value_or(0)+(line.y.value_or(0)-y.value_or(0))*t};
                        std::optional<double> depth;
                        if(z && line.z)depth=*z+(*line.z-*z)*t;
                        return Point{xy.first,xy.second,depth,begin+(end-begin)*t};
                    };
                    out.segments.push_back({point(t0),point(t1),draw,xy_known});
                }
            }
            x=line.x;y=line.y;z=line.z;
        }
        out.note=out.sampled?"Sampled paths (up to 20,000 segments); gaps are intentional.":"Read-only paths; arcs sampled for display.";
        if(!out.zmin)out.note+=" No Z values (servo-only).";
    } catch(const detail::Failure& e){
        detail::check_cancel(stop);
        out={};out.note="Preview unavailable at line "+std::to_string(e.line)+": "+e.what();
    }
    return out;
}
}
