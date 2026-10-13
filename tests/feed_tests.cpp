#include "core/correction.h"
#include "core/parser.h"
#include "io/profiles.h"
#include "io/files.h"
#include <cmath>
#include <filesystem>
#include <functional>
#include <iostream>
#include <stdexcept>
using namespace lean;
void require(bool b,const std::string& m){if(!b)throw std::runtime_error(m);}
void near(double a,double b,double e=1e-8){require(std::abs(a-b)<=e,"Feed/value mismatch: "+std::to_string(a)+" vs "+std::to_string(b));}
std::string messages(const Result& r){std::string t;for(auto& d:r.diagnostics)t+=d.message+"\n";return t;}
Result run(const std::string& input,const Settings& s){auto source=decode(input);auto r=calculate(source,s);require(r.success,messages(r));validate_output(source,r);return r;}
template<class F>void rejects(F f){bool caught=false;try{f();}catch(const std::exception&){caught=true;}require(caught,"Invalid value or tampered output accepted");}
std::vector<double> feeds(const Result& r){auto p=detail::parse(r.output,true);double f=0;std::vector<double> values;for(auto& l:p.lines){if(auto w=detail::find_word(l,'F'))f=w->value;values.push_back(f);}return values;}
const std::string stroke="G21 G90\nG0 Z2\nG0 X0 Y0\nG1 Z-1 F500\nX10 Y0\nG0 Z2\nX0 Y0\nG1 Z-1 F600\nX5 Y5\nG0 Z2\n";
int main(int argc,char** argv){
    int count=0,failed=0;
    auto test=[&](const char* name,const std::function<void()>& f){++count;try{f();std::cout<<"PASS "<<name<<'\n';}catch(const std::exception& e){++failed;std::cerr<<"FAIL "<<name<<": "<<e.what()<<'\n';}};
    test("Four categories and modal restoration",[&]{
        Settings s;s.lowering_feed=100;
        auto r=run(stroke,s);auto f=feeds(r);near(f[3],100);near(f[4],500);near(f[7],100);near(f[8],600);
        s.drawing_feed=800;s.travel_feed=1200;s.lifting_feed=400;
        r=run(stroke,s);f=feeds(r);near(f[1],400);near(f[2],1200);near(f[3],100);near(f[4],800);near(f[5],400);near(f[6],1200);
        const auto p=detail::parse(r.output,true);require(p.lines[1].motion==1 && p.lines[6].motion==1,"Controlled G0 was not converted");
        require(!r.feed_changes.empty(),"Missing feed report");
    });
    test("Converted rapid restores implicit G0 and original G1 feed",[&]{
        Settings s;s.lifting_feed=300;
        const auto r=run(stroke,s);const auto p=detail::parse(r.output,true);const auto f=feeds(r);
        require(p.lines[5].motion==1 && p.lines[6].motion==0,"Implicit rapid inherited G1");
        near(f[7],600);near(f[8],600);
        bool restored=false;for(auto& c:r.feed_changes)if(c.output_line==7 && c.restored)restored=true;
        require(restored,"Missing mode-restoration report");
    });
    test("Z component limit uses corrected geometry and preserves XYZ",[&]{
        Settings s;s.x={0,10,0,-10};s.y={0,10,0,0};
        const auto baseline=run(stroke,s);s.z_speed_limit=60;s.drawing_feed=1000;
        const auto r=run(stroke,s);const auto p=detail::parse(r.output,true),b=detail::parse(baseline.output,true);const auto f=feeds(r);
        require(p.lines.size()==b.lines.size(),"Feed pass changed line count");
        bool checked=false;
        for(std::size_t i=0;i<p.lines.size();++i){
            const auto& a=p.lines[i];require(a.x==b.lines[i].x && a.y==b.lines[i].y && a.z==b.lines[i].z,"Feed pass altered geometry");
            if(i && a.moves && a.z && p.lines[i-1].z && *a.z!=*p.lines[i-1].z){
                const auto& prev=p.lines[i-1];const double dz=*a.z-*prev.z;
                const double dx=a.x && prev.x?*a.x-*prev.x:0,dy=a.y && prev.y?*a.y-*prev.y:0;
                require(a.motion==1,"Z-capped move remained rapid");
                require(f[i]*std::abs(dz)/std::hypot(dx,dy,dz)<=60+1e-8,"Z component exceeds limit");checked=true;
            }
        }require(checked,"No actual Z slope tested");
        near(f[4],std::floor(60*std::sqrt(2.0)*10000)/10000);
    });
    test("Feed-only lines, zero-distance moves, comments and omitted lifts",[&]{
        Settings s;s.drawing_feed=900;s.lowering_feed=100;s.skip_redundant_lifts=true;
        const std::string input="G21 G90\r\nG0 Z2\r\nG0 X0 Y0\r\nG1 Z-1 F500\r\nX1 ; keep\r\nG0 Z2 F700\r\nG1 Z-1 F300\r\nF800\r\nX1\r\nX2 ; next\r\nG0 Z2";
        const auto r=run(input,s);require(!r.skipped_lifts.empty(),"Fixture did not skip a lift");
        const auto f=feeds(r);near(f[7],800);near(f[8],800);near(f[9],900);
        require(r.output.find("; keep\r\n")!=std::string::npos && r.output.find("; next\r\n")!=std::string::npos,"Comments/endings changed");
    });
    test("Arc/grid/smooth/clearance generated moves",[&]{
        Settings s;s.convert_paths=true;s.drawing_feed=1200;s.travel_feed=1800;s.z_speed_limit=75;
        s.outside=Outside::edge;s.protect_travel=true;s.contact_z=1;s.clearance=1;
        s.x={0,10,0,3};s.y={0,10,0,0};s.grid=make_grid(2,2,0,10,0,10);
        for(auto& p:s.grid.points){p.confirmed=true;p.measured=true;p.z=p.x*0.3;}
        const std::string input="G21 G90 G17\nG0 Z2\nG0 X10 Y5\nG1 Z-1 F500\nG3 X5 Y10 I-5\nG0 Z2\nG0 X0 Y0\n";
        for(auto mode:{Surface::plane,Surface::grid,Surface::smooth}){s.surface=mode;const auto r=run(input,s);require(r.generated_moves>0 && !r.feed_changes.empty(),"Generated moves not covered");}
    });
    test("Servo-only feeds never change S, dwell or add Z",[&]{
        Settings s;s.servo_pen=true;s.servo_up=250;s.drawing_feed=1000;s.travel_feed=3000;s.lowering_feed=100;s.lifting_feed=200;s.z_speed_limit=50;
        require(argc>=2,"Need fixtures");const auto source=files::load(std::filesystem::path(argv[1])/"servo-joao.gcode");
        const auto r=run(source.text,s);require(!r.drawing_min && r.output.find('Z')==std::string::npos,"Servo gained Z");
        const auto a=detail::parse(source.text,true),b=detail::parse(r.output,true);
        for(std::size_t i=0;i<a.lines.size();++i){
            for(char letter:{'S','P'}){auto x=detail::find_word(a.lines[i],letter),y=detail::find_word(b.lines[i],letter);require(bool(x)==bool(y) && (!x || x->value==y->value),"Servo/dwell changed");}
            require(a.lines[i].x==b.lines[i].x && a.lines[i].y==b.lines[i].y,"Servo XY changed");
        }
    });
    test("Line & Form fixture default-off and custom feed export",[&]{
        require(argc>=2,"Need fixtures");const auto source=files::load(std::filesystem::path(argv[1])/"cube-shade.gcode");
        Settings s;s.source_up=0;s.drawing_z_max=-6;s.x={0,210,0,0};s.y={0,300,0,0};
        const auto baseline=run(source.text,s);require(baseline.feed_changes.empty(),"Disabled feeds edited output");
        s.drawing_feed=1234;s.travel_feed=4321;s.lowering_feed=222;s.lifting_feed=777;
        const auto r=run(source.text,s);const auto p=detail::parse(r.output,true);const auto f=feeds(r);
        near(f[5],777);near(f[6],4321);near(f[7],222);near(f[8],1234);
        const auto b=detail::parse(baseline.output,true);
        for(std::size_t i=0;i<b.lines.size();++i)require(b.lines[i].x==p.lines[i].x && b.lines[i].y==p.lines[i].y && b.lines[i].z==p.lines[i].z,"Line & Form geometry changed");
        require(files::load(std::filesystem::path(argv[1])/"cube-shade.gcode").text==source.text,"Source fixture modified");
    });
    test("Profile migration, invalid speeds, cancellation and tamper detection",[&]{
        Settings s;s.drawing_feed=1000;s.z_speed_limit=33.33333;
        const auto json=profiles::serialize({"feeds",s});require(profiles::serialize(profiles::parse(json))==json,"Feed settings lost");
        auto v4=json;auto a=v4.find(",\n  \"drawing_feed\"");auto b=v4.find(",\n  \"grid_rows\"",a);v4.erase(a,b-a);
        v4.replace(v4.find("\"schema_version\":5"),18,"\"schema_version\":4");require(!profiles::parse(v4).settings.drawing_feed,"Old profile enabled feeds");
        auto invalid=s;invalid.travel_feed=0;rejects([&]{validate_settings(invalid);});invalid=s;invalid.z_speed_limit=std::nan("");rejects([&]{validate_settings(invalid);});
        const auto source=decode(stroke);auto good=run(stroke,s);auto bad=good;
        bad.output.replace(bad.output.find("F1000"),5,"F2000");rejects([&]{validate_output(source,bad);});
        bad=good;bad.feed_changes.front().source_line=999;rejects([&]{validate_output(source,bad);});
        bad=good;bad.output.replace(bad.output.find("X10"),3,"X11");rejects([&]{validate_output(source,bad);});
        std::stop_source cancelled;cancelled.request_stop();require(calculate(source,s,cancelled.get_token()).cancelled,"Cancellation ignored");
    });
    std::cout<<count-failed<<'/'<<count<<" feed groups passed\n";return failed?1:0;
}
