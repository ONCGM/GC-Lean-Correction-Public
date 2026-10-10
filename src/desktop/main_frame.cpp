#include "main_frame.h"
#include "io/files.h"

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/filedlg.h>
#include <wx/listctrl.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/notebook.h>
#include <wx/panel.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/splitter.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/thread.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <sstream>
#include <stdexcept>

wxDEFINE_EVENT(EVT_CORRECTION_DONE, wxThreadEvent);
namespace {
constexpr int calculate_id = wxID_HIGHEST + 1;
constexpr int example_id = wxID_HIGHEST + 2;
wxString text(std::string_view value)
{
    return wxString::FromUTF8(value.data(), value.size());
}
wxString value(std::optional<double> number)
{
    return number ? text(lean::number(*number)) : wxString("-");
}
wxString preview(std::string_view content)
{
    constexpr std::size_t limit = 200'000;
    auto length = std::min(content.size(), limit);
    while (length > 0 && length < content.size() &&
           (static_cast<unsigned char>(content[length]) & 0xc0) == 0x80) --length;
    auto result = text(content.substr(0, length));
    if (length < content.size())
        result += "\n\n[Preview shortened for responsiveness. Export includes the complete output.]";
    return result;
}
std::filesystem::path path_from_wx(const wxString& path)
{
#ifdef _WIN32
    return std::filesystem::path(path.ToStdWstring());
#else
    return std::filesystem::u8path(path.ToStdString(wxConvUTF8));
#endif
}
wxTextCtrl* read_only(wxWindow* parent)
{
    return new wxTextCtrl(parent, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                          wxTE_MULTILINE | wxTE_READONLY | wxTE_DONTWRAP);
}
} // namespace

// Virtual rows avoid creating hundreds of thousands of native row objects.
class ChangeList final : public wxListCtrl {
public:
    explicit ChangeList(wxWindow* parent)
        : wxListCtrl(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                     wxLC_REPORT | wxLC_VIRTUAL | wxLC_SINGLE_SEL)
    {
        const char* labels[] = {"Source", "Output", "N", "X", "Y",
                                "Original Z", "Requested Z", "Written Z", "Result"};
        for (int i = 0; i < 9; ++i)
            InsertColumn(i, labels[i], wxLIST_FORMAT_LEFT, i == 8 ? 170 : (i < 3 ? 65 : 100));
        SetToolTip("Double-click an entry to view its output line.");
    }
    void set_result(std::shared_ptr<const lean::Result> result)
    {
        result_ = std::move(result);
        SetItemCount(result_ ? static_cast<long>(result_->changes.size()) : 0);
        Refresh();
    }
protected:
    wxString OnGetItemText(long item, long column) const override
    {
        if (!result_ || item < 0 || static_cast<std::size_t>(item) >= result_->changes.size()) return {};
        const auto& c = result_->changes[static_cast<std::size_t>(item)];
        switch (column) {
        case 0: return std::to_string(c.source_line);
        case 1: return std::to_string(c.output_line);
        case 2: return c.source_n ? wxString(std::to_string(*c.source_n)) : wxString("-");
        case 3: return value(c.x);
        case 4: return value(c.y);
        case 5: return value(c.original_z);
        case 6: return text(lean::number(c.requested_z, 6));
        case 7: return value(c.written_z);
        case 8: return text(c.reason + (c.inserted ? " (added Z)" : ""));
        default: return {};
        }
    }
private:
    std::shared_ptr<const lean::Result> result_;
};

MainFrame::MainFrame()
    : wxFrame(nullptr, wxID_ANY, "GC Lean Correction")
{
    auto* file_menu = new wxMenu;
    file_menu->Append(wxID_OPEN, "&Open...\tCtrl+O");
    file_menu->Append(wxID_SAVE, "&Export...\tCtrl+S");
    file_menu->AppendSeparator();
    file_menu->Append(wxID_EXIT, "E&xit");
    auto* job_menu = new wxMenu;
    job_menu->Append(calculate_id, "&Calculate\tF5");
    job_menu->Append(example_id, "Load &example calibration");
    auto* menus = new wxMenuBar;
    menus->Append(file_menu, "&File"); menus->Append(job_menu, "&Job");
    SetMenuBar(menus);
    CreateStatusBar();

    auto* panel = new wxPanel(this);
    auto* outer = new wxBoxSizer(wxVERTICAL);
    auto* toolbar = new wxBoxSizer(wxHORIZONTAL);
    open_ = new wxButton(panel, wxID_OPEN, "Open G-code...");
    calculate_ = new wxButton(panel, calculate_id, "Calculate");
    cancel_ = new wxButton(panel, wxID_CANCEL, "Cancel");
    export_ = new wxButton(panel, wxID_SAVE, "Export...");
    for (auto* button : {open_, calculate_, cancel_, export_})
        toolbar->Add(button, 0, wxRIGHT, 8);
    toolbar->AddStretchSpacer();
    toolbar->Add(new wxStaticText(panel, wxID_ANY, "Plane compensation | millimeters"),
                 0, wxALIGN_CENTER_VERTICAL);
    outer->Add(toolbar, 0, wxEXPAND | wxALL, 12);
    path_label_ = new wxStaticText(panel, wxID_ANY, "Open a file to begin.",
                                  wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_MIDDLE);
    path_label_->SetMinSize(wxSize(0, -1));
    outer->Add(path_label_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);

    auto* splitter = new wxSplitterWindow(panel, wxID_ANY, wxDefaultPosition,
                                          wxDefaultSize, wxSP_LIVE_UPDATE);
    auto* settings_panel = new wxScrolledWindow(splitter);
    settings_panel->SetScrollRate(0, FromDIP(12));
    auto* left = new wxBoxSizer(wxVERTICAL);
    auto* example = new wxButton(settings_panel, example_id, "Load example calibration");
    left->Add(example, 0, wxEXPAND | wxALL, 8);

    auto* plane = new wxStaticBoxSizer(wxVERTICAL, settings_panel, "Plane calibration (mm)");
    auto* grid = new wxFlexGridSizer(3, 6, 6);
    grid->AddGrowableCol(1); grid->AddGrowableCol(2);
    for (const auto* label : {"", "X", "Y"})
        grid->Add(new wxStaticText(plane->GetStaticBox(), wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
    const auto add_field = [&](wxWindow* parent, Field field, const wxString& label) {
        auto* control = new wxTextCtrl(parent, wxID_ANY, "", wxDefaultPosition, FromDIP(wxSize(90, -1)));
        control->SetName(label);
        control->SetToolTip(label + " (mm). Use a dot for decimal values.");
        fields_[field] = control;
        return control;
    };
    const char* plane_labels[] = {"Coordinate minimum", "Coordinate maximum",
                                 "Offset at minimum", "Offset at maximum"};
    for (std::size_t row = 0; row < 4; ++row) {
        grid->Add(new wxStaticText(plane->GetStaticBox(), wxID_ANY, plane_labels[row]),
                  0, wxALIGN_CENTER_VERTICAL);
        grid->Add(add_field(plane->GetStaticBox(), static_cast<Field>(row),
                  "X " + wxString(plane_labels[row])), 1, wxEXPAND);
        grid->Add(add_field(plane->GetStaticBox(), static_cast<Field>(row + 4),
                  "Y " + wxString(plane_labels[row])), 1, wxEXPAND);
    }
    plane->Add(grid, 0, wxEXPAND | wxALL, 8);
    auto* zero = new wxButton(plane->GetStaticBox(), wxID_ANY, "Zero the four offsets");
    plane->Add(zero, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
    left->Add(plane, 0, wxEXPAND | wxALL, 8);

    auto* heights = new wxStaticBoxSizer(wxVERTICAL, settings_panel, "Source pen heights (mm)");
    auto* height_grid = new wxFlexGridSizer(2, 6, 6);
    height_grid->AddGrowableCol(1);
    height_grid->Add(new wxStaticText(heights->GetStaticBox(), wxID_ANY, "Pen-up Z"), 0, wxALIGN_CENTER_VERTICAL);
    height_grid->Add(add_field(heights->GetStaticBox(), source_up, "Source pen-up Z"), 1, wxEXPAND);
    height_grid->Add(new wxStaticText(heights->GetStaticBox(), wxID_ANY, "Drawing Z at or below"), 0, wxALIGN_CENTER_VERTICAL);
    height_grid->Add(add_field(heights->GetStaticBox(), drawing_max, "Drawing Z threshold"), 1, wxEXPAND);
    heights->Add(height_grid, 0, wxEXPAND | wxALL, 8);
    auto* profile_help = new wxStaticText(heights->GetStaticBox(), wxID_ANY,
        "Other heights are rejected. Original drawing depth changes are preserved unless overridden.");
    profile_help->Wrap(FromDIP(340));
    heights->Add(profile_help, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
    left->Add(heights, 0, wxEXPAND | wxALL, 8);

    auto* limits = new wxStaticBoxSizer(wxVERTICAL, settings_panel, "Optional overrides and limits (mm)");
    auto* limit_grid = new wxFlexGridSizer(2, 6, 6);
    limit_grid->AddGrowableCol(1);
    const auto toggle_row = [&](const char* label, Field field, wxCheckBox*& check) {
        check = new wxCheckBox(limits->GetStaticBox(), wxID_ANY, label);
        limit_grid->Add(check, 0, wxALIGN_CENTER_VERTICAL);
        limit_grid->Add(add_field(limits->GetStaticBox(), field, label), 1, wxEXPAND);
    };
    toggle_row("Override pen-up Z", override_up, up_enabled_);
    toggle_row("Override drawing Z", override_down, down_enabled_);
    toggle_row("Minimum corrected Z", min_z, minimum_enabled_);
    toggle_row("Maximum corrected Z", max_z, maximum_enabled_);
    limits->Add(limit_grid, 0, wxEXPAND | wxALL, 8);
    left->Add(limits, 0, wxEXPAND | wxALL, 8);

    frequency_ = new wxChoice(settings_panel, wxID_ANY);
    frequency_->Append("Continuous: every drawing endpoint");
    frequency_->Append("Simple: pen-down Z commands only");
    frequency_->SetName("Correction frequency");
    left->Add(frequency_, 0, wxEXPAND | wxALL, 8);
    assumptions_ = new wxCheckBox(settings_panel, wxID_ANY, "Assume mm / absolute if omitted");
    left->Add(assumptions_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
    auto* scope = new wxStaticText(settings_panel, wxID_ANY,
        "This version: absolute G0/G1 paths, separate lift/lower commands, and drawing inside the rectangle. "
        "Use the same work frame as the file. Pen-up clearance is not checked.");
    scope->Wrap(FromDIP(365));
    left->Add(scope, 0, wxEXPAND | wxALL, 8);
    settings_panel->SetSizer(left);
    settings_panel->FitInside();

    auto* right = new wxPanel(splitter);
    auto* right_layout = new wxBoxSizer(wxVERTICAL);
    summary_ = new wxStaticText(right, wxID_ANY, "No calculation yet.");
    right_layout->Add(summary_, 0, wxEXPAND | wxALL, 8);
    notebook_ = new wxNotebook(right, wxID_ANY);
    changes_ = new ChangeList(notebook_);
    messages_ = read_only(notebook_);
    input_preview_ = read_only(notebook_);
    output_preview_ = read_only(notebook_);
    notebook_->AddPage(changes_, "Changes");
    notebook_->AddPage(messages_, "Messages");
    notebook_->AddPage(input_preview_, "Input");
    notebook_->AddPage(output_preview_, "Output");
    right_layout->Add(notebook_, 1, wxEXPAND | wxALL, 8);
    right->SetSizer(right_layout);
    splitter->SetMinimumPaneSize(FromDIP(300));
    splitter->SplitVertically(settings_panel, right, FromDIP(420));
    outer->Add(splitter, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
    panel->SetSizer(outer);

    set_settings(lean::Settings{});
    for (auto* field : fields_)
        field->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { invalidate(); });
    for (auto* check : {up_enabled_, down_enabled_, minimum_enabled_, maximum_enabled_, assumptions_})
        check->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { invalidate(); update_buttons(); });
    frequency_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { invalidate(); });
    zero->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        for (auto field : {x_low, x_high, y_low, y_high}) fields_[field]->ChangeValue("0");
        invalidate();
    });
    Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { open_file(); }, wxID_OPEN);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { open_file(); }, wxID_OPEN);
    Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { calculate(); }, calculate_id);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { calculate(); }, calculate_id);
    Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { export_file(); }, wxID_SAVE);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { export_file(); }, wxID_SAVE);
    Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { invalidate(); SetStatusText("Calculation cancelled."); }, wxID_CANCEL);
    Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { set_settings(lean::example_settings()); }, example_id);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { set_settings(lean::example_settings()); }, example_id);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { Close(); }, wxID_EXIT);
    Bind(EVT_CORRECTION_DONE, &MainFrame::receive, this);
    changes_->Bind(wxEVT_LIST_ITEM_ACTIVATED, [this](wxListEvent& event) {
        if (!completed_ || event.GetIndex() < 0) return;
        const auto index = static_cast<std::size_t>(event.GetIndex());
        if (index >= completed_->result.changes.size()) return;
        const auto line = completed_->result.changes[index].output_line;
        notebook_->SetSelection(3);
        const auto position = output_preview_->XYToPosition(0, static_cast<long>(line - 1));
        if (position != wxInvalidTextCoord) output_preview_->ShowPosition(position);
    });
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& event) {
        worker_.request_stop();
        if (worker_.joinable()) worker_.join();
        event.Skip();
    });
    SetMinSize(FromDIP(wxSize(980, 600)));
    SetClientSize(FromDIP(wxSize(1240, 790)));
    Centre();
}

MainFrame::~MainFrame()
{
    // Join while the frame still exists: the worker may queue its completion
    // event here, but it never accesses controls or outlives their owner.
    worker_.request_stop();
    if (worker_.joinable()) worker_.join();
}

void MainFrame::update_buttons()
{
    open_->Enable(!busy_);
    calculate_->Enable(source_ && !busy_);
    cancel_->Enable(busy_);
    const bool ready = completed_ && completed_->result.success &&
                       completed_->revision == revision_ && !busy_;
    export_->Enable(ready);
    GetMenuBar()->Enable(wxID_OPEN, !busy_);
    GetMenuBar()->Enable(wxID_SAVE, ready);
    GetMenuBar()->Enable(calculate_id, source_ && !busy_);
    fields_[override_up]->Enable(up_enabled_->GetValue());
    fields_[override_down]->Enable(down_enabled_->GetValue());
    fields_[min_z]->Enable(minimum_enabled_->GetValue());
    fields_[max_z]->Enable(maximum_enabled_->GetValue());
}

void MainFrame::invalidate()
{
    ++revision_;
    worker_.request_stop();
    completed_.reset();
    changes_->set_result({});
    output_preview_->Clear();
    messages_->Clear();
    summary_->SetLabel(source_ ? "Settings/input changed. Calculate to prepare a new output." : "No calculation yet.");
    SetStatusText(source_ ? "Ready to calculate." : "Open a G-code file.");
    update_buttons();
}

void MainFrame::set_settings(const lean::Settings& s)
{
    const double values[] = {s.x.minimum, s.x.maximum, s.x.offset_min, s.x.offset_max,
        s.y.minimum, s.y.maximum, s.y.offset_min, s.y.offset_max, s.source_up, s.drawing_z_max,
        s.override_up.value_or(2), s.override_down.value_or(-11.5),
        s.minimum_z.value_or(-15), s.maximum_z.value_or(5)};
    for (std::size_t i = 0; i < field_count; ++i) fields_[i]->ChangeValue(text(lean::number(values[i])));
    up_enabled_->SetValue(s.override_up.has_value());
    down_enabled_->SetValue(s.override_down.has_value());
    minimum_enabled_->SetValue(s.minimum_z.has_value());
    maximum_enabled_->SetValue(s.maximum_z.has_value());
    assumptions_->SetValue(s.assume_mm_absolute);
    frequency_->SetSelection(s.frequency == lean::Frequency::continuous ? 0 : 1);
    invalidate();
}

lean::Settings MainFrame::read_settings() const
{
    const auto numeric = [&](Field field) {
        auto input = fields_[field]->GetValue();
        input.Trim(true).Trim(false);
        const auto string = input.ToStdString(wxConvUTF8);
        auto begin = string.data();
        if (!string.empty() && string[0] == '+') ++begin;
        double result{};
        const auto converted = std::from_chars(begin, string.data() + string.size(),
                                               result, std::chars_format::fixed);
        if (converted.ec != std::errc{} || converted.ptr != string.data() + string.size() ||
            !std::isfinite(result)) {
            fields_[field]->SetFocus();
            throw std::runtime_error(fields_[field]->GetName().ToStdString(wxConvUTF8) +
                                     " needs a valid decimal number, using a dot.");
        }
        return result;
    };
    lean::Settings s;
    s.x = {numeric(x_min), numeric(x_max), numeric(x_low), numeric(x_high)};
    s.y = {numeric(y_min), numeric(y_max), numeric(y_low), numeric(y_high)};
    s.source_up = numeric(source_up);
    s.drawing_z_max = numeric(drawing_max);
    if (up_enabled_->GetValue()) s.override_up = numeric(override_up);
    if (down_enabled_->GetValue()) s.override_down = numeric(override_down);
    if (minimum_enabled_->GetValue()) s.minimum_z = numeric(min_z);
    if (maximum_enabled_->GetValue()) s.maximum_z = numeric(max_z);
    s.frequency = frequency_->GetSelection() == 0 ? lean::Frequency::continuous : lean::Frequency::pen_down;
    s.assume_mm_absolute = assumptions_->GetValue();
    return s;
}

void MainFrame::open_file()
{
    if (busy_) return;
    wxFileDialog dialog(this, "Open original G-code", "", "",
        "G-code files (*.gcode;*.nc;*.tap)|*.gcode;*.nc;*.tap|All files (*.*)|*.*",
        wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (dialog.ShowModal() != wxID_OK) return;
    try {
        const auto path = path_from_wx(dialog.GetPath());
        auto source = std::make_shared<const lean::Source>(lean::files::load(path));
        input_path_ = path;
        source_ = std::move(source);
        invalidate();
        path_label_->SetLabel(dialog.GetPath() + " | " + text(source_->encoding));
        path_label_->SetToolTip(dialog.GetPath());
        input_preview_->ChangeValue(preview(source_->text));
        notebook_->SetSelection(2);
        SetStatusText("Input loaded. Check calibration and pen heights, then Calculate.");
        Layout();
    } catch (const std::exception& error) {
        wxMessageBox(text(error.what()), "Open failed", wxOK | wxICON_ERROR, this);
    }
}

void MainFrame::calculate()
{
    if (!source_ || busy_) return;
    try {
        auto completion = std::make_shared<Completion>();
        completion->settings = read_settings();
        completion->revision = revision_;
        completion->source = source_;
        completed_.reset();
        changes_->set_result({});
        output_preview_->Clear(); messages_->Clear();
        auto event = std::make_unique<wxThreadEvent>(EVT_CORRECTION_DONE);
        event->SetPayload(completion);
        busy_ = true;
        summary_->SetLabel("Calculating from the original input...");
        update_buttons();
        worker_ = std::jthread([this, completion, event = std::move(event)](std::stop_token stop) mutable {
            completion->result = lean::calculate(*completion->source, completion->settings, stop);
            // wxQueueEvent transfers ownership; the main thread handles the UI.
            wxQueueEvent(this, event.release());
        });
    } catch (const std::exception& error) {
        busy_ = false;
        update_buttons();
        wxMessageBox(text(error.what()), "Cannot calculate", wxOK | wxICON_ERROR, this);
    }
}

void MainFrame::receive(wxThreadEvent& event)
{
    if (worker_.joinable()) worker_.join();
    busy_ = false;
    const auto completion = event.GetPayload<std::shared_ptr<Completion>>();
    if (completion->revision != revision_) {
        summary_->SetLabel("Calculation discarded after settings changed or cancellation. Calculate again when ready.");
        update_buttons();
        return;
    }
    completed_ = completion;
    const auto& r = completed_->result;
    std::string diagnostics;
    for (const auto& d : r.diagnostics)
        diagnostics += (d.error ? "ERROR" : "NOTE") +
            (d.line ? " | source line " + std::to_string(d.line) : "") + ": " + d.message + "\n\n";
    if (!r.source_z_levels.empty()) {
        diagnostics += "Observed source Z values (up to 100 distinct): ";
        for (double z : r.source_z_levels) diagnostics += lean::number(z) + " ";
        diagnostics += "\n";
    }
    if (r.x_min && r.y_min)
        diagnostics += "\nSource XY bounds (all moves): X " + lean::number(*r.x_min) +
            " to " + lean::number(*r.x_max) + "; Y " + lean::number(*r.y_min) +
            " to " + lean::number(*r.y_max) + " mm.\n";
    messages_->ChangeValue(text(diagnostics));
    if (r.success) {
        changes_->set_result(std::shared_ptr<const lean::Result>(completed_, &completed_->result));
        output_preview_->ChangeValue(preview(r.output));
        const std::string summary =
            std::to_string(r.replaced) + " Z words written | " + std::to_string(r.inserted) +
            " Z words added | " + std::to_string(r.clamped) + " clamped\nDrawing Z: " +
            lean::number(*r.drawing_min) + " to " + lean::number(*r.drawing_max) + " mm";
        summary_->SetLabel(text(summary));
        notebook_->SetSelection(0);
        SetStatusText(r.clamped ? "Ready to export. Review the clamped lines in Changes." :
                                 "Output validated. Ready to export to a new file.");
    } else {
        summary_->SetLabel(r.cancelled ? "Calculation cancelled." : "Calculation blocked. See Messages for the source line and reason.");
        notebook_->SetSelection(1);
        SetStatusText("No exportable output.");
    }
    update_buttons();
    Layout();
}

void MainFrame::export_file()
{
    if (busy_ || !completed_ || !completed_->result.success || completed_->revision != revision_) return;
    const auto filename = text(lean::files::utf8_path(input_path_.stem())) + ".corrected.gcode";
    wxFileDialog dialog(this, "Export corrected G-code to a new file",
        text(lean::files::utf8_path(input_path_.parent_path())), filename,
        "G-code files (*.gcode)|*.gcode|All files (*.*)|*.*", wxFD_SAVE);
    if (dialog.ShowModal() != wxID_OK) return;
    try {
        lean::files::export_new(input_path_, path_from_wx(dialog.GetPath()),
            *completed_->source, completed_->settings, completed_->result);
        wxMessageBox("Saved:\n" + dialog.GetPath() + "\n\nReport:\n" +
                     dialog.GetPath() + ".report.json",
                     "Export complete", wxOK | wxICON_INFORMATION, this);
        SetStatusText("Exported G-code and report. Original input preserved.");
    } catch (const std::exception& error) {
        wxMessageBox(text(error.what()), "Export failed", wxOK | wxICON_ERROR, this);
    }
}
