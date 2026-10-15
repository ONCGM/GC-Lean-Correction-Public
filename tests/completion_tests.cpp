#include "core/calibration_sample.h"
#include "desktop/job.h"
#include "io/files.h"
#include "io/profiles.h"
#include <cmath>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <stdexcept>

using namespace lean;
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F> void rejects(F f){bool failed=false;try{f();}catch(const std::exception&){failed=true;}require(failed,"invalid sample accepted");}
int main(int argc,char** argv) {
    try {
        require(argc==2 || argc==4,"artifact directory [source profile] required");
        const auto dir=std::filesystem::path(argv[1])/"completion";
        std::filesystem::create_directories(dir);
        Settings s;s.grid=make_grid(3,3,10,110,20,120);s.x={10,110,0,0};s.y={20,120,0,0};
        s.surface=Surface::smooth;s.outside=Outside::edge;
        for(auto& p:s.grid.points){p.confirmed=p.measured=true;p.z=-0.002*p.x;}
        auto source=calibration_sample(s);
        std::istringstream in(source.text);std::string line;double x=0,y=0,z=2;
        int circle=-1,circle_steps=0,crossings=0;bool center_next=false;
        while(std::getline(in,line)) {
            if(line.starts_with("; Circle ") && line.size()>9 && line[9]>='1' && line[9]<='9'){if(circle>=0)require(circle_steps==128,"circle closure/segment count");++circle;circle_steps=0;}
            if(line.starts_with("; Horizontal")){require(circle_steps==128 && circle==8,"nine closed circles");circle=-2;}
            if(line.starts_with("; Center crossing")){center_next=true;continue;}
            if(!line.starts_with("G1 "))continue;
            std::istringstream words(line);std::string word;bool xy=false;
            while(words>>word){if(word[0]=='X'){x=std::stod(word.substr(1));xy=true;}if(word[0]=='Y')y=std::stod(word.substr(1));if(word[0]=='Z')z=std::stod(word.substr(1));}
            if(circle>=0 && xy && z<s.source_up){const auto& p=s.grid.points[circle];require(std::abs(std::hypot(x-p.x,y-p.y)-5)<0.000002,"circle radius");++circle_steps;}
            if(center_next){
                require(xy && z==s.drawing_z_max,"center crossing must draw");
                const int pass=crossings/9,strip=(crossings%9)/3,j=crossings%3;
                const int k=strip%2==0?j:2-j;
                const auto& p=s.grid.points[pass==0?strip*3+k:k*3+strip];
                require(std::abs(x-p.x)<1e-6 && std::abs(y-p.y)<1e-6,"sewing center order");
                ++crossings;center_next=false;
            }
        }
        require(crossings==18 && z==s.source_up,"two center crossings per point and final lift");
        auto result=calculate(source,s);require(result.success,"smooth sample calculation");validate_output(source,result);
        auto wrong=s;wrong.grid=make_grid();rejects([&]{calibration_sample(wrong);});
        wrong=s;wrong.servo_pen=true;rejects([&]{calibration_sample(wrong);});
        wrong=s;wrong.grid.points[4].x+=1;rejects([&]{calibration_sample(wrong);});
        auto base=files::available_name(dir/"paired.gcode",true);
        auto report=base;report+=".report.json";files::save_document(report,"occupied report",false);
        auto next=files::available_name(base,true);require(next!=base,"report-only collision");
        files::save_document(next,"existing output",false);
        auto third=files::available_name(next,true);require(third!=next && third.stem().string().find(".1.1")==std::string::npos,"increment existing suffix");
        require(files::load(next).text=="existing output","preserve existing file");
        std::stop_source stop;stop.request_stop();rejects([&]{files::available_name(base,true,stop.get_token());});
        job::Request q;q.kind=job::Kind::create_sample;q.settings=s;q.destination=dir/"sample.gcode";
        auto made=job::execute(q);require(made.error.empty() && made.loaded && !made.drawing.segments.empty(),"sample worker/save/preview");
        auto again=job::execute(q);require(again.error.empty() && again.request.destination!=made.request.destination,"sample collision counter");
        q={};q.source=made.loaded;q.settings=s;auto calculated=job::execute(q);
        require(calculated.calculated && calculated.calculated->result.success,"sample workflow calculation");
        q.kind=job::Kind::export_gcode;q.snapshot=calculated.calculated;q.input_path=made.request.input_path;q.destination=base;
        auto exported=job::execute(q);require(exported.error.empty() && exported.request.destination!=base,"paired export auto counter");
        auto exported_report=exported.request.destination;exported_report+=".report.json";
        require(std::filesystem::exists(exported_report),"paired report publication");
        require(files::load(report).text=="occupied report","preserve occupied report");
        q.kind=job::Kind::export_csv;q.destination=dir/"sample.csv";
        auto csv=job::execute(q),csv2=job::execute(q);require(csv.error.empty() && csv2.error.empty() && csv.request.destination!=csv2.request.destination,"CSV counters");
        q={};q.kind=job::Kind::save_job;q.destination=dir/"sample.gcjob";
        q.entries={{made.request.input_path,s,made.loaded,{}}};
        auto job1=job::execute(q),job2=job::execute(q);require(job1.error.empty() && job2.error.empty() && job1.request.destination!=job2.request.destination,"saved job counters");
        if(argc==4) {
            const auto evidence=files::load(argv[2]);auto profile=profiles::parse(profiles::read(argv[3])).settings;
            for(double length:{1.0,3.0}) {
                profile.segment_length=length;auto r=calculate(evidence,profile);
                require(r.success,"evidence calculation");validate_output(evidence,r);
                std::cout<<"Evidence max segment "<<length<<" mm: "<<r.line_count<<" source lines, "<<r.generated_moves<<" generated moves, "<<r.output.size()<<" output bytes; Z "<<r.drawing_min.value_or(0)<<".."<<r.drawing_max.value_or(0)<<"\n";
            }
        }
        std::cout<<"Calibration sample and filename-counter contracts passed.\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
