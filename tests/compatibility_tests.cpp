#include "core/correction.h"
#include "core/parser.h"
#include "core/surface.h"
#include "io/files.h"
#include "io/profiles.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <numbers>
#include <random>
#include <stdexcept>
using namespace lean;
void require(bool b,const std::string& m) {if(!b)throw std::runtime_error(m);}
void near(double a,double b,double e=1e-9) {require(std::abs(a-b)<=e,"Coordinate mismatch");}
std::string messages(const Result& r) {std::string s;for(auto& d:r.diagnostics)s+=d.message+"\n";return s;}
Result run(const std::string& text,const Settings& s) {
    const auto source=decode(text);auto r=calculate(source,s);require(r.success,messages(r));
    validate_output(source,r);require(source.text==text,"Original source changed");return r;
}
void fails(const std::string& text,const Settings& s,const std::string& message,std::size_t line=0) {
    const auto r=calculate(decode(text),s);
    require(!r.success && r.output.empty(),"Invalid input exported");
    require(messages(r).find(message)!=std::string::npos,"Expected "+message+": "+messages(r));
    if(line) require(r.diagnostics.back().line==line,"Wrong source diagnostic line");
}
template<class F> void rejects(F f) {bool caught=false;try{f();}catch(const std::exception&){caught=true;}require(caught,"Tampering accepted");}
const std::string header="G21 G90 G17\nG0 Z2\nG0 X10 Y5\nG1 Z-1 F500\n";
int main(int argc,char** argv) {
    int failed=0,count=0;
    const auto test=[&](const char* name,const std::function<void()>& f) {
        ++count;try{f();std::cout<<"PASS "<<name<<'\n';}catch(const std::exception& e){++failed;std::cerr<<"FAIL "<<name<<": "<<e.what()<<'\n';}
    };
    Settings s;s.convert_paths=true;s.x={-20,20,0,0};s.y={-20,20,0,0};
    test("Relative closure, mode changes and Z deltas",[&] {
        const std::string input=header+"G91\nX-2 Y3\nX2\nY-3\nZ-0.5\nG90\nG0 Z2\nM30\n";
        auto corrected=s;corrected.x.offset_max=-2;
        const auto r=run(input,corrected);const auto p=detail::parse(r.output,true);
        near(*p.lines[5].x,8);near(*p.lines[5].y,8);
        near(*p.lines[7].x,10);near(*p.lines[7].y,5);
        near(*p.lines[8].z,-3); // -1.5 original plus -1.5 plane offset.
        require(r.output.find("G91")==std::string::npos,"Relative state leaked into output");
        require(r.output_sources.size()==p.lines.size(),"Missing mapping");
        fails("G21 G91\nG0 X1\n",s,"known absolute starting",2);
    });
    test("CW/CCW arcs, signed radius and chord tolerance",[&] {
        for(const std::string arc:{"G3 X5 Y10 I-5 J0","G2 X5 Y0 I-5 J0","G3 X5 Y10 R5","G3 X5 Y10 R-5"}) {
            const auto input=header+arc+" ; endpoint\nG0 Z2\n";
            const auto r=run(input,s);const auto p=detail::parse(r.output,true);
            double px=10,py=5;std::size_t segments=0;
            const bool major=arc.find("R-5")!=std::string::npos;
            // The major R arc uses the alternate center (10,10).
            const double cx=major?10:5,cy=major?10:5;
            for(std::size_t i=0;i<p.lines.size();++i) if(r.output_sources[i]==5) {
                const auto& l=p.lines[i];require(l.motion==1 && l.x && l.y,"Arc was not linearized");
                const double mx=(px+*l.x)/2,my=(py+*l.y)/2;
                require(std::abs(5-std::hypot(mx-cx,my-cy))<=s.arc_tolerance+1e-9,"Chord exceeds XY tolerance");
                px=*l.x;py=*l.y;++segments;
            }
            near(px,5);near(py,arc.find("Y0")!=std::string::npos?0:10);
            require(segments>1 && r.generated_moves==segments-1,"Wrong added-segment count");
            require(r.output.find("; endpoint")!=std::string::npos,"Lost source comment");
        }
    });
    test("Full circle, modal arc, relative endpoint, helical depth",[&] {
        auto r=run(header+"G3 I-5 J0\nG91\nX-5 Y5 I-5 J0 Z-1\nG90\nG0 Z2\n",s);
        const auto p=detail::parse(r.output,true);double x=0,y=0,z=0;
        for(std::size_t i=0;i<p.lines.size();++i)if(r.output_sources[i]==7){x=*p.lines[i].x;y=*p.lines[i].y;z=*p.lines[i].z;}
        near(x,5);near(y,10);near(z,-2);
        require(r.generated_moves>20,"Full circle missing");
    });
    test("Rejected arc ambiguities, transforms and transition errors",[&] {
        fails(header+"G3 X5 Y10 I-4 J0\n",s,"radii disagree",5);
        fails(header+"G3 X5 Y10 R1\n",s,"Invalid radius",5);
        fails(header+"G3 X5 Y10 R5 I-5\n",s,"either I/J or R",5);
        fails(header+"G3 X5 Y10 I-5 M3\n",s,"Arc blocks",5);
        fails(header+"G3 X5 Y10 I-5 Z2\n",s,"pen-up/down transition",5);
        fails(header+"G90.1\n",s,"Absolute arc centers",5);
        fails(header+"G3 G1 X5 Y10 I-5\n",s,"Conflicting",5);
        fails(header+"G18\nG3 X5 Z10 I-5\n",s,"Unsupported");
        fails(header+"G92 X0\n",s,"Unsupported");
        fails(header+"G20\n",s,"Unsupported");
        fails(header+"M30\nG91.1\n",s,"after M2/M30",6);
    });
    test("Source mapping after arc expansion and export replay",[&] {
        const auto input=header+"G3 X5 Y10 I-5\nG0 Z2\n";
        const auto source=decode(input);const auto r=run(input,s);
        auto bad=r;bad.output.replace(bad.output.find("X10"),3,"X11");
        rejects([&]{validate_output(source,bad);});
        bad=r;bad.output_sources[4]=1;rejects([&]{validate_output(source,bad);});
        bad=r;bad.changes.back().source_line=1;rejects([&]{validate_output(source,bad);});
        auto invalid=input+"G1 Z1\n";fails(invalid,s,"neither pen-up",7);
    });
    test("Owner servo fixture unchanged, configurable S250/S90",[&] {
        require(argc>=2,"Need fixture directory");
        const auto path=std::filesystem::path(argv[1])/"servo-joao.gcode";
        const auto source=files::load(path);auto servo=s;servo.convert_paths=false;
        servo.servo_pen=true;servo.servo_up=250;servo.servo_down=90;
        const auto r=run(source.text,servo);
        require(r.output==source.text && r.changes.empty() && !r.drawing_min,"Servo-only input gained compensation");
        require(r.output.find('Z')==std::string::npos,"Invented servo Z");
        require(!needs_area_choice(source,servo),"Servo-only file incorrectly needs calibration bounds");
        require(argc>=3,"Need export artifact directory");
        const auto dir=std::filesystem::path(argv[2])/("servo-export-"+std::to_string(std::random_device{}()));
        require(std::filesystem::create_directory(dir),"Cannot create isolated export directory");
        const auto output=dir/"servo.gcode";
        files::export_new(path,output,source,servo,r);
        require(files::load(output).text==source.text && files::load(path).text==source.text,"Export changed servo input/output");
        require(std::filesystem::exists(dir/"servo.gcode.report.json"),"Missing servo report");
        rejects([&]{files::export_new(path,output,source,servo,r);});
        std::filesystem::remove(output);std::filesystem::remove(dir/"servo.gcode.report.json");std::filesystem::remove(dir);
        servo.servo_up=180;fails(source.text,servo,"Unmapped servo S250",1);
    });
    test("Servo modal S, range and unknown pen states",[&] {
        auto servo=s;servo.servo_pen=true;
        const std::string input="G21 G90\nS180\nM03\nG0 X0 Y0\nS90\nG1 X2 Y3 F500\nS180\n";
        const auto r=run(input,servo);require(r.output==input,"Modal servo input changed");
        fails("M3 S361\n"+input,servo,"0..360",1);
        fails("M3 S-1\n"+input,servo,"0..360",1);
        fails("M3 S120\n"+input,servo,"Unmapped servo",1);
        fails("M03\n"+input,servo,"known S",1);
        fails("G21 G90\nG0 X0 Y0\n"+input,servo,"established M03",2);
        fails(input+"M5\n",servo,"no configured servo");
    });
    test("Servo arcs and mixed machines with unrelated S commands",[&] {
        auto servo=s;servo.servo_pen=true;
        auto r=run("G21 G90 G17\nM03 S180\nG0 X10 Y5\nM03 S90\nG3 X5 Y10 I-5 F500\nM03 S180\n",servo);
        require(!r.drawing_min && r.generated_moves>0 && r.output.find('Z')==std::string::npos,"Servo arc gained Z");
        const auto mixed="M03 S180\n"+header+"M03 S90\nX9\nG0 Z2\nM03 S180\n";
        r=run(mixed,servo);require(r.drawing_min.has_value(),"Explicit Z not corrected");
        fails("M03 S180\n"+header+"X9\n",servo,"states disagree");
        auto unrelated=s;unrelated.servo_pen=false;
        r=run("M03 S1000\n"+header+"X9\nM05\nG0 Z2\n",unrelated);
        require(r.output.find("M03 S1000")!=std::string::npos,"Unrelated spindle changed");
    });
    test("Grid and smooth integration, profiles and cancellation",[&] {
        auto grid=s;grid.grid=make_grid(2,2,-20,20,-20,20);
        for(auto& point:grid.grid.points){point.confirmed=true;point.measured=true;point.z=point.x*0.01;}
        for(auto surface:{Surface::grid,Surface::smooth}) {
            grid.surface=surface;grid.outside=Outside::edge;
            run(header+"G3 X5 Y10 I-5\nG0 Z2\n",grid);
        }
        auto saved=s;saved.servo_pen=true;saved.servo_up=250;saved.arc_tolerance=0.002;
        const auto json=profiles::serialize({"compatibility",saved});
        require(profiles::serialize(profiles::parse(json))==json,"Profile lost compatibility options");
        auto v3=json;auto a=v3.find(",\n  \"convert_paths\"");auto b=v3.find(",\n  \"grid_rows\"",a);v3.erase(a,b-a);
        v3.replace(v3.find("\"schema_version\":6"),18,"\"schema_version\":3");
        const auto old=profiles::parse(v3);require(!old.settings.servo_pen && !old.settings.convert_paths,"v3 defaults changed");
        std::stop_source cancel;cancel.request_stop();
        require(calculate(decode(header),s,cancel.get_token()).cancelled,"Cancellation ignored");
    });
    std::cout<<count-failed<<'/'<<count<<" compatibility groups passed\n";return failed?1:0;
}
