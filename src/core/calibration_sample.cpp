#include "calibration_sample.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace lean {
CalibrationSampleOptions calibration_sample_defaults(const Settings& s)
{
    if(s.surface==Surface::plane) return {s.x.minimum,s.x.maximum,s.y.minimum,s.y.maximum,5};
    return {s.grid.xmin,s.grid.xmax,s.grid.ymin,s.grid.ymax,5};
}
Grid calibration_sample_centers(const CalibrationSampleOptions& o)
{
    for(double v:{o.xmin,o.xmax,o.ymin,o.ymax,o.inset})
        if(!std::isfinite(v) || std::abs(v)>max_coordinate)
            throw std::runtime_error("Routine bounds and inset must be finite and within +/-1e9 mm.");
    if(o.inset<5)
        throw std::runtime_error("Center inset must be at least 5 mm so circles and sewing stay inside the borders.");
    // Round borders inward to the source's six-decimal XY precision.
    const double x0=std::ceil(o.xmin*1e6)/1e6, x1=std::floor(o.xmax*1e6)/1e6;
    const double y0=std::ceil(o.ymin*1e6)/1e6, y1=std::floor(o.ymax*1e6)/1e6;
    if(x1-x0-2*o.inset<20 || y1-y0-2*o.inset<20)
        throw std::runtime_error("Each plot dimension must be at least twice the inset plus 20 mm, keeping the nine circles distinct and non-overlapping.");
    return make_grid(3,3,x0+o.inset,x1-o.inset,y0+o.inset,y1-o.inset);
}
Source calibration_sample(const Settings& s) { return calibration_sample(s,calibration_sample_defaults(s)); }
Source calibration_sample(const Settings& s,const CalibrationSampleOptions& o)
{
    validate_settings(s);
    if(s.servo_pen) throw std::runtime_error("Calibration coverage samples require Z-axis pen mode.");
    const auto centers=calibration_sample_centers(o);
    std::string out="; Calibration coverage SOURCE - calculate before corrected export\n"
        "; Nine 5 mm-radius circles; horizontal and vertical sewing plus an X in each cell\n"
        "; All drawing stays within the requested plot borders; calibration measurements are unchanged\n"
        "G21\nG90\nG17\nG94\n";
    const auto draw=s.drawing_feed.value_or(2000), travel=s.travel_feed.value_or(2000);
    const auto lower=s.lowering_feed.value_or(400), lift=s.lifting_feed.value_or(900);
    auto up=[&]{out+="G1 Z"+number(s.source_up)+" F"+number(lift)+"\n";};
    auto down=[&]{out+="G1 Z"+number(s.drawing_z_max)+" F"+number(lower)+"\n";};
    auto xy=[&](double x,double y,double f){
        x=std::clamp(x,std::ceil(o.xmin*1e6)/1e6,std::floor(o.xmax*1e6)/1e6);
        y=std::clamp(y,std::ceil(o.ymin*1e6)/1e6,std::floor(o.ymax*1e6)/1e6);
        out+="G1 X"+number(x,6)+" Y"+number(y,6)+" F"+number(f)+"\n";
    };
    for (std::size_t i=0;i<9;++i) {
        const auto& p=centers.points[i];
        out+="; Circle "+std::to_string(i+1)+" center X"+number(p.x,6)+" Y"+number(p.y,6)+" radius 5\n";
        up();xy(p.x+5,p.y,travel);down();
        // 128 chords: <0.0016 mm radial error, independent of arc controller mode.
        for(int k=1;k<=128;++k) {
            const auto a=2*std::numbers::pi*static_cast<double>(k)/128;
            xy(p.x+5*std::cos(a),p.y+5*std::sin(a),draw);
        }
        up();
    }
    for(int pass=0;pass<2;++pass) {
        out+=pass==0?"; Horizontal sewing - first crossing of all centers\n":"; Vertical sewing - second crossing of all centers\n";
        for(int strip=0;strip<3;++strip) {
            const int direction=strip%2==0?1:-1;
            const int first=direction==1?0:2, last=2-first;
            auto point=[&](int k)->const GridPoint& {return centers.points[pass==0?strip*3+k:k*3+strip];};
            const auto& a=point(first);
            const double ax=a.x-(pass==0?direction*5:0), ay=a.y-(pass==1?direction*5:0);
            if(strip==0){up();xy(ax,ay,travel);down();}else xy(ax,ay,draw);
            for(int j=0;j<3;++j) {
                const auto& p=point(first+direction*j);
                out+="; Center crossing "+std::to_string(pass+1)+" point "+std::to_string(pass==0?strip*3+first+direction*j+1:(first+direction*j)*3+strip+1)+"\n";
                xy(p.x,p.y,draw);
            }
            const auto& z=point(last);
            xy(z.x+(pass==0?direction*5:0),z.y+(pass==1?direction*5:0),draw);
        }
        up();
    }
    // Two diagonals in each of the four cells between neighboring centers.
    // Lift between diagonals so connectors do not add unintended drawing.
    for(int r=0;r<2;++r) for(int c=0;c<2;++c) {
        out+="; Diagonal X cell "+std::to_string(r*2+c+1)+"\n";
        for(int diagonal=0;diagonal<2;++diagonal) {
            const auto& a=centers.points[r*3+c+diagonal];
            const auto& b=centers.points[(r+1)*3+c+1-diagonal];
            up();xy(a.x,a.y,travel);down();xy(b.x,b.y,draw);up();
        }
    }
    return decode(out,"Calibration coverage source");
}
}
