#include "sessions.h"
#include "files.h"
#include "profiles.h"
#include "input_edit.h"
#include "core/parser.h"
#include <charconv>
#include <fstream>
namespace lean::sessions {
namespace {
constexpr std::size_t archive_limit=max_bytes+20*1024*1024;
void field(std::string& out,std::string_view value){out+=std::to_string(value.size())+"\n";out+=value;out+='\n';}
std::string_view take(std::string_view& text){
    const auto end=text.find('\n');if(end==text.npos)throw std::runtime_error("Truncated saved job.");
    std::size_t count{};auto r=std::from_chars(text.data(),text.data()+end,count);
    if(r.ec!=std::errc{} || r.ptr!=text.data()+end || count>archive_limit)throw std::runtime_error("Invalid saved-job field size.");
    text.remove_prefix(end+1);
    if(count>=text.size() || text[count]!='\n')throw std::runtime_error("Truncated saved-job field.");
    auto value=text.substr(0,count);text.remove_prefix(count+1);return value;
}
}
std::string serialize(const std::vector<Entry>& entries){
    if(entries.empty() || entries.size()>max_files)throw std::runtime_error("A saved job requires 1 to 16 files.");
    std::string out="GCLEAN-JOBS 1\n";field(out,std::to_string(entries.size()));std::size_t total=0;
    for(const auto& entry:entries){
        if(!entry.source)throw std::runtime_error("Remove or reopen missing inputs before saving the job.");
        total+=entry.source->byte_count;if(total>max_bytes)throw std::runtime_error("Job sources exceed 64 MiB.");
        field(out,files::utf8_path(std::filesystem::absolute(entry.path)));
        field(out,profiles::serialize({"Job calibration",entry.settings}));
        field(out,files::encode_source(*entry.source));
    }
    if(out.size()>archive_limit)throw std::runtime_error("Saved job is too large.");
    return out;
}
std::vector<Entry> parse(std::string_view text,std::stop_token stop){
    if(text.size()>archive_limit || !text.starts_with("GCLEAN-JOBS 1\n"))throw std::runtime_error("Unsupported saved-job format.");
    text.remove_prefix(14);auto size=take(text);std::size_t count{};
    auto r=std::from_chars(size.data(),size.data()+size.size(),count);
    if(r.ec!=std::errc{} || r.ptr!=size.data()+size.size() || !count || count>max_files)throw std::runtime_error("Invalid job file count.");
    std::vector<Entry> entries;std::size_t total=0;
    for(std::size_t i=0;i<count;++i){
        detail::check_cancel(stop);Entry entry;
        const auto path_text=take(text);
        entry.path=std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(path_text.data()),path_text.size()));
        if(!entry.path.is_absolute())throw std::runtime_error("Saved job source path must be absolute.");
        entry.settings=profiles::parse(take(text)).settings;
        auto bytes=take(text);total+=bytes.size();if(total>max_bytes)throw std::runtime_error("Job sources exceed 64 MiB.");
        auto expected=decode(bytes);
        try {
            auto current=files::load(entry.path,stop);
            entry.status=current.text==expected.text && current.encoding==expected.encoding?"Ready (restored settings)":"SOURCE CHANGED - review and recalculate";
            entry.source=std::make_shared<const Source>(std::move(current));
        }catch(const std::exception& e){detail::check_cancel(stop);entry.status=std::string("Cannot open: ")+e.what();}
        entries.push_back(std::move(entry));
    }
    if(!text.empty())throw std::runtime_error("Unexpected trailing saved-job data.");
    total=0;for(const auto& e:entries)if(e.source)total+=e.source->byte_count;
    if(total>max_bytes)throw std::runtime_error("Current job sources exceed 64 MiB.");
    return entries;
}
std::vector<Entry> load(const std::filesystem::path& path,std::stop_token stop){
    const auto size=std::filesystem::file_size(path);if(size>archive_limit)throw std::runtime_error("Saved job exceeds size limit.");
    std::ifstream in(path,std::ios::binary);std::string text(static_cast<std::size_t>(size),'\0');
    if(!in.read(text.data(),static_cast<std::streamsize>(text.size())))throw std::runtime_error("Cannot read complete saved job.");
    detail::check_cancel(stop);return parse(text,stop);
}
void save(const std::filesystem::path& path,const std::vector<Entry>& entries,std::stop_token stop){
    auto text=serialize(entries);detail::check_cancel(stop);files::save_document(path,text,false);
}
}
