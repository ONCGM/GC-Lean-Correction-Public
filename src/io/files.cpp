#include "files.h"
#include "core/inspection.h"
#include "core/parser.h"
#include <algorithm>
#include <charconv>
#include <limits>

#include <fstream>
#include <random>
#include <stdexcept>
#include <system_error>

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace lean::files {
namespace fs = std::filesystem;
namespace {
// Only this small adapter needs platform-specific file-publication semantics.
void publish_new(const fs::path& temporary, const fs::path& destination, bool replace = false)
{
#ifdef _WIN32
    // Omitting MOVEFILE_REPLACE_EXISTING makes an existing destination an error.
    if (!MoveFileExW(temporary.c_str(), destination.c_str(), MOVEFILE_WRITE_THROUGH | (replace ? MOVEFILE_REPLACE_EXISTING : 0)))
        throw std::system_error(static_cast<int>(GetLastError()), std::system_category(),
                                "Cannot publish " + utf8_path(destination));
#else
    // Same-directory hard-link publication also refuses existing destinations.
    if (replace) fs::rename(temporary, destination);
    else { fs::create_hard_link(temporary, destination); fs::remove(temporary); }
#endif
}

struct Staging {
    fs::path directory;
    explicit Staging(const fs::path& parent)
    {
        std::random_device random;
        for (int attempt = 0; attempt < 20; ++attempt) {
            auto candidate = parent / (".gc-lean-export-" + std::to_string(random()) +
                                        "-" + std::to_string(random()));
            if (fs::create_directory(candidate)) { directory = std::move(candidate); return; }
        }
        throw std::runtime_error("Could not create an exclusive export staging directory.");
    }
    ~Staging()
    {
        std::error_code ignored;
        // Remove only the known files we created, not arbitrary directory contents.
        fs::remove(directory / "output", ignored);
        fs::remove(directory / "report", ignored);
        fs::remove(directory, ignored);
    }
    Staging(const Staging&) = delete;
    Staging& operator=(const Staging&) = delete;
};

void write_complete(const fs::path& path, std::string_view content, std::stop_token stop = {})
{
    std::ofstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Could not create export staging file.");
    while (!content.empty()) {
        detail::check_cancel(stop);
        const auto size = std::min<std::size_t>(content.size(), 64 * 1024);
        file.write(content.data(), static_cast<std::streamsize>(size));
        if (!file) throw std::runtime_error("Could not write export staging file.");
        content.remove_prefix(size);
    }
    file.flush();
    if (!file) throw std::runtime_error("Could not finish writing export staging file.");
    file.close();
    if (!file) throw std::runtime_error("Could not close export staging file.");
}
} // namespace

std::string utf8_path(const fs::path& path)
{
    const auto text = path.u8string();
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

fs::path available_name(const fs::path& requested, bool paired_report, std::stop_token stop)
{
    auto candidate=fs::absolute(requested);
    const auto parent=candidate.parent_path(), extension=candidate.extension();
    auto base=candidate.stem();
    const auto stem=utf8_path(base);
    std::uint64_t counter=0;
    const auto dot=stem.rfind('.');
    if(dot!=std::string::npos && dot+1<stem.size()) {
        std::uint64_t parsed{};
        auto r=std::from_chars(stem.data()+dot+1,stem.data()+stem.size(),parsed);
        if(r.ec==std::errc{} && r.ptr==stem.data()+stem.size()) {
            counter=parsed; base=base.stem();
        }
    }
    for(int attempt=0;attempt<100000;++attempt) {
        detail::check_cancel(stop);
        auto report=candidate;report+=".report.json";
        if(!fs::exists(candidate) && (!paired_report || !fs::exists(report)))return candidate;
        if(counter==std::numeric_limits<std::uint64_t>::max())
            throw std::runtime_error("Filename counter is exhausted; choose a different name.");
        auto filename=base; filename+="."+std::to_string(++counter);filename+=extension;
        candidate=parent/filename;
    }
    throw std::runtime_error("Too many occupied filenames; choose a different name.");
}

Source load(const fs::path& path, std::stop_token stop)
{
    detail::check_cancel(stop);
    const auto size = fs::file_size(path);
    if (size > max_input_bytes)
        throw std::runtime_error("Input exceeds the supported 32 MiB file size.");
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Could not open input file.");
    std::string bytes(static_cast<std::size_t>(size), '\0');
    for (std::size_t at = 0; at < bytes.size();) {
        detail::check_cancel(stop);
        const auto chunk = std::min<std::size_t>(bytes.size() - at, 64 * 1024);
        if (!file.read(bytes.data() + at, static_cast<std::streamsize>(chunk)))
            throw std::runtime_error("Input changed while reading, or could not be read completely.");
        at += chunk;
    }
    if (file.peek() != std::char_traits<char>::eof())
        throw std::runtime_error("Input changed while reading, or could not be read completely.");
    detail::check_cancel(stop);
    auto source = decode(bytes, utf8_path(path));
    detail::check_cancel(stop);
    return source;
}

void save_document(const fs::path& path, std::string_view text, bool replace)
{
    const auto destination = fs::absolute(path);
    Staging staging(destination.parent_path());
    write_complete(staging.directory / "output", text);
    publish_new(staging.directory / "output", destination, replace);
}

void export_new(const fs::path& input, const fs::path& output,
                const Source& source, const Settings& settings, const Result& result, std::stop_token stop)
{
    if (!result.success) throw std::runtime_error("Calculate successfully before exporting.");
    detail::check_cancel(stop);
    validate_output(source, result, stop);
    const auto input_path = fs::weakly_canonical(input);
    const auto destination = fs::weakly_canonical(output);
    auto report = destination;
    report += ".report.json";
    if (destination == input_path || fs::exists(destination) || fs::exists(report))
        throw std::runtime_error("Choose new output/report filenames. Existing files and the input are never overwritten.");
    if (!fs::is_directory(destination.parent_path()))
        throw std::runtime_error("The export directory does not exist.");
    const auto report_text = make_report(source, settings, result, stop);
    Staging staging(destination.parent_path());
    write_complete(staging.directory / "output", result.output, stop);
    write_complete(staging.directory / "report", report_text, stop);
    // Commit point: after this check finish publication even if cancellation arrives.
    detail::check_cancel(stop);
    publish_new(staging.directory / "output", destination);
    try {
        publish_new(staging.directory / "report", report);
    } catch (const std::exception& error) {
        throw std::runtime_error("G-code was saved at " + utf8_path(destination) +
            ", but the report could not be published. The saved G-code was left intact. " + error.what());
    }
}
void export_csv_new(const fs::path& output, const Source& source,
                    const Result& result, std::stop_token stop)
{
    detail::check_cancel(stop);
    if (!result.success) throw std::runtime_error("Calculate successfully before exporting CSV.");
    validate_output(source, result, stop);
    const auto destination = fs::absolute(output);
    if (fs::exists(destination)) throw std::runtime_error("Choose a new CSV filename; existing files are never overwritten.");
    const auto csv = make_csv(source, result, stop);
    Staging staging(destination.parent_path());
    write_complete(staging.directory / "output", csv, stop);
    detail::check_cancel(stop);
    publish_new(staging.directory / "output", destination);
}
} // namespace lean::files
