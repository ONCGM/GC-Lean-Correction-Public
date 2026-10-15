#include "core/calibration_sample.h"
#include "desktop/job.h"
#include "io/files.h"
#include "io/profiles.h"
#include <cmath>
#include <filesystem>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>

using namespace lean;
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F> void rejects(F f){bool failed=false;try{f();}catch(const std::exception&){failed=true;}require(failed,"invalid sample accepted");}
void bounded(const Source& source,const Settings& s,const CalibrationSampleOptions& o) {
    const auto plot=drawing::prepare(source,s);
    require(!plot.segments.empty(),"sample has geometry");
    for(const auto& segment:plot.segments)if(segment.xy_known)
        for(const auto& p:{segment.a,segment.b})
            require(p.x>=o.xmin && p.x<=o.xmax && p.y>=o.ymin && p.y<=o.ymax,"sample path crossed plot border");
}
int main(int argc,char** argv) {
    try {
        require(argc==2 || argc==4,"artifact directory [source profile] required");
        const auto dir=std::filesystem::path(argv[1])/"completion";
        std::filesystem::create_directories(dir);
        Settings s;s.grid=make_grid(3,3,10,110,20,120);s.x={10,110,0,0};s.y={20,120,0,0};
        s.surface=Surface::smooth;s.outside=Outside::edge;
        for(auto& p:s.grid.points){p.confirmed=p.measured=true;p.z=-0.002*p.x;}
        auto source=calibration_sample(s);
        const auto options=calibration_sample_defaults(s);
        const auto centers=calibration_sample_centers(options);
        require(centers.xmin==15 && centers.xmax==105 && centers.ymin==25 && centers.ymax==115,"corner circles inset inward");
        bounded(source,s,options);
        std::istringstream in(source.text);std::string line;double x=0,y=0,z=2;
        int circle=-1,circle_steps=0,crossings=0;bool center_next=false;
        while(std::getline(in,line)) {
            if(line.starts_with("; Circle ") && line.size()>9 && line[9]>='1' && line[9]<='9'){if(circle>=0)require(circle_steps==128,"circle closure/segment count");++circle;circle_steps=0;}
            if(line.starts_with("; Horizontal")){require(circle_steps==128 && circle==8,"nine closed circles");circle=-2;}
            if(line.starts_with("; Center crossing")){center_next=true;continue;}
            if(!line.starts_with("G1 "))continue;
            std::istringstream words(line);std::string word;bool xy=false;
            while(words>>word){if(word[0]=='X'){x=std::stod(word.substr(1));xy=true;}if(word[0]=='Y')y=std::stod(word.substr(1));if(word[0]=='Z')z=std::stod(word.substr(1));}
            if(circle>=0 && xy && z<s.source_up){const auto& p=centers.points[circle];require(std::abs(std::hypot(x-p.x,y-p.y)-5)<0.000002,"circle radius");++circle_steps;}
            if(center_next){
                require(xy && z==s.drawing_z_max,"center crossing must draw");
                const int pass=crossings/9,strip=(crossings%9)/3,j=crossings%3;
                const int k=strip%2==0?j:2-j;
                const auto& p=centers.points[pass==0?strip*3+k:k*3+strip];
                require(std::abs(x-p.x)<1e-6 && std::abs(y-p.y)<1e-6,"sewing center order");
                ++crossings;center_next=false;
            }
        }
        require(crossings==18 && z==s.source_up,"two center crossings per point and final lift");
        // Independently check both exact diagonal endpoints in each cell.
        const auto diagonals=decode(source.text.substr(source.text.find("; Diagonal X cell")),"diagonals");
        const auto diagonal_plot=drawing::prepare(decode("G21\nG90\nG17\nG94\n"+diagonals.text,"diagonals"),s);
        int diagonal_count=0;
        for(const auto& segment:diagonal_plot.segments)if(segment.drawing && segment.xy_known && (segment.a.x!=segment.b.x || segment.a.y!=segment.b.y)){
            const int cell=diagonal_count/2, d=diagonal_count%2;
            require(cell<4,"extra diagonal stroke");
            const auto& a=centers.points[(cell/2)*3+cell%2+d];
            const auto& b=centers.points[(cell/2+1)*3+cell%2+1-d];
            require(segment.a.x==a.x && segment.a.y==a.y && segment.b.x==b.x && segment.b.y==b.y,"X must span each full cell");
            ++diagonal_count;
        }
        require(diagonal_count==8,"four cells each have two diagonals");
        auto result=calculate(source,s);require(result.success,"smooth sample calculation");validate_output(source,result);
        auto wrong=s;wrong.grid=make_grid();bounded(calibration_sample(wrong),wrong,calibration_sample_defaults(wrong));
        wrong=s;wrong.servo_pen=true;rejects([&]{calibration_sample(wrong);});
        wrong=s;wrong.grid.points[4].x+=1;
        const auto saved=profiles::serialize(profiles::Profile{"unchanged",wrong});
        const CalibrationSampleOptions custom{-50,130,-40,140,12};
        bounded(calibration_sample(wrong,custom),wrong,custom);
        require(profiles::serialize(profiles::Profile{"unchanged",wrong})==saved,"routine must not move or overwrite measurements");
        auto plane=s;plane.surface=Surface::plane;plane.x={-30,70,0,0};plane.y={-20,90,0,0};
        require(calibration_sample_defaults(plane).xmin==-30,"plane uses current plane bounds");
        bounded(calibration_sample(plane),plane,calibration_sample_defaults(plane));
        for(const auto o:{CalibrationSampleOptions{0,30,0,30,5},CalibrationSampleOptions{-50.1234567,120.8765432,-10.1234567,100.1234567,5},CalibrationSampleOptions{0,90,0,120,15}})
            bounded(calibration_sample(s,o),s,o);
        for(const auto o:{CalibrationSampleOptions{0,100,0,100,4.99},CalibrationSampleOptions{0,29,0,100,5},CalibrationSampleOptions{0,100,0,100,50},CalibrationSampleOptions{100,0,0,100,5},CalibrationSampleOptions{0,std::numeric_limits<double>::infinity(),0,100,5},CalibrationSampleOptions{0,100,0,100,std::numeric_limits<double>::quiet_NaN()}})
            rejects([&]{calibration_sample(s,o);});
        auto base=files::available_name(dir/"paired.gcode",true);
        auto report=base;report+=".report.json";files::save_document(report,"occupied report",false);
        auto next=files::available_name(base,true);require(next!=base,"report-only collision");
        files::save_document(next,"existing output",false);
        auto third=files::available_name(next,true);require(third!=next && third.stem().string().find(".1.1")==std::string::npos,"increment existing suffix");
        require(files::load(next).text=="existing output","preserve existing file");
        std::stop_source stop;stop.request_stop();rejects([&]{files::available_name(base,true,stop.get_token());});
        job::Request q;q.kind=job::Kind::create_sample;q.settings=s;q.destination=dir/"sample.gcode";
        q.sample_options=CalibrationSampleOptions{15,105,25,115,8};
        auto made=job::execute(q);require(made.error.empty() && made.loaded && !made.drawing.segments.empty(),"sample worker/save/preview");
        bounded(*made.loaded,s,*q.sample_options);
        require(profiles::serialize(profiles::Profile{"s",made.request.settings})==profiles::serialize(profiles::Profile{"s",s}),"worker retains calibration settings");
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
