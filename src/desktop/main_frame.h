#pragma once

#include "core/correction.h"
#include "io/profiles.h"
#include "job.h"

#include <wx/frame.h>

#include <array>
#include <filesystem>
#include <memory>
#include <thread>

class wxButton;
class wxCheckBox;
class wxChoice;
class wxNotebook;
class wxStaticText;
class wxTextCtrl;
class ChangeList;
class CodeView;
class MessageView;

class MainFrame final : public wxFrame {
public:
    MainFrame();
    ~MainFrame() override;

private:
    enum Field : std::size_t {
        x_min, x_max, x_low, x_high, y_min, y_max, y_low, y_high,
        source_up, drawing_max, override_up, override_down, min_z, max_z, field_count
    };
    using Completion = lean::job::Snapshot;

    std::array<wxTextCtrl*, field_count> fields_{};
    wxCheckBox *up_enabled_{}, *down_enabled_{}, *minimum_enabled_{},
               *maximum_enabled_{}, *assumptions_{}, *skip_lifts_{};
    wxChoice* frequency_{};
    wxChoice* surface_{};
    lean::Settings advanced_;
    lean::Grid grid_{lean::make_grid()};
    bool subdivide_{};
    double segment_length_{1}, z_error_{0.01};
    wxCheckBox* sync_scroll_{};
    wxButton *open_{}, *calculate_{}, *cancel_{}, *export_{};
    wxStaticText *path_label_{}, *summary_{}, *profile_label_{};
    wxNotebook* notebook_{};
    MessageView* messages_{};
    CodeView *input_preview_{}, *output_preview_{}, *compare_input_{},
             *compare_output_{}, *diff_preview_{};
    ChangeList* changes_{};
    std::shared_ptr<const lean::Source> source_;
    std::shared_ptr<const Completion> completed_;
    std::filesystem::path input_path_;
    std::filesystem::path preferences_path_;
    lean::profiles::Preferences preferences_;
    std::jthread worker_;
    std::size_t revision_{};
    bool busy_{};
    bool closing_{};
    lean::job::Kind operation_{lean::job::Kind::calculate};
    void start_operation(lean::job::Request request);
    void cancel_operation();

    void invalidate();
    void update_buttons();
    void set_settings(const lean::Settings& settings);
    lean::Settings read_settings() const;
    void open_file();
    void calculate();
    void receive(wxThreadEvent& event);
    void inspect_line(std::size_t source_line,std::size_t output_line=0);
    void export_file(bool csv = false);
    void sync_code_scroll(CodeView* source, bool vertical, bool horizontal);
    void load_profile();
    void save_profile();
    void edit_preferences();
    void apply_window_size();
};
