#include "core/arcs.h"
#include "core/parser.h"
#include "core/surface.h"
#include "io/files.h"
#include "io/profiles.h"
#include <cmath>
#include <algorithm>
#include <filesystem>
#include <functional>
#include <iostream>
#include <numbers>
#include <random>

using namespace lean;
void require(bool ok,const std::string& message){if(!ok)throw std::runtime_error(message);}
std::string messages(const Result& r){std::string out;for(const auto& d:r.diagnostics)out+=d.message+"\n";return out;}
Result run(const std::string& code,const Settings& s){auto source=decode(code);auto r=calculate(source,s);require(r.success,messages(r));validate_output(source,r);require(source.text==code,"Source changed");return r;}
void fails(const std::string& code,const Settings& s,const std::string& text){auto r=calculate(decode(code),s);require(!r.success && r.output.empty() && messages(r).find(text)!=std::string::npos,"Expected "+text+": "+messages(r));}
template<class F>void rejects(F f){bool rejected=false;try{f();}catch(const std::exception&){rejected=true;}require(rejected,"Tampering accepted");}
const std::string header="G21 G90 G17 G91.1\nG0 Z2\nG0 X10 Y5\nG1 Z-1 F500\n";
int main(int argc,char** argv){
    int count=0,failed=0;
    const auto test=[&](const char* name,std::function<void()> f){++count;try{f();std::cout<<"PASS "<<name<<'\n';}catch(const std::exception& e){++failed;std::cerr<<"FAIL "<<name<<": "<<e.what()<<'\n';}};
    Settings s;s.preserve_arcs=true;s.x={-20,20,0.2,0.2};s.y={-20,20,0,0};
    test("Original G2/G3 XY/I/J/R spelling, comments and line mapping",[&]{
        for(const std::string arc:{"N20 g03 X+5.000 Y10 I-5 J+0 (curve)","G2 X5 Y0 I-5 J0","G3 X5 Y10 R5","G3 X5 Y10 R-5","G3 I-5 J0"}){
            const auto code=header+arc+"\r\nG0 Z2\n";auto r=run(code,s);
            const auto p=detail::parse(r.output,true,{},true);
            require(p.lines.size()==6 && p.lines[4].arc && r.generated_moves==0,"Arc was replaced or split");
            auto original=detail::parse(code,true,{},true);const auto& before=original.lines[4];
            auto expected=arc;expected.insert(before.insert_at," Z-0.8000");
            require(p.lines[4].text==expected && p.lines[4].ending=="\r\n","Non-Z source text changed");
            require(r.output_sources[4]==5 && std::abs(*p.lines[4].z+0.8)<1e-9,"Arc Z or mapping wrong");
            require(messages(r).find("full-path Z error bound")!=std::string::npos,"Missing fit evidence");
        }
    });
    test("Modal full circles, omitted axes and helical source Z",[&]{
        const auto r=run(header+"G3 I-5\nI-5 J0\nX5 Y10 I-5 Z-2\nG0 Z2\n",s);
        const auto p=detail::parse(r.output,true,{},true);
        require(p.lines[4].arc && p.lines[5].arc && p.lines[6].arc,"Modal arc lost");
        require(p.lines[5].text.starts_with("I-5 J0 Z") && p.lines[5].text.find('X')==std::string_view::npos,"Full-circle omitted XY changed");
        require(std::abs(*p.lines[6].z+1.8)<1e-9,"Helical source depth not preserved");
        require(r.x_min==0 && r.x_max==10 && r.y_min==0 && r.y_max==10,"Full-circle bounds omitted extrema");
    });
    test("Tilt mismatch blocks; explicit continuation preserves circle and warns",[&]{
        auto tilted=s;tilted.x.offset_min=0;tilted.x.offset_max=4;
        const auto code=header+"G3 I-5\nG0 Z2\n";
        fails(code,tilted,"Native arc cannot match calibration");
        tilted.allow_arc_mismatch=true;const auto r=run(code,tilted);
        require(messages(r).find("ARC Z MISMATCH ACCEPTED")!=std::string::npos && r.generated_moves==0,"Mismatch not clearly reported");
        const auto p=detail::parse(r.output,true,{},true);
        require(p.lines[4].text.starts_with("G3 I-5 Z") && p.lines[4].arc,"Fallback altered circle");
        require(r.diagnostics.back().line==5 && r.diagnostics.back().warning,"Warning not tied to source arc");
        // Independently inspect a small tilted arc accepted within tolerance.
        tilted.allow_arc_mismatch=false;tilted.x.offset_max=0.001;
        auto good=run(header+"G3 X5 Y10 I-5\n",tilted);
        const auto output=detail::parse(good.output,true,{},true);
        SurfaceModel model(tilted);const auto& arc=*output.lines[4].arc;
        for(int i=0;i<=1000;++i){const double t=i/1000.;const auto [x,y]=arc.point(t);
            const double actual=std::lerp(*output.lines[3].z,*output.lines[4].z,t);
            require(std::abs((-1+model.offset(x,y))-actual)<=tilted.arc_z_tolerance,"Accepted arc exceeds Z tolerance");}
    });
    test("Linear and smooth grids; entire curve checked beyond endpoints",[&]{
        auto grid=s;grid.grid=make_grid(3,3,-20,20,-20,20);grid.outside=Outside::edge;
        for(auto& p:grid.grid.points){p.confirmed=true;p.z=0.2;}
        const auto code=header+"G3 I-5\n";
        for(auto mode:{Surface::grid,Surface::smooth}){
            grid.surface=mode;auto flat=run(code,grid);require(flat.generated_moves==0,"Flat grid split native arc");
            grid.grid.points[4].z=5;fails(code,grid,"Native arc cannot match calibration");
            grid.allow_arc_mismatch=true;require(run(code,grid).generated_moves==0,"Grid mismatch converted arc");
            grid.allow_arc_mismatch=false;grid.grid.points[4].z=0.2;
        }
    });
    test("Interior extrema trigger outside-area decision and boundary mismatch",[&]{
        auto area=s;area.x={0,20,0.2,0.2};area.y={0,20,0,0};
        const auto code=header+"G3 I-10\n";const auto source=decode(code);
        require(needs_area_choice(source,area),"Arc bulge outside area was missed");
        area.outside=Outside::inside_only;fails(code,area,"Native arc cannot match calibration");
        area.allow_arc_mismatch=true;require(run(code,area).generated_moves==0,"Area fallback split arc");
    });
    test("Continue cannot waive malformed XY or invalid modes and pen transitions",[&]{
        auto allow=s;allow.allow_arc_mismatch=true;
        fails(header+"G3 X5 Y10 I-3\n",allow,"Invalid native arc");
        fails(header+"G2 X5 Y10 R1\n",allow,"Invalid radius arc");
        fails(header+"G3 X5 Y10 R5 I-5\n",allow,"I/J or R");
        fails(header+"G3 I-5 Z2\n",allow,"pen-up/down transition");
        fails(header+"G91\nG3 X-5 Y5 I-5\n",allow,"Unsupported G91");
        fails(header+"G18\nG3 X5 Y10 I-5\n",allow,"Unsupported G18");
        fails(header+"G3 X5 X6 Y10 I-5\n",allow,"Repeated word");
        // Rounded but controller-valid I/J is retained verbatim; no radial XY repair.
        const auto rounded=run(header+"G3 X5 Y10.0004 I-5 J0\n",s);
        require(rounded.output.find("X5 Y10.0004 I-5 J0")!=std::string::npos,"Rounded arc geometry rewritten");
    });
    test("Travel clearance is checked around the arc and cannot be waived",[&]{
        auto travel=s;travel.protect_travel=true;travel.allow_arc_mismatch=true;travel.outside=Outside::edge;
        const auto code=header+"G0 Z2\nG3 I-5\n";
        require(run(code,travel).generated_moves==0,"Safe travel arc changed");
        travel.surface=Surface::grid;travel.grid=make_grid(3,3,0,10,0,10);
        for(auto& p:travel.grid.points)p.confirmed=true;
        travel.grid.points[3].z=8;
        fails(code,travel,"Native travel arc clearance cannot be certified");
    });
    test("Feeds use arc length, preserve modal arcs, and restore source feed",[&]{
        auto feeds=s;feeds.drawing_feed=2000;feeds.z_speed_limit=10;
        const auto code=header+"G3 I-5 Z-2\nI-5 Z-3\nG0 Z2\n";
        auto r=run(code,feeds);const auto p=detail::parse(r.output,true,{},true);
        for(int line:{4,5}){
            require(p.lines[line].arc && p.lines[line].motion==3,"Feed pass linearized arc");
            const auto it=std::find_if(r.feed_changes.begin(),r.feed_changes.end(),[&](const auto& f){return f.output_line==static_cast<std::size_t>(line+1);});
            if(line==4)require(it!=r.feed_changes.end() && it->category=="drawing" && it->z_limited,"Full-circle feed category/cap missing");
            std::optional<double> actual;
            for(int j=0;j<=line;++j)if(const auto* f=detail::find_word(p.lines[j],'F'))actual=f->value;
            const double cap=10*std::hypot(2*std::numbers::pi*5,1.0);
            require(actual && *actual<=cap && *actual>cap-0.001,"Z cap used chord instead of arc length");
        }
    });
    test("Servo-only arcs stay native without invented Z; mixed states validated",[&]{
        auto servo=s;servo.servo_pen=true;
        const std::string code="G21 G90 G17\nM3 S180\nG0 X10 Y5\nM3 S90\nG3 I-5 F500\nM3 S180\n";
        const auto r=run(code,servo);require(r.output==code && !r.drawing_min && r.output.find('Z')==std::string::npos,"Servo arc altered or Z invented");
        fails("M3 S180\n"+header+"G3 I-5\n",servo,"states disagree");
    });
    test("Schema migration, tamper/export validation and cancellation",[&]{
        auto settings=s;settings.allow_arc_mismatch=true;settings.arc_z_tolerance=0.02;
        const auto json=profiles::serialize({"native arcs",settings});const auto loaded=profiles::parse(json).settings;
        require(loaded.preserve_arcs && loaded.allow_arc_mismatch && loaded.arc_z_tolerance==0.02,"Native options not persisted");
        auto v5=json;const auto begin=v5.find(",\n  \"preserve_arcs\"");const auto end=v5.find(",\n  \"grid_rows\"",begin);v5.erase(begin,end-begin);
        v5.replace(v5.find("\"schema_version\":6"),18,"\"schema_version\":5");require(!profiles::parse(v5).settings.preserve_arcs,"Old profiles silently changed arc behavior");
        const auto code=header+"G3 I-5\n";const auto source=decode(code);const auto good=run(code,s);
        for(const auto& replacement:{std::pair{"G3 I-5","G2 I-5"},std::pair{"G3 I-5","G3 I-4"}}){auto bad=good;bad.output.replace(bad.output.find(replacement.first),6,replacement.second);rejects([&]{validate_output(source,bad);});}
        auto bad=good;bad.diagnostics.back().message="fit accepted";rejects([&]{validate_output(source,bad);});
        std::stop_source cancelled;cancelled.request_stop();require(calculate(source,s,cancelled.get_token()).cancelled,"Cancellation ignored");
        require(argc==2,"Need artifact directory");const auto dir=std::filesystem::path(argv[1])/("native-arcs-"+std::to_string(std::random_device{}()));std::filesystem::create_directories(dir);
        files::save_document(dir/"original.gcode",code,false);files::export_new(dir/"original.gcode",dir/"native.gcode",source,s,good);
        require(files::load(dir/"native.gcode").text==good.output && files::load(dir/"original.gcode").text==code,"Export changed arc/source");
        std::cout<<"Artifacts: "<<files::utf8_path(dir)<<'\n';
    });
    std::cout<<count-failed<<'/'<<count<<" native arc groups passed\n";return failed?1:0;
}
