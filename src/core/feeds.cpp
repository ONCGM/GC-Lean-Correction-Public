#include "feeds.h"
#include "parser.h"
#include <algorithm>
#include <charconv>
#include <cmath>

namespace lean::detail {
bool feeds_enabled(const Settings& s) {
    return s.drawing_feed || s.travel_feed || s.lowering_feed || s.lifting_feed || s.z_speed_limit;
}
namespace {
std::string decimal(double value) {
    char buffer[512];const auto r=std::to_chars(buffer,buffer+sizeof buffer,value,std::chars_format::fixed);
    if(r.ec!=std::errc{}) throw Failure(0,"Cannot serialize feed.");
    return {buffer,r.ptr};
}
}
Result with_feeds(const Source& source,const Settings& s,std::stop_token stop) {
    // First finish and validate compensation, compatibility and lift optimization.
    // Feeds then use the actual emitted geometry, not the uncorrected source path.
    auto inner=s;
    inner.drawing_feed.reset();inner.travel_feed.reset();inner.lowering_feed.reset();
    inner.lifting_feed.reset();inner.z_speed_limit.reset();
    auto r=calculate(source,inner,stop);
    if(!r.success) return r;
    const auto program=parse(r.output,true,stop,s.preserve_arcs);
    std::string output;output.reserve(r.output.size());
    std::optional<double> base_feed,emitted_feed,servo_s;
    std::optional<int> emitted_motion;
    bool drawing=false,servo_active=false,servo_down=false;
    std::size_t ci=0,converted=0,limited=0;
    std::vector<std::optional<double>> expected_feeds;
    std::vector<std::optional<int>> expected_modes;
    for(std::size_t i=0;i<program.lines.size();++i) {
        check_cancel(stop);
        const auto& l=program.lines[i];
        const auto src=r.output_sources.empty()?i+1:r.output_sources.at(i);
        const auto* fw=find_word(l,'F');
        if(fw) base_feed=fw->value;
        const auto emitted_before=emitted_feed;
        auto mode_after=emitted_motion;
        for(const auto& w:l.words) {
            if(w.letter=='G' && (w.value==0 || w.value==1 || w.value==2 || w.value==3)) mode_after=static_cast<int>(w.value);
            if(w.letter=='G' && w.value==80) mode_after.reset();
            if(w.letter=='M' && w.value==3) servo_active=true;
            if(w.letter=='S') servo_s=w.value;
        }
        if(s.servo_pen && servo_active && servo_s) servo_down=*servo_s==s.servo_down;
        const Change* change=nullptr;
        if(ci<r.changes.size() && r.changes[ci].output_line==i+1) change=&r.changes[ci++];
        if(change && !change->omitted) drawing=change->drawing;
        else if(l.has_z && l.z) drawing=*l.z<=s.drawing_z_max;
        const Line* previous=i?&program.lines[i-1]:nullptr;
        const bool known_xy=previous && previous->x && previous->y && l.x && l.y;
        const bool xy=l.arc.has_value() || ((l.has_x || l.has_y) &&
            (!known_xy || *l.x!=*previous->x || *l.y!=*previous->y));
        const bool known_z=previous && previous->z && l.z;
        const bool zm=l.has_z && (!known_z || *l.z!=*previous->z);
        std::string category="stationary";
        std::optional<double> override_feed;
        if(xy) {
            const bool down=s.servo_pen?servo_down:drawing;
            category=down?"drawing":"travel";
            override_feed=down?s.drawing_feed:s.travel_feed;
        } else if(zm) {
            const bool rising=known_z?*l.z>*previous->z:!drawing;
            category=rising?"lifting":"lowering";
            override_feed=rising?s.lifting_feed:s.lowering_feed;
            if(!known_z && override_feed)
                r.diagnostics.push_back({src,false,"Initial Z direction is unknown; the pen state selects the lift/lower feed. No starting Z is assumed.",true});
        }
        auto target=override_feed;
        if(!target && l.motion && *l.motion>=1 && l.moves) target=base_feed;
        bool z_limited=false;
        if(s.z_speed_limit && zm) {
            double cap=*s.z_speed_limit;
            if(known_z && (!xy || known_xy)) {
                const double dz=std::abs(*l.z-*previous->z);
                const double dx=xy?*l.x-*previous->x:0,dy=xy?*l.y-*previous->y:0;
                if(dz>0) cap=std::min(1e9,*s.z_speed_limit*(std::hypot(l.arc?l.arc->length():std::hypot(dx,dy),dz)/dz));
            } else if(xy) {
                r.diagnostics.push_back({src,false,"Z speed limit uses a conservative path feed because the start position is unknown.",true});
            }
            // Round inward; a rounded-up F must not violate the component limit.
            cap=std::floor(cap*10000)/10000;
            if(cap<0.0001) throw Failure(src,"Z speed limit is below supported feed precision.");
            if(!target || *target>cap) {target=cap;z_limited=true;++limited;}
        }
        const bool rapid=l.moves && l.motion==0 && target.has_value();
        const auto desired_motion=rapid?std::optional<int>(1):l.motion;
        const bool restore_mode=l.moves && mode_after!=desired_motion;
        const bool write_feed=l.moves && desired_motion && *desired_motion>=1 && target &&
            (fw?fw->value!=*target:emitted_before!=target);
        const bool restore_feed=write_feed && !override_feed && !z_limited;
        std::string text;std::size_t pos=0;
        bool found_motion=false;
        for(const auto& w:l.words) {
            text+=l.text.substr(pos,w.begin-pos);
            if(w.letter=='F' && write_feed) text+="F"+decimal(*target);
            else if(w.letter=='G' && (w.value==0 || w.value==1 || w.value==2 || w.value==3)) {
                found_motion=true;
                if(rapid) text+="G1";else text+=l.text.substr(w.begin,w.end-w.begin);
            } else text+=l.text.substr(w.begin,w.end-w.begin);
            pos=w.end;
        }
        if(!found_motion && (rapid || restore_mode)) text+=" G"+std::to_string(*desired_motion);
        if(write_feed && !fw) text+=" F"+decimal(*target);
        text+=l.text.substr(pos);
        emitted_feed=write_feed?target:(fw?std::optional<double>(fw->value):emitted_before);
        emitted_motion=(rapid || restore_mode)?desired_motion:mode_after;
        if(rapid) ++converted;
        if(write_feed || rapid || restore_mode) {
            r.feed_changes.push_back({src,i+1,category,base_feed,emitted_feed,rapid,z_limited,restore_feed || (restore_mode && !rapid)});
            r.diagnostics.push_back({src,false,"Feed control (output line "+std::to_string(i+1)+", "+category+"): "+
                (emitted_feed?"F"+decimal(*emitted_feed):"no modal F")+
                (rapid?"; G0 converted to G1":"")+(z_limited?"; Z component-speed limited":"")+
                (restore_feed || (restore_mode && !rapid)?"; source feed/motion restored":"")+"."});
        }
        if(output.size()+text.size()+l.ending.size()>max_input_bytes)
            throw Failure(src,"Feed-controlled output exceeds 32 MiB.");
        output+=text;output+=l.ending;
        expected_feeds.push_back(emitted_feed);expected_modes.push_back(emitted_motion);
    }
    // Replay checks every original endpoint, including generated surface/arc points.
    // Only G0->G1 conversions and F edits/restoration are allowed by this pass.
    const auto replay=parse(output,true,stop,s.preserve_arcs);
    if(replay.lines.size()!=program.lines.size()) throw Failure(0,"Feed pass changed line mapping.");
    std::optional<double> f;
    for(std::size_t i=0;i<replay.lines.size();++i) {
        check_cancel(stop);const auto& a=program.lines[i];const auto& b=replay.lines[i];
        if(const auto* word=find_word(b,'F')) f=word->value;
        if(a.x!=b.x || a.y!=b.y || a.z!=b.z || a.ending!=b.ending ||
           b.motion!=expected_modes[i] || f!=expected_feeds[i])
            throw Failure(r.output_sources.empty()?i+1:r.output_sources[i],"Feed validation changed geometry, motion mode or modal feed.");
    }
    r.output=std::move(output);
    r.feed_settings=std::make_shared<const Settings>(s);
    r.diagnostics.push_back({0,false,"Feed controls: "+std::to_string(r.feed_changes.size())+
        " feed/motion edits, "+std::to_string(converted)+" G0 moves converted to G1, "+std::to_string(limited)+
        " Z-speed caps. Source modal feeds are restored where overrides end; see feed_changes in the report."});
    return r;
}
void validate_feeds(const Source& source,const Result& result,std::stop_token stop) {
    const auto& s=*result.feed_settings;
    const auto expected=calculate(source,s,stop);
    check_cancel(stop);
    if(!expected.success || !result.success || expected.output!=result.output ||
       make_report(source,s,expected)!=make_report(source,s,result))
        throw Failure(0,"Output validation failed: feed replay differs from source/settings or report.");
}
}
