#include "calibration_sample.h"
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace lean {
Source calibration_sample(const Settings& s)
{
    validate_settings(s);
    if (s.grid.rows != 3 || s.grid.columns != 3)
        throw std::runtime_error("Set the calibration grid to 3 rows and 3 columns first.");
    if (s.servo_pen)
        throw std::runtime_error("Calibration coverage samples require Z-axis pen mode.");
    // Fixed GRBL-Plotter-style corner/midpoint positions; don't silently move
    // manually edited measurements to different physical positions.
    for (std::size_t r=0; r<3; ++r) for (std::size_t c=0; c<3; ++c) {
        const auto& p=s.grid.points[r*3+c];
        const auto x=s.grid.xmin+(s.grid.xmax-s.grid.xmin)*static_cast<double>(c)/2;
        const auto y=s.grid.ymin+(s.grid.ymax-s.grid.ymin)*static_cast<double>(r)/2;
        if (std::abs(p.x-x)>1e-6 || std::abs(p.y-y)>1e-6)
            throw std::runtime_error("Coverage sample needs a regular 3x3 grid at corners, edge midpoints and center. Keep edited measurements unchanged or use a separate regular-grid profile.");
        if (std::abs(x)+5>max_coordinate || std::abs(y)+5>max_coordinate)
            throw std::runtime_error("Sample circle exceeds supported coordinates.");
    }
    if (s.grid.xmax-s.grid.xmin < 20 || s.grid.ymax-s.grid.ymin < 20)
        throw std::runtime_error("A 3x3 sample with 5 mm-radius circles needs bounds at least 20 mm wide and high.");
    std::string out="; Calibration coverage SOURCE - calculate before corrected export\n"
        "; Nine 5 mm-radius circles; horizontal then vertical center crossings\n"
        "; Circle extents are 5 mm outside the calibration rectangle\n"
        "G21\nG90\nG17\nG94\n";
    const auto draw=s.drawing_feed.value_or(2000), travel=s.travel_feed.value_or(2000);
    const auto lower=s.lowering_feed.value_or(400), lift=s.lifting_feed.value_or(900);
    auto up=[&]{out+="G1 Z"+number(s.source_up)+" F"+number(lift)+"\n";};
    auto down=[&]{out+="G1 Z"+number(s.drawing_z_max)+" F"+number(lower)+"\n";};
    auto xy=[&](double x,double y,double f){out+="G1 X"+number(x,6)+" Y"+number(y,6)+" F"+number(f)+"\n";};
    for (std::size_t i=0;i<9;++i) {
        const auto& p=s.grid.points[i];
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
            auto point=[&](int k)->const GridPoint& {return s.grid.points[pass==0?strip*3+k:k*3+strip];};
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
    return decode(out,"Calibration coverage source");
}
}
