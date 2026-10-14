#include "profiles.h"
#include "files.h"
#include <charconv>
#include <cmath>
#include <fstream>
#include <map>
#include <stdexcept>
#include <variant>

namespace lean::profiles {
namespace {
constexpr std::size_t limit = 1024 * 1024;
using Value = std::variant<std::monostate, double, bool, std::string>;
[[noreturn]] void fail(const std::string& message) { throw std::runtime_error("Settings file: " + message); }

// Our versioned documents deliberately use one flat object with primitive
// fields. Nested objects/arrays are rejected, not silently partially read.
class Object {
    std::string input_;
    std::size_t at_{};
    std::map<std::string, Value> fields_;
    void space() { while (at_ < input_.size() && (input_[at_] == ' ' || input_[at_] == '\t' || input_[at_] == '\r' || input_[at_] == '\n')) ++at_; }
    bool accept(char c) { space(); if (at_ < input_.size() && input_[at_] == c) { ++at_; return true; } return false; }
    void expect(char c) { if (!accept(c)) fail(std::string("expected '") + c + "'."); }
    unsigned hex4() {
        unsigned value = 0;
        for (int i = 0; i < 4; ++i) {
            if (at_ == input_.size()) fail("truncated Unicode escape.");
            const char c = input_[at_++];
            const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (d < 0) fail("invalid Unicode escape.");
            value = value * 16 + static_cast<unsigned>(d);
        }
        return value;
    }
    std::string string() {
        expect('"'); std::string out;
        while (at_ < input_.size()) {
            const unsigned char c = static_cast<unsigned char>(input_[at_++]);
            if (c == '"') return out;
            if (c < 32) fail("unescaped control character.");
            if (c != '\\') { out += static_cast<char>(c); continue; }
            if (at_ == input_.size()) fail("truncated escape.");
            switch (input_[at_++]) {
            case '"': out += '"'; break; case '\\': out += '\\'; break; case '/': out += '/'; break;
            case 'b': out += '\b'; break; case 'f': out += '\f'; break; case 'n': out += '\n'; break;
            case 'r': out += '\r'; break; case 't': out += '\t'; break;
            case 'u': {
                auto cp = hex4();
                if (cp >= 0xd800 && cp <= 0xdbff) {
                    if (input_.substr(at_, 2) != "\\u") fail("missing low surrogate.");
                    at_ += 2; const auto low = hex4();
                    if (low < 0xdc00 || low > 0xdfff) fail("invalid low surrogate.");
                    cp = 0x10000 + ((cp - 0xd800) << 10) + low - 0xdc00;
                } else if (cp >= 0xdc00 && cp <= 0xdfff) fail("unpaired surrogate.");
                if (cp == 0) fail("NUL is not supported.");
                if (cp < 0x80) out += static_cast<char>(cp);
                else if (cp < 0x800) { out += static_cast<char>(0xc0 | (cp >> 6)); out += static_cast<char>(0x80 | (cp & 63)); }
                else if (cp < 0x10000) { out += static_cast<char>(0xe0 | (cp >> 12)); out += static_cast<char>(0x80 | ((cp >> 6) & 63)); out += static_cast<char>(0x80 | (cp & 63)); }
                else { out += static_cast<char>(0xf0 | (cp >> 18)); out += static_cast<char>(0x80 | ((cp >> 12) & 63)); out += static_cast<char>(0x80 | ((cp >> 6) & 63)); out += static_cast<char>(0x80 | (cp & 63)); }
                break;
            }
            default: fail("unknown escape.");
            }
        }
        fail("unclosed string.");
    }
    Value value() {
        space(); if (at_ == input_.size()) fail("missing value.");
        if (input_[at_] == '"') return string();
        for (const auto& [token, value] : {std::pair<std::string_view, Value>{"true", true}, {"false", false}, {"null", std::monostate{}}}) {
            if (std::string_view(input_).substr(at_).starts_with(token)) { at_ += token.size(); return value; }
        }
        const auto start = at_;
        if (input_[at_] == '-') ++at_;
        const auto digit = [&] { return at_ < input_.size() && input_[at_] >= '0' && input_[at_] <= '9'; };
        if (!digit()) fail("invalid number or unsupported value.");
        if (input_[at_] == '0') ++at_; else while (digit()) ++at_;
        if (at_ < input_.size() && input_[at_] == '.') { ++at_; if (!digit()) fail("missing fractional digits."); while (digit()) ++at_; }
        if (at_ < input_.size() && (input_[at_] == 'e' || input_[at_] == 'E')) {
            ++at_; if (at_ < input_.size() && (input_[at_] == '+' || input_[at_] == '-')) ++at_;
            if (!digit()) fail("missing exponent digits."); while (digit()) ++at_;
        }
        double number{};
        const auto parsed = std::from_chars(input_.data() + start, input_.data() + at_, number);
        if (parsed.ec != std::errc{} || parsed.ptr != input_.data() + at_ || !std::isfinite(number)) fail("invalid finite number.");
        return number;
    }
public:
    explicit Object(std::string_view json) {
        if (json.size() > limit) fail("exceeds 1 MiB.");
        input_ = decode(json).text;
        expect('{');
        if (!accept('}')) for (;;) {
            auto key = string(); expect(':'); auto field = value();
            if (!fields_.emplace(std::move(key), std::move(field)).second) fail("duplicate field.");
            if (accept('}')) break; expect(',');
        }
        space(); if (at_ != input_.size()) fail("trailing content.");
    }
    template<class T> T take(const std::string& key) {
        const auto it = fields_.find(key);
        if (it == fields_.end() || !std::holds_alternative<T>(it->second)) fail("missing or incorrect field: " + key);
        auto result = std::get<T>(it->second); fields_.erase(it); return result;
    }
    std::optional<double> optional(const std::string& key) {
        const auto it = fields_.find(key);
        if (it != fields_.end() && std::holds_alternative<std::monostate>(it->second)) { fields_.erase(it); return {}; }
        return take<double>(key);
    }
    bool optional_bool(const std::string& key, bool fallback) { return fields_.contains(key) ? take<bool>(key) : fallback; }
    void version(const char* kind) {
        if (take<double>("schema_version") != 1 || take<std::string>("kind") != kind) fail("unsupported schema or document kind.");
    }
    void finish() { if (!fields_.empty()) fail("unknown field: " + fields_.begin()->first); }
};

std::string quote(std::string_view value) {
    decode(value); // Reject malformed UTF-8 before publishing.
    constexpr char hex[] = "0123456789abcdef";
    std::string out = "\"";
    for (unsigned char c : value) {
        if (c == '"' || c == '\\') { out += '\\'; out += static_cast<char>(c); }
        else if (c < 32) { out += "\\u00"; out += hex[c >> 4]; out += hex[c & 15]; }
        else out += static_cast<char>(c);
    }
    return out + '"';
}
std::string optional(std::optional<double> value) { return value ? decimal(*value) : "null"; }
void valid_name(const std::string& name) { if (name.empty() || name.size() > 256) fail("profile name must contain 1..256 UTF-8 bytes."); }
void valid_preferences(const Preferences& p) {
    if (p.window_width < 320 || p.window_width > 10000 || p.window_height < 240 || p.window_height > 10000) fail("window size must be 320..10000 by 240..10000 pixels.");
    if (p.default_profile.size() > 4096) fail("default profile path is too long.");
}
} // namespace

std::string decimal(double value) {
    if (!std::isfinite(value)) fail("nonfinite number.");
    char buffer[64]; const auto converted = std::to_chars(buffer, buffer + sizeof buffer, value);
    if (converted.ec != std::errc{}) fail("number formatting failed.");
    return {buffer, converted.ptr};
}
std::string serialize(const Profile& p) {
    validate_settings(p.settings); valid_name(p.name); const auto& s = p.settings;
    std::string out = "{\n  \"schema_version\":6,\n  \"kind\":\"gc-lean-profile\",\n  \"name\":" + quote(p.name);
    const auto field = [&](const std::string& key, double value) { out += ",\n  " + quote(key) + ":" + decimal(value); };
    field("x_min", s.x.minimum); field("x_max", s.x.maximum); field("x_offset_min", s.x.offset_min); field("x_offset_max", s.x.offset_max);
    field("y_min", s.y.minimum); field("y_max", s.y.maximum); field("y_offset_min", s.y.offset_min); field("y_offset_max", s.y.offset_max);
    field("source_up", s.source_up); field("drawing_z_max", s.drawing_z_max);
    out += ",\n  \"override_up\":" + optional(s.override_up) + ",\n  \"override_down\":" + optional(s.override_down);
    out += ",\n  \"minimum_z\":" + optional(s.minimum_z) + ",\n  \"maximum_z\":" + optional(s.maximum_z);
    out += ",\n  \"frequency\":" + quote(s.frequency == Frequency::continuous ? "continuous" : "pen_down");
    out += ",\n  \"assume_mm_absolute\":" + std::string(s.assume_mm_absolute ? "true" : "false");
    out += ",\n  \"skip_redundant_lifts\":" + std::string(s.skip_redundant_lifts ? "true" : "false");
    out += ",\n  \"surface\":" + quote(s.surface == Surface::smooth ? "smooth" : s.surface == Surface::grid ? "grid" : "plane");
    out += ",\n  \"subdivide\":" + std::string(s.subdivide ? "true" : "false");
    field("segment_length", s.segment_length); field("z_error", s.z_error);
    out += ",\n  \"outside\":" + quote(s.outside==Outside::ask?"ask":s.outside==Outside::inside_only?"inside_only":s.outside==Outside::edge?"edge":"slope");
    out += ",\n  \"protect_travel\":" + std::string(s.protect_travel?"true":"false");
    out += ",\n  \"local_influence\":" + std::string(s.local_influence?"true":"false");
    field("clearance",s.clearance);field("contact_z",s.contact_z);field("smoothing",s.smoothing);
    out += ",\n  \"convert_paths\":" + std::string(s.convert_paths?"true":"false");
    out += ",\n  \"servo_pen\":" + std::string(s.servo_pen?"true":"false");
    field("arc_tolerance",s.arc_tolerance);field("servo_up",s.servo_up);field("servo_down",s.servo_down);
    out += ",\n  \"drawing_feed\":" + optional(s.drawing_feed) + ",\n  \"travel_feed\":" + optional(s.travel_feed);
    out += ",\n  \"lowering_feed\":" + optional(s.lowering_feed) + ",\n  \"lifting_feed\":" + optional(s.lifting_feed);
    out += ",\n  \"z_speed_limit\":" + optional(s.z_speed_limit);
    out += ",\n  \"preserve_arcs\":" + std::string(s.preserve_arcs?"true":"false");
    out += ",\n  \"allow_arc_mismatch\":" + std::string(s.allow_arc_mismatch?"true":"false");
    field("arc_z_tolerance",s.arc_z_tolerance);
    const auto& g=s.grid;
    field("grid_rows",static_cast<double>(g.rows));field("grid_columns",static_cast<double>(g.columns));
    field("grid_xmin",g.xmin);field("grid_xmax",g.xmax);field("grid_ymin",g.ymin);field("grid_ymax",g.ymax);
    out += ",\n  \"grid_pinned\":" + std::string(g.pinned ? "true" : "false");
    field("archive_count",static_cast<double>(g.archived.size()));
    const auto points=[&](const std::vector<GridPoint>& points,const std::string& prefix) {
        for(std::size_t i=0;i<points.size();++i) {
            const auto key=prefix+std::to_string(i)+"_";const auto&p=points[i];
            field(key+"nx",p.nominal_x);field(key+"ny",p.nominal_y);field(key+"x",p.x);field(key+"y",p.y);field(key+"z",p.z);
            out+=",\n  "+quote(key+"measured")+":"+(p.measured?"true":"false");
            out+=",\n  "+quote(key+"confirmed")+":"+(p.confirmed?"true":"false");
        }
    };
    points(g.points,"point_");points(g.archived,"archive_");
    return out + "\n}\n";
}
Profile parse(std::string_view json) {
    Object object(json); const double version=object.take<double>("schema_version"); const auto kind=object.take<std::string>("kind");
    if(!((version==1 && kind=="gc-lean-plane-profile") || ((version==2 || version==3 || version==4 || version==5 || version==6) && kind=="gc-lean-profile"))) fail("unsupported schema or document kind."); Profile p;
    p.name = object.take<std::string>("name"); valid_name(p.name); auto& s = p.settings;
    s.x = {object.take<double>("x_min"), object.take<double>("x_max"), object.take<double>("x_offset_min"), object.take<double>("x_offset_max")};
    s.y = {object.take<double>("y_min"), object.take<double>("y_max"), object.take<double>("y_offset_min"), object.take<double>("y_offset_max")};
    s.source_up = object.take<double>("source_up"); s.drawing_z_max = object.take<double>("drawing_z_max");
    s.override_up = object.optional("override_up"); s.override_down = object.optional("override_down");
    s.minimum_z = object.optional("minimum_z"); s.maximum_z = object.optional("maximum_z");
    const auto frequency = object.take<std::string>("frequency");
    if (frequency != "continuous" && frequency != "pen_down") fail("unknown correction frequency.");
    s.frequency = frequency == "continuous" ? Frequency::continuous : Frequency::pen_down;
    s.assume_mm_absolute = object.take<bool>("assume_mm_absolute");
    s.skip_redundant_lifts = object.optional_bool("skip_redundant_lifts", false);
    if(version>=2) {
        const auto surface=object.take<std::string>("surface");
        if(surface!="plane" && surface!="grid" && !(version>=3 && surface=="smooth"))fail("unknown surface.");
        s.surface=surface=="smooth"?Surface::smooth:surface=="grid"?Surface::grid:Surface::plane;
        s.subdivide=object.take<bool>("subdivide");s.segment_length=object.take<double>("segment_length");s.z_error=object.take<double>("z_error");
        const auto count=[&](const std::string& key,std::size_t minimum,std::size_t maximum) {
            const double n=object.take<double>(key);if(n<static_cast<double>(minimum)||n>static_cast<double>(maximum)||std::floor(n)!=n)fail("invalid count: "+key);return static_cast<std::size_t>(n);
        };
        auto&g=s.grid;g.rows=count("grid_rows",2,16);g.columns=count("grid_columns",2,16);
        g.xmin=object.take<double>("grid_xmin");g.xmax=object.take<double>("grid_xmax");g.ymin=object.take<double>("grid_ymin");g.ymax=object.take<double>("grid_ymax");g.pinned=object.take<bool>("grid_pinned");
        const auto archived=count("archive_count",0,2048);
        const auto points=[&](std::vector<GridPoint>& points,std::size_t n,const std::string& prefix) {
            points.clear();points.reserve(n);
            for(std::size_t i=0;i<n;++i) {
                const auto key=prefix+std::to_string(i)+"_";GridPoint p;
                p.nominal_x=object.take<double>(key+"nx");p.nominal_y=object.take<double>(key+"ny");p.x=object.take<double>(key+"x");p.y=object.take<double>(key+"y");p.z=object.take<double>(key+"z");
                p.measured=object.take<bool>(key+"measured");p.confirmed=object.take<bool>(key+"confirmed");points.push_back(p);
            }
        };
        points(g.points,g.rows*g.columns,"point_");points(g.archived,archived,"archive_");
    } else s.grid=make_grid(2,2,s.x.minimum,s.x.maximum,s.y.minimum,s.y.maximum);
    if(version>=3){
        const auto outside=object.take<std::string>("outside");
        if(outside!="ask"&&outside!="inside_only"&&outside!="edge"&&outside!="slope")fail("unknown outside policy.");
        s.outside=outside=="ask"?Outside::ask:outside=="inside_only"?Outside::inside_only:outside=="edge"?Outside::edge:Outside::slope;
        s.protect_travel=object.take<bool>("protect_travel");s.local_influence=object.take<bool>("local_influence");
        s.clearance=object.take<double>("clearance");s.contact_z=object.take<double>("contact_z");s.smoothing=object.take<double>("smoothing");
    }
    if(version>=4) {
        s.convert_paths=object.take<bool>("convert_paths");s.servo_pen=object.take<bool>("servo_pen");
        s.arc_tolerance=object.take<double>("arc_tolerance");s.servo_up=object.take<double>("servo_up");s.servo_down=object.take<double>("servo_down");
    }
    if(version>=5) {
        s.drawing_feed=object.optional("drawing_feed");s.travel_feed=object.optional("travel_feed");
        s.lowering_feed=object.optional("lowering_feed");s.lifting_feed=object.optional("lifting_feed");
        s.z_speed_limit=object.optional("z_speed_limit");
    }
    if(version>=6) {
        s.preserve_arcs=object.take<bool>("preserve_arcs");
        s.allow_arc_mismatch=object.take<bool>("allow_arc_mismatch");
        s.arc_z_tolerance=object.take<double>("arc_z_tolerance");
    }
    object.finish(); validate_settings(s); return p;
}
std::string serialize(const Preferences& p) {
    valid_preferences(p);
    return "{\n  \"schema_version\":1,\n  \"kind\":\"gc-lean-preferences\",\n  \"window_width\":" + std::to_string(p.window_width) +
        ",\n  \"window_height\":" + std::to_string(p.window_height) + ",\n  \"sync_scrolling\":" + (p.sync_scrolling ? "true" : "false") +
        ",\n  \"default_profile\":" + quote(p.default_profile) + "\n}\n";
}
Preferences parse_preferences(std::string_view json) {
    Object object(json); object.version("gc-lean-preferences"); Preferences p;
    const double width = object.take<double>("window_width"), height = object.take<double>("window_height");
    if (width < 320 || width > 10000 || height < 240 || height > 10000 || width != std::floor(width) || height != std::floor(height)) fail("invalid window dimensions.");
    p.window_width = static_cast<int>(width); p.window_height = static_cast<int>(height);
    p.sync_scrolling = object.take<bool>("sync_scrolling"); p.default_profile = object.take<std::string>("default_profile");
    object.finish(); valid_preferences(p); return p;
}
std::string read(const std::filesystem::path& path) {
    const auto size = std::filesystem::file_size(path);
    if (size > limit) fail("exceeds 1 MiB.");
    std::ifstream file(path, std::ios::binary); std::string bytes(static_cast<std::size_t>(size), '\0');
    if (!file.read(bytes.data(), static_cast<std::streamsize>(size)) || file.peek() != std::char_traits<char>::eof()) fail("could not read complete file.");
    return bytes;
}
void save(const std::filesystem::path& path, std::string_view json, bool replace) {
    if (json.size() > limit) fail("exceeds 1 MiB.");
    files::save_document(path, json, replace);
}
} // namespace lean::profiles
