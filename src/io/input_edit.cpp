#include "input_edit.h"
#include "files.h"
#include "core/parser.h"
#include <cstdint>
namespace lean::files {
std::string encode_source(const Source& source){
    const auto checked=decode(source.text);
    (void)checked;
    if(source.encoding=="UTF-8")return source.text;
    if(source.encoding=="UTF-8 (BOM)")return "\xef\xbb\xbf"+source.text;
    const bool little=source.encoding=="UTF-16 LE (BOM)";
    if(!little && source.encoding!="UTF-16 BE (BOM)")throw std::runtime_error("Unknown input encoding.");
    std::string bytes=little?"\xff\xfe":"\xfe\xff";
    const auto unit=[&](std::uint32_t c){
        bytes+=static_cast<char>(little?c&255:c>>8);
        bytes+=static_cast<char>(little?c>>8:c&255);
    };
    for(std::size_t i=0;i<source.text.size();){
        auto c=static_cast<unsigned char>(source.text[i++]);
        std::uint32_t cp=c;
        int n=0;
        if(c>=0xf0){cp=c&7;n=3;}else if(c>=0xe0){cp=c&15;n=2;}else if(c>=0xc0){cp=c&31;n=1;}
        for(int j=0;j<n;++j)cp=(cp<<6)|(static_cast<unsigned char>(source.text[i++])&63);
        if(cp<0x10000)unit(cp);else{cp-=0x10000;unit(0xd800+(cp>>10));unit(0xdc00+(cp&1023));}
    }
    if(bytes.size()>max_input_bytes)throw std::runtime_error("Edited input exceeds 32 MiB in its original encoding.");
    return bytes;
}
Source save_input(const std::filesystem::path& path,const Source& expected,std::string_view edited,std::stop_token stop){
    auto current=load(path,stop);
    if(current.text!=expected.text || current.encoding!=expected.encoding || current.byte_count!=expected.byte_count)
        throw std::runtime_error("Input changed on disk. Reopen it before saving; your draft is retained in Edit input.");
    auto updated=decode(edited,expected.name);updated.encoding=expected.encoding;
    const auto bytes=encode_source(updated);
    updated.byte_count=bytes.size();
    detail::check_cancel(stop);
    if(updated.text==expected.text)return current;
    auto backup=path;bool found=false;
    for(int i=1;i<=1000;++i){backup=path;backup+=".before-edit."+std::to_string(i)+".bak";if(!std::filesystem::exists(backup)){found=true;break;}}
    if(!found)throw std::runtime_error("Too many input backups; move old .before-edit backups before saving.");
    // Once the backup is published, finish replacement without cancellation.
    save_document(backup,encode_source(current),false);
    const auto latest=load(path);
    if(latest.text!=current.text || latest.encoding!=current.encoding)
        throw std::runtime_error("Input changed during save. Replacement stopped; backup and editor draft retained.");
    save_document(path,bytes,true);
    return updated;
}
}
