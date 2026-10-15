#include "desktop/job.h"
#include "desktop/drawing.h"
#include "io/input_edit.h"
#include "io/sessions.h"
#include "io/files.h"
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <cmath>
using namespace lean;
void require(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
template<class F> void rejects(F f,const char* message){try{f();}catch(const std::exception&){return;}throw std::runtime_error(message);}
int main(int argc,char** argv){
    try{
        require(argc==2,"artifact directory required");
        const auto dir=std::filesystem::path(argv[1])/"workflow";std::filesystem::create_directories(dir);
        const auto input=dir/"editable.gcode";
        auto source=decode("G21 G90\nG0 Z2\nG0 X0 Y0\nG1 Z-1 F200\nG1 X10 Y10\nG0 Z2\n");
        Settings s;s.outside=Outside::inside_only;
        auto p=drawing::prepare(source,s);
        require(p.xmax==10 && p.zmin==-1 && p.zmax==2,"drawing bounds");
        require(p.segments.front().xy_known==false,"unknown XY must not be invented");
        auto arc=decode("G21 G90\nG0 Z2\nG0 X0 Y0\nG1 Z-1 F200\nG2 X10 Y0 I5 J0\n");
        auto a=drawing::prepare(arc,s);
        require(a.segments.size()>60 && a.xmax==10,"native arc samples");
        auto rel=decode("G21 G90\nG0 Z2\nG0 X0 Y0\nG1 Z-1 F200\nG91\nG1 X10 Y10\n");
        s.convert_paths=true;require(drawing::prepare(rel,s).xmax==10,"relative preview");s.convert_paths=false;
        auto servo=decode("G21 G90\nM3 S180\nG0 X0 Y0\nM3 S90\nG1 X10 Y10 F100\n");
        s.servo_pen=true;auto sp=drawing::prepare(servo,s);require(!sp.zmin && sp.segments.back().drawing,"servo-only preview");s.servo_pen=false;
        auto invalid=drawing::prepare(decode("G92 X1\n"),s);require(invalid.segments.empty() && invalid.note.find("unavailable")!=std::string::npos,"invalid preview diagnostic");
        std::string large="G21 G90\nG0 Z2\nG0 X0 Y0\nG1 Z-1 F200\n";
        for(int i=0;i<100000;++i)large+="G1 X"+std::to_string(i%100)+" Y1\n";
        auto bounded=drawing::prepare(decode(large),s);require(bounded.sampled && bounded.segments.size()<=20000,"bounded preview");
        std::vector<std::size_t> mapping{1,2,3,4,4,4};
        auto mapped=drawing::prepare(source,s,mapping);double last=0;
        for(const auto& seg:mapped.segments){require(seg.a.progress>=last-1e-12,"generated progress must not go backwards");last=seg.b.progress;}
        for(const auto* encoding:{"UTF-8","UTF-8 (BOM)","UTF-16 LE (BOM)","UTF-16 BE (BOM)"}){
            auto unicode=decode("; Ação \xf0\x9f\x96\x8a\r\nG0 X1\r\n");unicode.encoding=encoding;
            const auto round=decode(files::encode_source(unicode));require(round.text==unicode.text && round.encoding==encoding,"encoding round trip");
        }
        source.encoding="UTF-16 LE (BOM)";
        files::save_document(input,files::encode_source(source),true);source=files::load(input);
        auto edited=source.text;edited.replace(edited.find("X10"),3,"X12");
        auto saved=files::save_input(input,source,edited);require(saved.text==edited && saved.encoding==source.encoding,"save input");
        bool found=false;for(const auto& f:std::filesystem::directory_iterator(dir))if(f.path().filename().string().starts_with("editable.gcode.before-edit.")){
            if(files::load(f.path()).text==source.text)found=true;
        }
        require(found,"original backup");
        rejects([&]{files::save_input(input,source,"stale");},"external modification must block save");
        require(files::load(input).text==edited,"stale save preserved disk");
        std::stop_source cancel;cancel.request_stop();
        rejects([&]{files::save_input(input,saved,"cancelled",cancel.get_token());},"cancel before save");
        auto second=dir/"second.gcode";files::save_document(second,source.text,true);
        auto s2=s;s2.x.offset_max=5;s2.x.maximum=120;
        std::vector<sessions::Entry> entries{{input,s,std::make_shared<const Source>(saved),{}},{second,s2,std::make_shared<const Source>(files::load(second)),{}}};
        auto archive=sessions::serialize(entries);auto restored=sessions::parse(archive);
        require(restored.size()==2 && restored[1].settings.x.offset_max==5 && restored[1].settings.x.maximum==120,"independent calibration persistence");
        files::save_document(second,source.text+"; changed\n",true);
        restored=sessions::parse(archive);require(restored[1].status.find("SOURCE CHANGED")!=std::string::npos,"source change detection");
        std::filesystem::remove(second);restored=sessions::parse(archive);
        require(restored[0].source && !restored[1].source,"one missing input must not break other files");
        rejects([&]{sessions::parse(archive.substr(0,archive.size()-3));},"truncated saved job rejected");
        rejects([&]{sessions::parse(archive+"junk");},"trailing saved job rejected");
        job::Request q;q.source=std::make_shared<const Source>(saved);q.settings=s;q.revision=7;
        auto result=job::execute(q);require(result.calculated && result.calculated->result.success && !result.calculated->after.segments.empty(),"job comparison snapshot");
        auto old=result.calculated;q.source=std::make_shared<const Source>(decode("G92 X0\n"));
        auto bad=job::execute(q);require(bad.calculated && !bad.calculated->result.success && old->result.success,"independent result errors");
        std::cout<<"Drawing, input editing and saved-job contracts passed.\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
