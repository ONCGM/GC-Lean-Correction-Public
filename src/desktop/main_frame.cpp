#include "main_frame.h"
#include "drawing_view.h"
#include "input_editor.h"
#include "code_view.h"
#include "message_view.h"
#include "diagnostics.h"
#include "settings_dialog.h"
#include "grid_dialog.h"
#include "surface_dialog.h"
#include "compatibility_dialog.h"
#include "feed_dialog.h"
#include "calibration_dialog.h"
#include "core/surface.h"
#include "core/calibration_sample.h"
#include <wx/choicdlg.h>
#include "io/files.h"

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/display.h>
#include <wx/dialog.h>
#include <wx/filedlg.h>
#include <wx/hyperlink.h>
#include <wx/listctrl.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/notebook.h>
#include <wx/panel.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/splitter.h>
#include <wx/dcbuffer.h>
#include <wx/settings.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/stc/stc.h>
#include <wx/statusbr.h>
#include <wx/stdpaths.h>
#include <wx/textctrl.h>
#include <wx/thread.h>
#include <wx/utils.h>
#include <wx/wrapsizer.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <chrono>
#include <sstream>
#include <stdexcept>

wxDEFINE_EVENT(EVT_CORRECTION_DONE, wxThreadEvent);
namespace {
// A dedicated painted strip avoids native splitter themes hiding custom sash art.
class MessageResizeGrip final : public wxPanel {
    wxSplitterWindow* splitter_;
    int drag_offset_{};
public:
    MessageResizeGrip(wxWindow* parent, wxSplitterWindow* splitter)
        : wxPanel(parent), splitter_(splitter) {
        SetMinSize(wxSize(-1, FromDIP(16)));
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        SetCursor(wxCursor(wxCURSOR_SIZENS));
        SetName("Resize Messages");
        SetToolTip("Drag these dots up or down to resize Messages.");
        Bind(wxEVT_PAINT, [this](wxPaintEvent&) {
            wxAutoBufferedPaintDC dc(this);
            dc.SetBackground(wxBrush(wxSystemSettings::GetColour(wxSYS_COLOUR_3DFACE)));
            dc.Clear();
            dc.SetPen(*wxTRANSPARENT_PEN);
            dc.SetBrush(wxBrush(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNTEXT)));
            const auto size=GetClientSize();
            for(int offset : {-1,0,1})
                dc.DrawCircle(size.x/2+offset*FromDIP(8),size.y/2,FromDIP(2));
        });
        Bind(wxEVT_SIZE, [this](wxSizeEvent& event) { Refresh(); event.Skip(); });
        Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent& event) {
            const int y=splitter_->ScreenToClient(ClientToScreen(event.GetPosition())).y;
            drag_offset_=y-splitter_->GetSashPosition();
            if(!HasCapture()) CaptureMouse();
        });
        Bind(wxEVT_MOTION, [this](wxMouseEvent& event) {
            if(!HasCapture() || !event.LeftIsDown()) return;
            const int y=splitter_->ScreenToClient(ClientToScreen(event.GetPosition())).y;
            const int minimum=splitter_->GetMinimumPaneSize();
            const int maximum=std::max(minimum,splitter_->GetClientSize().y-minimum-splitter_->GetSashSize());
            splitter_->SetSashPosition(std::clamp(y-drag_offset_,minimum,maximum));
        });
        Bind(wxEVT_LEFT_UP, [this](wxMouseEvent&) { if(HasCapture()) ReleaseMouse(); });
        Bind(wxEVT_MOUSE_CAPTURE_LOST, [](wxMouseCaptureLostEvent&) {});
    }
};

constexpr int calculate_id = wxID_HIGHEST + 1;
constexpr int example_id = wxID_HIGHEST + 2;
constexpr int load_profile_id = wxID_HIGHEST + 3;
constexpr int save_profile_id = wxID_HIGHEST + 4;
constexpr int export_csv_id = wxID_HIGHEST + 5;
constexpr int edit_input_id = wxID_HIGHEST + 6;
constexpr int open_job_id = wxID_HIGHEST + 7;
constexpr int save_job_id = wxID_HIGHEST + 8;
constexpr int remove_file_id = wxID_HIGHEST + 9;
constexpr int calibration_sample_id = wxID_HIGHEST + 10;
constexpr int clear_job_id = wxID_HIGHEST + 11;
constexpr int reset_calibration_id = wxID_HIGHEST + 12;
constexpr int explainer_id = wxID_HIGHEST + 13;

void show_information(wxWindow* parent, bool faq)
{
    wxDialog dialog(parent,wxID_ANY,faq ? "FAQ / Explainer" : "About GC Lean Correction",
                    wxDefaultPosition,wxDefaultSize,wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER);
    auto* layout=new wxBoxSizer(wxVERTICAL);
    const wxString content=faq ?
        "HOW DO I GET STARTED?\n"
        "Open G-code, check the calibration and pen heights, then Calculate. Review Drawing preview, Changes and Messages. Export saves corrected G-code and a matching JSON report to new files. Recalculate after changing input or settings.\n\n"
        "WHAT DOES CALIBRATION CHANGE?\n"
        "Calibration adjusts drawing Z to follow the work surface. Plane mode uses the X/Y slope offsets; grid modes use measured positions and heights. Generated subdivisions follow the existing XY path. This does not fix an incorrect drawing coordinate.\n\n"
        "HOW DO I USE THE CALIBRATION ROUTINE?\n"
        "Choose Export calibration routine below Edit calibration grid. The dialog starts with the current bounds. It draws nine 5 mm-radius circles, horizontal/vertical sewing, and an X in each of the four cells. All strokes stay inside the plot borders.\n"
        "Center inset must be at least 5 mm. At 5 mm the corner circles touch the borders and extend inward. Each dimension must be at least twice the inset plus 20 mm.\n"
        "Save source and preview creates an UNCORRECTED template. Review it, Calculate, then Export for corrected output. Routine options do not move or replace your measured calibration points. Z-axis pen mode is required.\n\n"
        "WHY DOES THE APP ASK ABOUT OUTSIDE-AREA CORRECTION?\n"
        "Some movement leaves the calibrated area. Choose inside-only correction, boundary values or boundary slopes deliberately. Keeping a routine inside its plot borders does not guarantee it is inside a smaller measured calibration area.\n\n"
        "WHAT IS THE DIFFERENCE BETWEEN SETTINGS, PROFILES AND JOBS?\n"
        "Settings controls app preferences such as window size, startup calibration and Diff scrolling. A calibration profile stores processing/calibration settings. A saved job stores source-file references and independent settings for each file; it is not a copy of the source files.\n\n"
        "WHAT DO REMOVE, CLEAR AND RESET DO?\n"
        "Remove selected file removes its entry from the job, without deleting the disk file. Clear job / start fresh closes loaded entries and restores current defaults after confirmation. Reset profile / calibration restores defaults for the current file/settings, leaving other loaded files and saved profiles alone.\n\n"
        "CAN I EDIT THE INPUT?\n"
        "Use Input > Edit here or Edit input. Save back writes the source and keeps a numbered .before-edit backup; Cancel leaves the disk source unchanged. External changes are checked before saving. Recalculate after saving.\n\n"
        "WHY ARE OUTPUT FILENAMES NUMBERED?\n"
        "Existing files are preserved. Collisions use the next .N suffix; corrected G-code and its report share a matching name. Check the displayed saved path.\n\n"
        "WHY IS EXPORT DISABLED?\n"
        "A successful, current calculation is required. Finish or cancel input editing, check Messages for errors, then Calculate again. Review warnings and the corrected preview before plotting.\n\n"
        "DOES THIS APP CONTROL MY MACHINE?\n"
        "No. It prepares and exports files. Send the reviewed output through your usual controller software. The preview is not a physical test of your machine or workpiece."
        :
        "GC Lean Correction\n\n"
        "A Windows G-code preparation tool for pen plotting on tilted or uneven surfaces.\n\n"
        "Apply plane or measured-grid Z correction, inspect before/after paths and line changes, manage calibration profiles and multi-file jobs, and export corrected G-code with reports.\n\n"
        "Built with C++20, wxWidgets and CMake.\n\n"
        "This app prepares files; it does not connect to or control the plotting machine.\n\n"
        "See FAQ / Explainer for the workflow, calibration routine, profiles, jobs and file handling.\n\n"
        "DEVELOPMENT CREDITS\n"
        "ONCGM - project direction and development.\n"
        "Codex - AI-assisted development.";
    auto* body=new wxTextCtrl(&dialog,wxID_ANY,content,wxDefaultPosition,wxDefaultSize,wxTE_MULTILINE|wxTE_READONLY);
    body->SetName(faq ? "Frequently asked questions and workflow explanation" : "About GC Lean Correction");
    layout->Add(body,1,wxEXPAND|wxALL,dialog.FromDIP(12));
    if(!faq)
        layout->Add(new wxHyperlinkCtrl(&dialog,wxID_ANY,"ONCGM - https://github.com/ONCGM","https://github.com/ONCGM"),
                    0,wxLEFT|wxRIGHT|wxBOTTOM,dialog.FromDIP(12));
    auto* close=new wxButton(&dialog,wxID_CANCEL,"Close");
    layout->Add(close,0,wxALIGN_RIGHT|wxLEFT|wxRIGHT|wxBOTTOM,dialog.FromDIP(12));
    dialog.SetSizer(layout);
    const int index=wxDisplay::GetFromWindow(parent);
    const auto area=wxDisplay(index==wxNOT_FOUND?0:index).GetClientArea();
    const auto desired=dialog.FromDIP(faq ? wxSize(720,640) : wxSize(580,440));
    dialog.SetSize(std::min(desired.x,area.width*9/10),std::min(desired.y,area.height*9/10));
    dialog.CentreOnParent();dialog.ShowModal();
}
wxString text(std::string_view value)
{
    return wxString::FromUTF8(value.data(), value.size());
}
wxString value(std::optional<double> number)
{
    return number ? text(lean::number(*number)) : wxString("-");
}
std::filesystem::path path_from_wx(const wxString& path)
{
#ifdef _WIN32
    return std::filesystem::path(path.ToStdWstring());
#else
    return std::filesystem::u8path(path.ToStdString(wxConvUTF8));
#endif
}
} // namespace

// Virtual rows avoid creating hundreds of thousands of native row objects.
class ChangeList final : public wxListCtrl {
public:
    explicit ChangeList(wxWindow* parent)
        : wxListCtrl(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                     wxLC_REPORT | wxLC_VIRTUAL | wxLC_SINGLE_SEL) {
        const char* labels[] = {"Source", "Output", "N", "X", "Y", "Original Z",
                               "Requested Z", "Written Z", "Result", "Messages"};
        for(int i=0;i<10;++i) InsertColumn(i,labels[i],wxLIST_FORMAT_LEFT,
                                          i==9?560:i==8?190:i<3?65:100);
        warning_attr_.SetTextColour(wxColour(145,80,0));
        error_attr_.SetTextColour(wxColour(170,25,25));
        SetToolTip("Double-click a row or press Enter to inspect its line. Critical messages also appear in the bottom Messages panel.");
    }
    void set_result(std::shared_ptr<const lean::Result> result,
                    std::shared_ptr<const lean::preview::Diagnostics> model = {}) {
        result_=std::move(result);
        model_=model ? std::move(model) : std::make_shared<const lean::preview::Diagnostics>();
        count_=result_&&result_->success?result_->changes.size():0;
        SetItemCount(static_cast<long>(count_+model_->extra_lines.size()));Refresh();
    }
    std::size_t source_line(std::size_t row) const {
        if(row<count_)return result_->changes[row].source_line;
        return row-count_<model_->extra_lines.size()?model_->extra_lines[row-count_]:0;
    }
    std::size_t output_line(std::size_t row) const {
        return row<count_?result_->changes[row].output_line:0;
    }
    std::string message(std::size_t row) const {
        const auto it=model_->critical.find(source_line(row));
        return it==model_->critical.end()?std::string{}:it->second;
    }
protected:
    wxString OnGetItemText(long item,long column) const override {
        if(item<0||static_cast<std::size_t>(item)>=count_+model_->extra_lines.size())return {};
        const auto row=static_cast<std::size_t>(item);
        if(column==9)return text(message(row));
        if(row>=count_){
            if(column==0)return source_line(row)?wxString(std::to_string(source_line(row))):wxString("Job");
            if(column==8)return "Diagnostic";
            return "-";
        }
        const auto&c=result_->changes[row];
        switch(column){
        case 0:return std::to_string(c.source_line);
        case 1:return std::to_string(c.output_line);
        case 2:return c.source_n?wxString(std::to_string(*c.source_n)):wxString("-");
        case 3:return value(c.x);case 4:return value(c.y);
        case 5:return value(c.original_z);case 6:return text(lean::number(c.requested_z,6));
        case 7:return value(c.written_z);
        case 8:return text((c.omitted ? "Omitted | " : c.generated ? (c.z_only ? "Generated Z-only | " : "Generated XY | ") : "") + c.reason + (c.inserted?" (added Z)":""));
        default:return {};
        }
    }
    wxListItemAttr* OnGetItemAttr(long item) const override {
        if(item<0)return nullptr;
        const auto it=model_->severity.find(source_line(static_cast<std::size_t>(item)));
        if(it==model_->severity.end())return nullptr;
        return it->second==lean::preview::Severity::error?&error_attr_:&warning_attr_;
    }
private:
    std::shared_ptr<const lean::Result> result_;
    std::shared_ptr<const lean::preview::Diagnostics> model_{std::make_shared<const lean::preview::Diagnostics>()};
    std::size_t count_{};
    mutable wxListItemAttr warning_attr_,error_attr_;
};

MainFrame::MainFrame()
    : wxFrame(nullptr, wxID_ANY, "GC Lean Correction")
{
    std::string startup_message;
    preferences_path_ = path_from_wx(wxStandardPaths::Get().GetUserLocalDataDir()) / "preferences.json";
    try {
        if (std::filesystem::exists(preferences_path_))
            preferences_ = lean::profiles::parse_preferences(lean::profiles::read(preferences_path_));
    } catch (const std::exception& error) {
        startup_message = std::string("Could not load app settings; using defaults. ") + error.what();
    }
    auto* file_menu = new wxMenu;
    file_menu->Append(wxID_OPEN, "&Open...\tCtrl+O");
    file_menu->Append(wxID_SAVE, "&Export...\tCtrl+S");
    file_menu->Append(export_csv_id, "Export affected lines as &CSV...");
    file_menu->Append(edit_input_id, "Edit input G-code...\tCtrl+E");
    file_menu->Append(open_job_id,"Open saved job...");
    file_menu->Append(save_job_id,"Save job as...");
    file_menu->Append(remove_file_id,"Remove selected file from job");
    file_menu->Append(clear_job_id,"Clear job / start fresh...");
    file_menu->AppendSeparator();
    file_menu->Append(wxID_EXIT, "E&xit");
    auto* job_menu = new wxMenu;
    job_menu->Append(calculate_id, "&Calculate\tF5");
    job_menu->Append(example_id, "Load &example calibration");
    job_menu->Append(load_profile_id, "Load calibration &profile...");
    job_menu->Append(save_profile_id, "&Save calibration profile...");
    job_menu->Append(calibration_sample_id, "Create 3x3 calibration sample...");
    job_menu->Append(reset_calibration_id, "Reset profile / calibration...");
    job_menu->AppendSeparator();
    job_menu->Append(wxID_PREFERENCES, "Settings...");
    auto* menus = new wxMenuBar;
    menus->Append(file_menu, "&File"); menus->Append(job_menu, "&Job");
    auto* help_menu=new wxMenu;
    help_menu->Append(explainer_id,"FAQ / Explainer...");
    help_menu->Append(wxID_ABOUT,"About...");
    menus->Append(help_menu,"&Help");
    SetMenuBar(menus);
    CreateStatusBar();

    auto* panel = new wxPanel(this);
    auto* outer = new wxBoxSizer(wxVERTICAL);
    // Keep natural button widths; the default stretches each row's last item.
    auto* toolbar = new wxWrapSizer(wxHORIZONTAL,wxREMOVE_LEADING_SPACES);
    auto separator=[&]{toolbar->Add(new wxStaticText(panel,wxID_ANY,"|"),0,wxALIGN_CENTER_VERTICAL|wxRIGHT,8);};
    open_ = new wxButton(panel, wxID_OPEN, "Open G-code...");
    calculate_ = new wxButton(panel, calculate_id, "Calculate");
    cancel_ = new wxButton(panel, wxID_CANCEL, "Cancel");
    export_ = new wxButton(panel, wxID_SAVE, "Export...");
    for (auto* button : {open_, calculate_, cancel_, export_})
        toolbar->Add(button, 0, wxRIGHT, 8);
    separator();
    auto* remove_button=new wxButton(panel,remove_file_id,"Remove selected file");
    remove_button->SetToolTip("Remove the selected entry from this job. Does not delete the file on disk.");
    toolbar->Add(remove_button,0,wxRIGHT,8);
    toolbar->Add(new wxButton(panel,clear_job_id,"Clear job / start fresh..."),0,wxRIGHT,8);
    separator();
    toolbar->Add(new wxButton(panel, load_profile_id, "Load profile..."), 0, wxRIGHT, 8);
    toolbar->Add(new wxButton(panel, save_profile_id, "Save profile..."), 0, wxRIGHT, 8);
    auto* reset_button=new wxButton(panel,reset_calibration_id,"Reset profile / calibration...");
    reset_button->SetToolTip("Restore defaults for current settings. Other files, saved profiles and startup preferences are unchanged.");
    toolbar->Add(reset_button,0,wxRIGHT,8);
    toolbar->Add(new wxButton(panel, example_id, "Load example calibration"), 0, wxRIGHT, 8);
    separator();
    auto* help_group=new wxBoxSizer(wxHORIZONTAL);
    help_group->Add(new wxButton(panel, wxID_PREFERENCES, "Settings..."), 0, wxRIGHT, 8);
    help_group->Add(new wxButton(panel, wxID_ABOUT, "About..."), 0, wxRIGHT, 8);
    help_group->Add(new wxButton(panel, explainer_id, "FAQ / Explainer..."), 0, wxRIGHT, 8);
    toolbar->Add(help_group,0);
    outer->Add(toolbar, 0, wxEXPAND | wxALL, 12);
    path_label_ = new wxStaticText(panel, wxID_ANY, "Open a file to begin.",
                                  wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_MIDDLE);
    path_label_->SetMinSize(wxSize(0, -1));
    outer->Add(path_label_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
    auto* file_row=new wxBoxSizer(wxHORIZONTAL);
    file_row->Add(new wxStaticText(panel,wxID_ANY,"Files / status"),0,wxALIGN_CENTER_VERTICAL|wxRIGHT,8);
    file_choice_=new wxChoice(panel,wxID_ANY);
    file_row->Add(file_choice_,1,wxEXPAND|wxRIGHT,8);
    file_row->Add(new wxButton(panel,edit_input_id,"Edit input..."),0,wxRIGHT,8);
    file_row->Add(new wxButton(panel,save_job_id,"Save job..."),0);
    outer->Add(file_row,0,wxEXPAND|wxLEFT|wxRIGHT|wxBOTTOM,12);
    file_choice_->Bind(wxEVT_CHOICE,[this](wxCommandEvent& e){select_file(e.GetSelection());});

    auto* splitter = new wxSplitterWindow(panel, wxID_ANY, wxDefaultPosition,
                                          wxDefaultSize, wxSP_LIVE_UPDATE);
    auto* settings_panel = new wxScrolledWindow(splitter);
    settings_panel_=settings_panel;
    settings_panel->SetScrollRate(0, FromDIP(12));
    auto* left = new wxBoxSizer(wxVERTICAL);
    profile_label_ = new wxStaticText(settings_panel, wxID_ANY, "Calibration: current settings", wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END);
    profile_label_->SetMinSize(wxSize(0, -1));
    left->Add(profile_label_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);

    surface_=new wxChoice(settings_panel,wxID_ANY);
    surface_->Append("Plane calibration");surface_->Append("Linear grid calibration");surface_->Append("Smooth grid calibration");
    left->Add(surface_,0,wxEXPAND|wxALL,8);
    auto* edit_grid=new wxButton(settings_panel,wxID_ANY,"Edit calibration grid...");
    left->Add(edit_grid,0,wxEXPAND|wxLEFT|wxRIGHT|wxBOTTOM,8);
    left->Add(new wxButton(settings_panel,calibration_sample_id,"Export calibration routine..."),0,wxEXPAND|wxLEFT|wxRIGHT|wxBOTTOM,8);
    auto* options=new wxButton(settings_panel,wxID_ANY,"Surface / travel options...");
    left->Add(options,0,wxEXPAND|wxLEFT|wxRIGHT|wxBOTTOM,8);
    options->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){try{SurfaceDialog dialog(this,read_settings());if(dialog.ShowModal()==wxID_OK){advanced_=dialog.settings();invalidate();}}catch(const std::exception&e){wxMessageBox(text(e.what()),"Surface options",wxOK|wxICON_ERROR,this);}});
    auto* compatibility=new wxButton(settings_panel,wxID_ANY,"G-code compatibility...");
    left->Add(compatibility,0,wxEXPAND|wxLEFT|wxRIGHT|wxBOTTOM,8);
    compatibility->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){try{CompatibilityDialog dialog(this,read_settings());if(dialog.ShowModal()==wxID_OK){advanced_=dialog.settings();invalidate();}}catch(const std::exception&e){wxMessageBox(text(e.what()),"G-code options",wxOK|wxICON_ERROR,this);}});
    auto* feeds=new wxButton(settings_panel,wxID_ANY,"Feed controls...");
    left->Add(feeds,0,wxEXPAND|wxLEFT|wxRIGHT|wxBOTTOM,8);
    feeds->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){try{FeedDialog dialog(this,read_settings());if(dialog.ShowModal()==wxID_OK){advanced_=dialog.settings();invalidate();}}catch(const std::exception&e){wxMessageBox(text(e.what()),"Feed controls",wxOK|wxICON_ERROR,this);}});
    surface_->Bind(wxEVT_CHOICE,[this](wxCommandEvent&){invalidate();});
    edit_grid->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){
        try {
            GridDialog dialog(this,read_settings());
            if(dialog.ShowModal()==wxID_OK){grid_=dialog.grid();
                fields_[x_min]->ChangeValue(text(lean::profiles::decimal(grid_.xmin)));
                fields_[x_max]->ChangeValue(text(lean::profiles::decimal(grid_.xmax)));
                fields_[y_min]->ChangeValue(text(lean::profiles::decimal(grid_.ymin)));
                fields_[y_max]->ChangeValue(text(lean::profiles::decimal(grid_.ymax)));
                subdivide_=dialog.subdivide();segment_length_=dialog.segment_length();z_error_=dialog.z_error();invalidate();}
        }catch(const std::exception&e){wxMessageBox(text(e.what()),"Calibration grid",wxOK|wxICON_ERROR,this);}
    });
    auto* plane = new wxStaticBoxSizer(wxVERTICAL, settings_panel, "Shared coordinate bounds / plane offsets (mm)");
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
                                 "Plane offset at minimum", "Plane offset at maximum"};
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
    skip_lifts_ = new wxCheckBox(settings_panel, wxID_ANY, "Skip redundant pen lifts");
    skip_lifts_->SetToolTip("Join consecutive strokes at the exact same XY with no intervening movement or operation. Preserve depth changes and feeds.");
    left->Add(skip_lifts_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
    auto* scope = new wxStaticText(settings_panel, wxID_ANY,
        "Use G-code compatibility for relative moves, XY arcs and the Z/servo pen picker. "
        "Keep lift/lower commands separate and use the file's work frame. Travel protection is in Surface / travel options.");
    scope->Wrap(FromDIP(365));
    left->Add(scope, 0, wxEXPAND | wxALL, 8);
    settings_panel->SetSizer(left);
    settings_panel->FitInside();

    auto* results_splitter = new wxSplitterWindow(splitter,wxID_ANY,wxDefaultPosition,wxDefaultSize,wxSP_LIVE_UPDATE);
    auto* messages_panel = new wxPanel(results_splitter);
    auto* messages_layout = new wxBoxSizer(wxVERTICAL);
    messages_layout->Add(new MessageResizeGrip(messages_panel,results_splitter),0,wxEXPAND);
    messages_layout->Add(new wxStaticText(messages_panel,wxID_ANY,"Messages - click a source line to inspect"),0,wxALL,8);
    messages_=new MessageView(messages_panel);
    messages_layout->Add(messages_,1,wxEXPAND|wxLEFT|wxRIGHT|wxBOTTOM,8);
    messages_panel->SetSizer(messages_layout);
    messages_->on_line=[this](std::size_t line){inspect_line(line);};
    auto* right = new wxPanel(results_splitter);
    auto* right_layout = new wxBoxSizer(wxVERTICAL);
    summary_ = new wxStaticText(right, wxID_ANY, "No calculation yet.");
    right_layout->Add(summary_, 0, wxEXPAND | wxALL, 8);
    notebook_ = new wxNotebook(right, wxID_ANY);
    changes_ = new ChangeList(notebook_);
    input_panel_=new wxPanel(notebook_);
    auto* input_layout=new wxBoxSizer(wxVERTICAL);
    auto* input_actions=new wxBoxSizer(wxHORIZONTAL);
    inline_edit_=new wxButton(input_panel_,wxID_ANY,"Edit here");
    inline_save_=new wxButton(input_panel_,wxID_ANY,"Save back");
    inline_cancel_=new wxButton(input_panel_,wxID_ANY,"Cancel edit");
    for(auto* button:{inline_edit_,inline_save_,inline_cancel_})input_actions->Add(button,0,wxRIGHT,6);
    input_layout->Add(input_actions,0,wxALL,6);
    input_preview_ = new CodeView(input_panel_, "Input code");
    inline_editor_=new wxStyledTextCtrl(input_panel_,wxID_ANY);
    inline_editor_->SetName("Editable input G-code");
    inline_editor_->SetCodePage(wxSTC_CP_UTF8);
    inline_editor_->StyleSetFont(wxSTC_STYLE_DEFAULT,wxFontInfo(9).Family(wxFONTFAMILY_TELETYPE).FaceName("Consolas"));
    inline_editor_->StyleClearAll();
    inline_editor_->SetMarginType(0,wxSTC_MARGIN_NUMBER);inline_editor_->SetMarginWidth(0,65);
    inline_editor_->SetWrapMode(wxSTC_WRAP_NONE);
    inline_editor_->SetToolTip("Full input, including lines beyond the preview. Save back keeps a backup; Cancel edit leaves the file unchanged.");
    input_layout->Add(input_preview_,1,wxEXPAND);
    input_layout->Add(inline_editor_,1,wxEXPAND);inline_editor_->Hide();
    input_panel_->SetSizer(input_layout);
    inline_edit_->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){begin_inline_edit();});
    inline_save_->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){save_inline_edit();});
    inline_cancel_->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){end_inline_edit(true);});
    output_preview_ = new CodeView(notebook_, "Output code");
    notebook_->AddPage(changes_, "Changes");
    notebook_->AddPage(input_panel_, "Input");
    notebook_->AddPage(output_preview_, "Output");
    auto* compare = new wxPanel(notebook_);
    auto* compare_layout = new wxBoxSizer(wxVERTICAL);
    sync_scroll_ = new wxCheckBox(compare, wxID_ANY, "Sync scrolling");
    sync_scroll_->SetValue(preferences_.sync_scrolling);
    sync_scroll_->SetToolTip("Link all three panes by file line and horizontal position. Diff skips unchanged lines.");
    compare_layout->Add(sync_scroll_, 0, wxALL, 6);
    auto* comparison_layout = new wxBoxSizer(wxHORIZONTAL);
    const auto add_code_pane = [&](const char* title, bool diff) {
        auto* pane = new wxPanel(compare);
        auto* layout = new wxBoxSizer(wxVERTICAL);
        layout->Add(new wxStaticText(pane, wxID_ANY, title), 0, wxALL, 6);
        auto* code = new CodeView(pane, title, diff);
        layout->Add(code, 1, wxEXPAND);
        pane->SetSizer(layout);
        pane->SetMinSize(wxSize(0, 0));
        comparison_layout->Add(pane, 1, wxEXPAND | wxLEFT | wxRIGHT, 3);
        return code;
    };
    compare_input_ = add_code_pane("Input", false);
    compare_output_ = add_code_pane("Output", false);
    diff_preview_ = add_code_pane("Diff", true);
    compare_layout->Add(comparison_layout, 1, wxEXPAND);
    compare->SetSizer(compare_layout);
    for (auto* view : {compare_input_, compare_output_, diff_preview_})
        view->on_scroll = [this, view](bool vertical, bool horizontal) {
            sync_code_scroll(view, vertical, horizontal);
        };
    sync_scroll_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
        sync_code_scroll(compare_input_, true, true);
    });
    notebook_->AddPage(compare, "Diff");
    drawing_=new DrawingView(notebook_);
    notebook_->AddPage(drawing_, "Drawing preview");
    right_layout->Add(notebook_, 1, wxEXPAND | wxALL, 8);
    right->SetSizer(right_layout);
    right->Bind(wxEVT_SIZE,[this](wxSizeEvent& event){layout_summary();event.Skip();});
    splitter->SetMinimumPaneSize(FromDIP(300));
    results_splitter->SetMinimumPaneSize(FromDIP(100));
    results_splitter->SetSashGravity(1.0);
    results_splitter->SplitHorizontally(right,messages_panel,-FromDIP(180));
    splitter->SplitVertically(settings_panel,results_splitter,FromDIP(420));
    outer->Add(splitter, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
    panel->SetSizer(outer);

    set_settings(lean::Settings{});
    if (!preferences_.default_profile.empty()) {
        try {
            const auto profile = lean::profiles::parse(lean::profiles::read(path_from_wx(text(preferences_.default_profile))));
            set_settings(profile.settings);
            profile_label_->SetLabel("Default: " + text(profile.name));
        } catch (const std::exception& error) {
            startup_message += std::string("\nCould not load default calibration; using neutral settings. ") + error.what();
        }
    }
    if (!startup_message.empty()) messages_->ChangeValue(text(startup_message));
    for (auto* field : fields_)
        field->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { invalidate(); });
    for (auto* check : {up_enabled_, down_enabled_, minimum_enabled_, maximum_enabled_, assumptions_, skip_lifts_})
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
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { export_file(true); }, export_csv_id);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { create_calibration_sample(); }, calibration_sample_id);
    Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { create_calibration_sample(); }, calibration_sample_id);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { edit_input(); }, edit_input_id);
    Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { edit_input(); }, edit_input_id);
    Bind(wxEVT_MENU,[this](wxCommandEvent&){saved_job(false);},open_job_id);
    Bind(wxEVT_MENU,[this](wxCommandEvent&){saved_job(true);},save_job_id);
    Bind(wxEVT_BUTTON,[this](wxCommandEvent&){saved_job(true);},save_job_id);
    Bind(wxEVT_MENU,[this](wxCommandEvent&){remove_file();},remove_file_id);
    Bind(wxEVT_BUTTON,[this](wxCommandEvent&){remove_file();},remove_file_id);
    Bind(wxEVT_BUTTON,[this](wxCommandEvent&){clear_job();},clear_job_id);
    Bind(wxEVT_MENU,[this](wxCommandEvent&){clear_job();},clear_job_id);
    Bind(wxEVT_BUTTON,[this](wxCommandEvent&){reset_calibration();},reset_calibration_id);
    Bind(wxEVT_MENU,[this](wxCommandEvent&){reset_calibration();},reset_calibration_id);
    Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { cancel_operation(); }, wxID_CANCEL);
    Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { set_settings(lean::example_settings()); }, example_id);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { set_settings(lean::example_settings()); }, example_id);
    Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { load_profile(); }, load_profile_id);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { load_profile(); }, load_profile_id);
    Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { save_profile(); }, save_profile_id);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { save_profile(); }, save_profile_id);
    Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { edit_preferences(); }, wxID_PREFERENCES);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { edit_preferences(); }, wxID_PREFERENCES);
    Bind(wxEVT_BUTTON,[this](wxCommandEvent&){show_information(this,false);},wxID_ABOUT);
    Bind(wxEVT_MENU,[this](wxCommandEvent&){show_information(this,false);},wxID_ABOUT);
    Bind(wxEVT_BUTTON,[this](wxCommandEvent&){show_information(this,true);},explainer_id);
    Bind(wxEVT_MENU,[this](wxCommandEvent&){show_information(this,true);},explainer_id);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { Close(); }, wxID_EXIT);
    Bind(EVT_CORRECTION_DONE, &MainFrame::receive, this);
    changes_->Bind(wxEVT_LIST_ITEM_ACTIVATED,[this](wxListEvent&event){
        if(!completed_||event.GetIndex()<0)return;
        const auto index=static_cast<std::size_t>(event.GetIndex());
        inspect_line(changes_->source_line(index),changes_->output_line(index));
    });
    changes_->Bind(wxEVT_LIST_ITEM_SELECTED,[this](wxListEvent&event){
        if(event.GetIndex()<0)return;
        const auto index=static_cast<std::size_t>(event.GetIndex());
        const auto message=changes_->message(index);
        if(!message.empty()){messages_->show_source_line(changes_->source_line(index));SetStatusText(text(message));}
    });
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& event) {
        if(!busy_ && event.CanVeto()){
            bool draft=inline_active_ || input_draft_.has_value();for(const auto& item:files_)draft=draft||item.draft.has_value();
            if(draft && wxMessageBox("Close and discard retained input editor drafts?","Unsaved input draft",wxYES_NO|wxNO_DEFAULT,this)!=wxYES){event.Veto();return;}
        }
        if (busy_ && event.CanVeto()) {
            closing_ = true;
            pending_files_.clear();
            worker_.request_stop();
            SetStatusText("Stopping current operation before closing...");
            Disable();
            event.Veto();
            return;
        }
        worker_.request_stop();
        if (worker_.joinable()) worker_.join();
        event.Skip();
    });
    apply_window_size();
    CallAfter([this,results_splitter]{
        results_splitter->SetSashPosition(std::max(FromDIP(100),results_splitter->GetClientSize().y-FromDIP(180)));
    });
}

void MainFrame::apply_window_size()
{
    if (IsMaximized()) Maximize(false);
    // Size the entire window in pixels, including its title bar and borders.
    // Use the pointer's display and reserve taskbar space via its work area.
    const int display_index = wxDisplay::GetFromPoint(wxGetMousePosition());
    const wxDisplay display(display_index == wxNOT_FOUND ? 0U : static_cast<unsigned>(display_index));
    const auto area = display.GetClientArea();
    wxSize initial(preferences_.window_width, preferences_.window_height);
    if (area.width < initial.x || area.height < initial.y)
        initial = wxSize(std::max(1, area.width * 85 / 100),
                         std::max(1, area.height * 85 / 100));
    // The old minimum must not force the window beyond a smaller display.
    SetMinSize(wxSize(std::min(980, initial.x), std::min(600, initial.y)));
    SetSize(area.x + (area.width - initial.x) / 2,
            area.y + (area.height - initial.y) / 2, initial.x, initial.y);
}

MainFrame::~MainFrame()
{
    // Join while the frame still exists: the worker may queue its completion
    // event here, but it never accesses controls or outlives their owner.
    worker_.request_stop();
    if (worker_.joinable()) worker_.join();
}

void MainFrame::sync_code_scroll(CodeView* source, bool vertical, bool horizontal)
{
    if (!sync_scroll_->GetValue()) return;
    const auto line = source->first_file_line();
    const auto offset = source->horizontal_offset();
    for (auto* view : {compare_input_, compare_output_, diff_preview_})
        if (view != source) view->sync_scroll(line, offset, vertical, horizontal);
}

void MainFrame::update_buttons()
{
    const bool available=!busy_ && !inline_active_;
    file_choice_->Enable(available);
    settings_panel_->Enable(available);
    for(int id:{load_profile_id,save_profile_id,example_id,static_cast<int>(wxID_PREFERENCES)}){
        GetMenuBar()->Enable(id,available);if(auto* button=FindWindow(id))button->Enable(available);
    }
    if(auto* button=FindWindow(edit_input_id))button->Enable(source_ && available);
    if(auto* button=FindWindow(save_job_id))button->Enable(!files_.empty() && available);
    for(int id:{remove_file_id,clear_job_id,reset_calibration_id}) {
        const bool enabled=available && (id!=remove_file_id || active_file_>=0);
        GetMenuBar()->Enable(id,enabled);if(auto* button=FindWindow(id))button->Enable(enabled);
    }
    GetMenuBar()->Enable(open_job_id,available);
    GetMenuBar()->Enable(calibration_sample_id,available && files_.size()<lean::sessions::max_files);
    if(auto* button=FindWindow(calibration_sample_id))button->Enable(available && files_.size()<lean::sessions::max_files);
    GetMenuBar()->Enable(save_job_id,available && !files_.empty());
    open_->Enable(available);
    calculate_->Enable(source_ && available);
    cancel_->Enable(busy_);
    const bool ready = completed_ && completed_->result.success &&
                       completed_->revision == revision_ && available;
    export_->Enable(ready);
    GetMenuBar()->Enable(wxID_OPEN, available);
    GetMenuBar()->Enable(wxID_SAVE, ready);
    GetMenuBar()->Enable(export_csv_id, ready);
    GetMenuBar()->Enable(edit_input_id,source_ && available);
    GetMenuBar()->Enable(calculate_id, source_ && available);
    inline_edit_->Enable(source_ && available);
    inline_save_->Enable(inline_active_ && !busy_);
    inline_cancel_->Enable(inline_active_ && !busy_);
    inline_editor_->Enable(!busy_);
    fields_[override_up]->Enable(up_enabled_->GetValue());
    fields_[override_down]->Enable(down_enabled_->GetValue());
    fields_[min_z]->Enable(minimum_enabled_->GetValue());
    fields_[max_z]->Enable(maximum_enabled_->GetValue());
}

void MainFrame::set_summary(const wxString& label)
{
    summary_text_=label;
    layout_summary();
}

void MainFrame::layout_summary()
{
    if(!summary_ || laying_out_summary_)return;
    laying_out_summary_=true;
    auto* parent=summary_->GetParent();
    // Rewrap from the original text, not the previously wrapped label. The
    // notebook shares this sizer: relayout its actual parent after height changes.
    summary_->SetMinSize(wxSize(0,-1));
    summary_->SetLabel(summary_text_);
    summary_->Wrap(std::max(1,parent->GetClientSize().x-16));
    summary_->InvalidateBestSize();
    summary_->SetMinSize(wxSize(0,summary_->GetBestSize().y));
    parent->Layout();
    parent->Refresh();
    laying_out_summary_=false;
}

void MainFrame::invalidate()
{
    profile_label_->SetLabel("Calibration: current settings (save to keep)");
    ++revision_;
    if (busy_ && operation_ == lean::job::Kind::calculate) worker_.request_stop();
    completed_.reset();
    changes_->set_result({});
    drawing_->show(input_drawing_);
    output_preview_->clear();
    compare_output_->clear();
    diff_preview_->clear();
    messages_->Clear();
    set_summary(source_ ? "Settings/input changed. Calculate to prepare a new output." : "No calculation yet.");
    if(active_file_>=0){files_[active_file_].entry.status="Needs calculation";refresh_files();}
    SetStatusText(source_ ? "Ready to calculate." : "Open a G-code file.");
    update_buttons();
}

void MainFrame::set_settings(const lean::Settings& loaded)
{
    auto s = loaded;
    // Older profiles may contain independent areas. Keep the active mode's area.
    if (s.surface != lean::Surface::plane) {
        s.x.minimum = s.grid.xmin; s.x.maximum = s.grid.xmax;
        s.y.minimum = s.grid.ymin; s.y.maximum = s.grid.ymax;
    }

    advanced_=s;
    surface_->SetSelection(static_cast<int>(s.surface));
    grid_=s.grid;subdivide_=s.subdivide;segment_length_=s.segment_length;z_error_=s.z_error;
    const double values[] = {s.x.minimum, s.x.maximum, s.x.offset_min, s.x.offset_max,
        s.y.minimum, s.y.maximum, s.y.offset_min, s.y.offset_max, s.source_up, s.drawing_z_max,
        s.override_up.value_or(2), s.override_down.value_or(-11.5),
        s.minimum_z.value_or(-15), s.maximum_z.value_or(5)};
    for (std::size_t i = 0; i < field_count; ++i) fields_[i]->ChangeValue(text(lean::profiles::decimal(values[i])));
    up_enabled_->SetValue(s.override_up.has_value());
    down_enabled_->SetValue(s.override_down.has_value());
    minimum_enabled_->SetValue(s.minimum_z.has_value());
    maximum_enabled_->SetValue(s.maximum_z.has_value());
    assumptions_->SetValue(s.assume_mm_absolute);
    skip_lifts_->SetValue(s.skip_redundant_lifts);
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
                                               result, std::chars_format::general);
        if (converted.ec != std::errc{} || converted.ptr != string.data() + string.size() ||
            !std::isfinite(result)) {
            fields_[field]->SetFocus();
            throw std::runtime_error(fields_[field]->GetName().ToStdString(wxConvUTF8) +
                                     " needs a valid decimal number, using a dot.");
        }
        return result;
    };
    lean::Settings s=advanced_;
    s.surface=static_cast<lean::Surface>(surface_->GetSelection());
    s.grid=grid_;s.subdivide=subdivide_;s.segment_length=segment_length_;s.z_error=z_error_;
    s.x = {numeric(x_min), numeric(x_max), numeric(x_low), numeric(x_high)};
    s.y = {numeric(y_min), numeric(y_max), numeric(y_low), numeric(y_high)};
    if (s.grid.xmin != s.x.minimum || s.grid.xmax != s.x.maximum ||
        s.grid.ymin != s.y.minimum || s.grid.ymax != s.y.maximum)
        s.grid = lean::resize_grid(s.grid, s.grid.rows, s.grid.columns,
                                  s.x.minimum, s.x.maximum, s.y.minimum, s.y.maximum);
    s.source_up = numeric(source_up);
    s.drawing_z_max = numeric(drawing_max);
    if (up_enabled_->GetValue()) s.override_up = numeric(override_up);
    else s.override_up.reset();
    if (down_enabled_->GetValue()) s.override_down = numeric(override_down);
    else s.override_down.reset();
    if (minimum_enabled_->GetValue()) s.minimum_z = numeric(min_z);
    else s.minimum_z.reset();
    if (maximum_enabled_->GetValue()) s.maximum_z = numeric(max_z);
    else s.maximum_z.reset();
    s.frequency = frequency_->GetSelection() == 0 ? lean::Frequency::continuous : lean::Frequency::pen_down;
    s.assume_mm_absolute = assumptions_->GetValue();
    s.skip_redundant_lifts = skip_lifts_->GetValue();
    return s;
}

void MainFrame::start_operation(lean::job::Request request)
{
    if (busy_) return;
    auto completion = std::make_shared<lean::job::Completion>();
    auto event = std::make_unique<wxThreadEvent>(EVT_CORRECTION_DONE);
    event->SetPayload(completion);
    operation_ = request.kind;
    busy_ = true;
    const char* label = operation_ == lean::job::Kind::open ? "Opening input..." :
        operation_ == lean::job::Kind::calculate ? "Calculating and preparing reports..." :
        "Validating and exporting... Cancel is available until publication begins.";
    SetStatusText(label);
    update_buttons();
    try {
        worker_ = std::jthread([this, request = std::move(request), completion,
                               event = std::move(event)](std::stop_token stop) mutable {
            *completion = lean::job::execute(std::move(request), stop);
            wxQueueEvent(this, event.release());
        });
    } catch (...) {
        busy_ = false;
        update_buttons();
        throw;
    }
}

void MainFrame::cancel_operation()
{
    if (!busy_) return;
    pending_files_.clear();
    worker_.request_stop();
    // Keep a previously loaded input/result when cancelling open or export.
    if (operation_ == lean::job::Kind::calculate) ++revision_;
    SetStatusText("Cancellation requested; waiting for the operation to finish safely...");
    cancel_->Disable();
}

void MainFrame::open_file()
{
    if (busy_) return;
    wxFileDialog dialog(this, "Open original G-code", "", "",
        "G-code files (*.gcode;*.nc;*.tap)|*.gcode;*.nc;*.tap|All files (*.*)|*.*",
        wxFD_OPEN | wxFD_FILE_MUST_EXIST | wxFD_MULTIPLE);
    if (dialog.ShowModal() != wxID_OK) return;
    try {
        remember_file();
        pending_settings_=read_settings();
        wxArrayString paths;dialog.GetPaths(paths);
        if(files_.size()+paths.size()>lean::sessions::max_files)throw std::runtime_error("A job supports up to 16 files. Remove unused files first.");
        for(const auto& path:paths)for(const auto& item:files_){
            std::error_code error;
            if(std::filesystem::equivalent(path_from_wx(path),item.entry.path,error))
                throw std::runtime_error("This input is already in the job. Select it in the file list, or remove it before reopening the disk version.");
        }
        for(const auto& path:paths)pending_files_.push_back(path_from_wx(path));
        next_file();
    } catch (const std::exception& error) {
        wxMessageBox(text(error.what()), "Open failed", wxOK | wxICON_ERROR, this);
    }
}

void MainFrame::load_profile()
{
    wxFileDialog dialog(this, "Load calibration profile", "", "", "Calibration profiles (*.json)|*.json", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (dialog.ShowModal() != wxID_OK) return;
    try {
        const auto profile = lean::profiles::parse(lean::profiles::read(path_from_wx(dialog.GetPath())));
        set_settings(profile.settings); // Apply only after complete validation.
        profile_label_->SetLabel("Loaded: " + text(profile.name));
        SetStatusText("Calibration loaded. Calculate again before exporting.");
    } catch (const std::exception& error) { wxMessageBox(text(error.what()), "Profile not loaded", wxOK | wxICON_ERROR, this); }
}

void MainFrame::save_profile()
{
    try {
        const auto settings = read_settings(); lean::validate_settings(settings);
        wxFileDialog dialog(this, "Save calibration profile", "", "calibration.gc-profile.json", "Calibration profiles (*.json)|*.json", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
        if (dialog.ShowModal() != wxID_OK) return;
        const auto path = path_from_wx(dialog.GetPath());
        if (path.extension() != ".json") throw std::runtime_error("Choose a .json filename for the calibration profile.");
        if (!input_path_.empty() && std::filesystem::weakly_canonical(path) == std::filesystem::weakly_canonical(input_path_))
            throw std::runtime_error("The profile cannot overwrite the input G-code.");
        const auto name = lean::files::utf8_path(path.stem());
        lean::profiles::save(path, lean::profiles::serialize(lean::profiles::Profile{name, settings}), true);
        profile_label_->SetLabel("Saved: " + text(name));
        SetStatusText("Calibration saved. Select it in Settings to make it the startup default.");
    } catch (const std::exception& error) { wxMessageBox(text(error.what()), "Profile not saved", wxOK | wxICON_ERROR, this); }
}

void MainFrame::edit_preferences()
{
    SettingsDialog dialog(this, preferences_);
    while (dialog.ShowModal() == wxID_OK) {
        try {
            auto candidate = dialog.preferences();
            if (!candidate.default_profile.empty()) {
                const auto path = std::filesystem::absolute(path_from_wx(text(candidate.default_profile)));
                lean::profiles::parse(lean::profiles::read(path));
                candidate.default_profile = lean::files::utf8_path(path);
            }
            const auto json = lean::profiles::serialize(candidate);
            std::filesystem::create_directories(preferences_path_.parent_path());
            lean::profiles::save(preferences_path_, json, true);
            preferences_ = std::move(candidate);
            sync_scroll_->SetValue(preferences_.sync_scrolling);
            sync_code_scroll(compare_input_, true, true);
            apply_window_size();
            SetStatusText("Settings saved. The default calibration will load on the next launch.");
            return;
        } catch (const std::exception& error) { wxMessageBox(text(error.what()), "Settings not saved", wxOK | wxICON_ERROR, this); }
    }
}

void MainFrame::calculate()
{
    if (!source_ || busy_) return;
    try {
        lean::job::Request request;
        request.kind = lean::job::Kind::calculate;
        request.settings = read_settings();
        lean::validate_settings(request.settings);
        request.revision = revision_;
        request.source = source_;
        completed_.reset();
        drawing_->show(input_drawing_);
        changes_->set_result({});
        output_preview_->clear(); compare_output_->clear(); diff_preview_->clear(); messages_->Clear();
        set_summary("Calculating from the original input...");
        start_operation(std::move(request));
    } catch (const std::exception& error) {
        set_summary("Calculation could not start.");
        wxMessageBox(text(error.what()), "Cannot calculate", wxOK | wxICON_ERROR, this);
    }
}

void MainFrame::receive(wxThreadEvent& event)
{
    if (worker_.joinable()) worker_.join();
    busy_ = false;
    const auto done = event.GetPayload<std::shared_ptr<lean::job::Completion>>();
    update_buttons();
    if (closing_) {
        closing_=false;Enable();
        // Apply a completed save before a possible draft-related close veto.
        CallAfter([this]{Close();});
    }
    if (!done->error.empty()) {
        if(done->request.kind==lean::job::Kind::open){
            files_.push_back({{done->request.input_path,done->request.settings,{},"Cannot open: "+done->error},{},{},{},0});
            refresh_files();next_file();return;
        }
        SetStatusText("Operation failed; see the error details.");
        if (done->request.kind == lean::job::Kind::calculate) set_summary("Calculation failed.");
        wxMessageBox(text(done->error), "Operation failed", wxOK | wxICON_ERROR, this);
        return;
    }
    if (done->cancelled) {
        pending_files_.clear();
        if (done->request.kind == lean::job::Kind::calculate) set_summary("Calculation cancelled. Calculate again when ready.");
        SetStatusText("Operation cancelled. No new files published.");
        return;
    }
    if(done->request.kind==lean::job::Kind::save_job){SetStatusText("Saved job: "+text(lean::files::utf8_path(done->request.destination)));return;}
    if(done->request.kind==lean::job::Kind::open_job){
        files_.clear();active_file_=-1;
        for(std::size_t i=0;i<done->entries.size();++i)files_.push_back({std::move(done->entries[i]),{},std::move(done->entry_drawings[i]),{},0});
        select_file(0);return;
    }
    if (done->request.kind == lean::job::Kind::export_gcode || done->request.kind == lean::job::Kind::export_csv) {
        const auto path = text(lean::files::utf8_path(done->request.destination));
        wxString saved = "Saved:\n" + path;
        if (done->request.kind == lean::job::Kind::export_gcode) saved += "\n\nReport:\n" + path + ".report.json";
        wxMessageBox(saved, "Export complete", wxOK | wxICON_INFORMATION, this);
        SetStatusText("Export complete (" + text(lean::number(done->elapsed_ms, 0)) + " ms). Original input preserved.");
        return;
    }
    if (done->request.kind == lean::job::Kind::open || done->request.kind == lean::job::Kind::create_sample || done->request.kind == lean::job::Kind::save_input) {
        if(done->request.kind==lean::job::Kind::open || done->request.kind==lean::job::Kind::create_sample){
            std::size_t total=done->loaded->byte_count;
            for(const auto& item:files_)if(item.entry.source)total+=item.entry.source->byte_count;
            if(total>lean::sessions::max_bytes){pending_files_.clear();wxMessageBox("Job sources exceed 64 MiB. Remove unused files first.","Job limit",wxOK|wxICON_ERROR,this);return;}
            files_.push_back({{done->request.input_path,done->request.settings,done->loaded,"Needs calculation"},{},{},{},0});
            active_file_=static_cast<int>(files_.size())-1;
            set_settings(done->request.settings);
        }
        if(done->request.kind==lean::job::Kind::save_input && inline_active_)end_inline_edit(false);
        input_draft_.reset();
        input_path_ = done->request.input_path;
        source_ = done->loaded;
        input_drawing_=std::move(done->drawing);
        invalidate();
        const auto path = text(lean::files::utf8_path(input_path_));
        path_label_->SetLabel(path + " | " + text(source_->encoding));
        path_label_->SetToolTip(path);
        input_preview_->set_document(done->input);
        compare_input_->set_document(std::move(done->input));
        notebook_->SetSelection(1);
        SetStatusText("Input loaded (" + text(lean::number(done->elapsed_ms, 0)) + " ms). Check calibration, then Calculate.");
        if(done->request.kind==lean::job::Kind::save_input)SetStatusText("Input saved. Original retained in .before-edit.N.bak. Recalculate to update output.");
        if(done->request.kind==lean::job::Kind::create_sample)SetStatusText("Sample source saved and loaded. Review Drawing preview, then Calculate and Export for corrected coverage.");
        remember_file();refresh_files();
        Layout();
        next_file();
        return;
    }
    if (done->request.revision != revision_) {
        set_summary("Calculation discarded after settings changed or cancellation. Calculate again when ready.");
        return;
    }
    if (done->needs_area_choice) {
        wxArrayString choices; choices.Add("Correct inside only"); choices.Add("Extend boundary values"); choices.Add("Extend boundary slopes");
        wxSingleChoiceDialog choice(this, "This job leaves the calibrated area. Choose one policy for the job.\nInside-only correction may add Z-only boundary transitions.", "Outside calibrated area", choices);
        choice.SetSelection(0);
        if (choice.ShowModal() == wxID_OK) {
            advanced_.outside = static_cast<lean::Outside>(choice.GetSelection() + 1);
            calculate();
        } else {
            set_summary("Calculation cancelled before selecting an outside-area policy.");
            SetStatusText("Ready to calculate.");
        }
        return;
    }
    completed_=done->calculated;
    display_result();
    remember_file();refresh_files();
}

void MainFrame::display_result()
{
    const auto displayed = std::chrono::steady_clock::now();

    drawing_->show(completed_->before,completed_->after);

    const auto& r = completed_->result;
    std::string diagnostics;
    if (!r.source_z_levels.empty()) {
        diagnostics += "Job | NOTE | Observed source Z values (up to 100 distinct): ";
        for (double z : r.source_z_levels) diagnostics += lean::number(z) + " ";
        diagnostics += "\n";
    }
    if (r.x_min && r.y_min)
        diagnostics += "Job | NOTE | Source XY bounds (all moves): X " + lean::number(*r.x_min) +
            " to " + lean::number(*r.x_max) + "; Y " + lean::number(*r.y_min) +
            " to " + lean::number(*r.y_max) + " mm.\n";
    diagnostics += "Job | NOTE | Calculation/preflight: " + lean::number(completed_->calculation_ms, 0) +
        " ms; report preparation: " + lean::number(completed_->preparation_ms, 0) + " ms.\n";
    messages_->set_result(completed_->diagnostics,diagnostics);
    changes_->set_result(std::shared_ptr<const lean::Result>(completed_, &completed_->result),
        std::shared_ptr<const lean::preview::Diagnostics>(completed_, &completed_->diagnostics));
    if (r.success) {
        auto output = completed_->output;
        output_preview_->set_document(output);
        compare_output_->set_document(std::move(output));
        diff_preview_->set_document(completed_->diff);
        sync_code_scroll(compare_input_, true, true);
        const std::string summary =
            std::to_string(r.replaced) + " Z words written | " + std::to_string(r.inserted) +
            " Z words added | " + std::to_string(r.clamped) + " clamped | " +
            std::to_string(r.skipped_lifts.size()) + " pen lifts skipped | " + std::to_string(r.generated_moves) + " generated moves | " + std::to_string(r.feed_changes.size()) + " feed edits\n" +
            std::to_string(r.omitted) + " omitted moves | " + std::to_string(completed_->counts.warnings) + " warnings\nDrawing Z: " +
            (r.drawing_min && r.drawing_max ? lean::number(*r.drawing_min) + " to " + lean::number(*r.drawing_max) + " mm"
                                          : "not applicable (servo-only input)");
        set_summary(text(summary));
        notebook_->SetSelection(0);
        SetStatusText(!completed_->diagnostics.critical.empty() ? "Ready to export. Review warnings in Changes and Messages." :
                                 "Output validated. Ready to export to a new file.");
    } else {
        set_summary(r.cancelled ? "Calculation cancelled." : "Calculation blocked. See Messages for the source line and reason.");
        notebook_->SetSelection(0);
        messages_->GotoPos(0);
        SetStatusText("No exportable output.");
    }
    update_buttons();
    Layout();
    const auto display_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - displayed).count();
    SetStatusText(GetStatusBar()->GetStatusText() + " Display: " + text(lean::number(display_ms, 0)) + " ms.");
}

void MainFrame::create_calibration_sample()
{
    if(busy_ || inline_active_ || files_.size()>=lean::sessions::max_files)return;
    try {
        remember_file();
        const auto settings=read_settings();
        auto folder=input_path_.parent_path();
        if(folder.empty())folder=path_from_wx(wxStandardPaths::Get().GetDocumentsDir());
        CalibrationDialog dialog(this,settings,folder);
        if(dialog.ShowModal()!=wxID_OK)return;
        lean::job::Request request;request.kind=lean::job::Kind::create_sample;
        request.settings=settings;request.sample_options=dialog.options();
        request.destination=dialog.destination();
        start_operation(std::move(request));
    }catch(const std::exception& error){wxMessageBox(text(error.what()),"Cannot create calibration routine",wxOK|wxICON_ERROR,this);}
}
void MainFrame::export_file(bool csv)
{
    if (busy_ || !completed_ || !completed_->result.success || completed_->revision != revision_) return;
    const auto filename = text(lean::files::utf8_path(input_path_.stem())) + (csv ? ".changes.csv" : ".corrected.gcode");
    wxFileDialog dialog(this, csv ? "Export affected lines to a new CSV file" : "Export corrected G-code to a new file",
        text(lean::files::utf8_path(input_path_.parent_path())), filename,
        csv ? "CSV files (*.csv)|*.csv" : "G-code files (*.gcode)|*.gcode|All files (*.*)|*.*", wxFD_SAVE);
    if (dialog.ShowModal() != wxID_OK) return;
    try {
        lean::job::Request request;
        request.kind = csv ? lean::job::Kind::export_csv : lean::job::Kind::export_gcode;
        request.input_path = input_path_;
        request.destination = path_from_wx(dialog.GetPath());
        request.snapshot = completed_;
        start_operation(std::move(request));
    } catch (const std::exception& error) {
        wxMessageBox(text(error.what()), "Export failed", wxOK | wxICON_ERROR, this);
    }
}

void MainFrame::inspect_line(std::size_t source_line,std::size_t output_line)
{
    inspected_line_=source_line;
    if(!completed_)return;
    messages_->show_source_line(source_line);
    if(!source_line){SetStatusText("Job-level message; no source line applies.");return;}
    const auto&r=completed_->result;
    if(!r.success){notebook_->SetSelection(1);if(!input_preview_->show_line(source_line))SetStatusText("Source line is beyond the code preview limit.");return;}
    if(!output_line){
        if(r.output_sources.empty())output_line=source_line;
        else {const auto it=std::lower_bound(r.output_sources.begin(),r.output_sources.end(),source_line);
              if(it!=r.output_sources.end()&&*it==source_line)output_line=static_cast<std::size_t>(it-r.output_sources.begin())+1;}
    }
    if(!output_line){notebook_->SetSelection(1);input_preview_->show_line(source_line);return;}
    notebook_->SetSelection(3);input_preview_->show_line(source_line);output_preview_->show_line(output_line);
    compare_input_->show_line(source_line);const bool visible=compare_output_->show_line(output_line);
    diff_preview_->show_line(output_line);sync_code_scroll(compare_output_,true,false);
    SetStatusText(visible?wxString("Source line "+std::to_string(source_line)+" | Output line "+std::to_string(output_line)):
                  wxString("Line is beyond the code preview limit; see Changes or the exported file."));
}

void MainFrame::edit_input()
{
    if(busy_ || inline_active_ || !source_)return;
    InputEditor dialog(this,input_draft_.value_or(source_->text),inspected_line_);
    const auto action=dialog.ShowModal();
    if(action==wxID_REVERT){input_draft_.reset();if(active_file_>=0)files_[active_file_].draft.reset();return;}
    if(action!=wxID_OK)return;
    input_draft_=dialog.contents();
    try {
        lean::job::Request request;
        request.kind=lean::job::Kind::save_input;request.input_path=input_path_;
        request.source=source_;request.edited=*input_draft_;request.settings=read_settings();
        start_operation(std::move(request));
    }catch(const std::exception& error){wxMessageBox(text(error.what()),"Input not saved; draft retained",wxOK|wxICON_ERROR,this);}
}

void MainFrame::remember_file()
{
    if(active_file_<0 || static_cast<std::size_t>(active_file_)>=files_.size())return;
    auto& item=files_[active_file_];
    item.entry.settings=read_settings();item.entry.path=input_path_;item.entry.source=source_;
    item.result=completed_;item.revision=revision_;item.drawing=input_drawing_;item.draft=input_draft_;
    if(completed_)item.entry.status=completed_->result.success?"Calculated":"Errors - inspect Messages";
    else if(source_ && item.entry.status.find("SOURCE CHANGED")==std::string::npos)item.entry.status="Needs calculation";
}
void MainFrame::refresh_files()
{
    file_choice_->Clear();
    for(const auto& item:files_)file_choice_->Append(text(lean::files::utf8_path(item.entry.path.filename())+" | "+item.entry.status));
    file_choice_->SetSelection(active_file_);
}
void MainFrame::select_file(int index)
{
    if(busy_ || inline_active_ || index<0 || static_cast<std::size_t>(index)>=files_.size())return;
    try{remember_file();}catch(const std::exception& e){file_choice_->SetSelection(active_file_);wxMessageBox(text(e.what()),"Fix settings before switching files",wxOK|wxICON_ERROR,this);return;}
    const auto status=files_[index].entry.status;
    const auto& item=files_[index];
    active_file_=index;
    source_=item.entry.source;input_path_=item.entry.path;
    input_drawing_=item.drawing;input_draft_=item.draft;
    set_settings(item.entry.settings);
    files_[index].entry.status=status;
    revision_=item.revision;completed_=item.result;
    path_label_->SetLabel(text(lean::files::utf8_path(input_path_)));
    path_label_->SetToolTip(path_label_->GetLabel());
    auto input=source_?lean::preview::code(source_->text):lean::preview::Document{};
    input_preview_->set_document(input);compare_input_->set_document(std::move(input));
    drawing_->show(input_drawing_);
    if(completed_)display_result();
    else {set_summary(text(item.entry.status));if(!source_)messages_->ChangeValue(text(item.entry.status));}
    refresh_files();update_buttons();Layout();
}
void MainFrame::next_file()
{
    if(pending_files_.empty()){refresh_files();return;}
    lean::job::Request request;request.kind=lean::job::Kind::open;
    request.settings=pending_settings_;request.input_path=pending_files_.front();pending_files_.pop_front();
    start_operation(std::move(request));
}
void MainFrame::saved_job(bool save)
{
    if(busy_ || inline_active_)return;
    try {
        remember_file();
        if(save && files_.empty())return;
        wxFileDialog dialog(this,save?"Save job to a new file":"Open saved job", "", "", "GC Lean jobs (*.gcjob)|*.gcjob",save?wxFD_SAVE:wxFD_OPEN|wxFD_FILE_MUST_EXIST);
        if(dialog.ShowModal()!=wxID_OK)return;
        lean::job::Request request;request.kind=save?lean::job::Kind::save_job:lean::job::Kind::open_job;
        request.input_path=path_from_wx(dialog.GetPath());request.destination=request.input_path;
        if(save)for(const auto& item:files_){
            if(item.draft)throw std::runtime_error("Save or discard the retained input draft before saving a job.");
            request.entries.push_back(item.entry);
        }
        else if(!files_.empty() && wxMessageBox("Replace the current file list? Save the current job first if you want to retain its settings.","Open saved job",wxYES_NO|wxNO_DEFAULT|wxICON_QUESTION,this)!=wxYES)return;
        start_operation(std::move(request));
    }catch(const std::exception& e){wxMessageBox(text(e.what()),"Saved job",wxOK|wxICON_ERROR,this);}
}
void MainFrame::remove_file()
{
    if(busy_ || inline_active_ || active_file_<0)return;
    if(input_draft_ && wxMessageBox("Discard this file's retained editor draft?","Remove file",wxYES_NO|wxNO_DEFAULT,this)!=wxYES)return;
    files_.erase(files_.begin()+active_file_);active_file_=-1;
    source_.reset();completed_.reset();input_draft_.reset();input_drawing_={};input_path_.clear();
    input_preview_->clear();compare_input_->clear();invalidate();
    if(!files_.empty())select_file(0);else{path_label_->SetLabel("Open a file to begin.");refresh_files();}
}

void MainFrame::reset_calibration()
{
    if(busy_ || inline_active_)return;
    if(wxMessageBox("Reset the current profile/calibration and processing settings to program defaults?\n\nOther files, saved profiles and startup preferences stay unchanged.",
        "Reset current calibration",wxYES_NO|wxNO_DEFAULT|wxICON_QUESTION,this)!=wxYES)return;
    set_settings(lean::Settings{});
    remember_file();
    SetStatusText("Current calibration reset to program defaults. Recalculate before export.");
}

void MainFrame::clear_job()
{
    if(busy_ || inline_active_)return;
    if(wxMessageBox("Close all loaded files and reset calibration to program defaults?\n\nUnsaved job settings and editor drafts will be discarded. Files and profiles on disk are not deleted.",
        "Clear job / start fresh",wxYES_NO|wxNO_DEFAULT|wxICON_QUESTION,this)!=wxYES)return;
    files_.clear();pending_files_.clear();active_file_=-1;
    source_.reset();completed_.reset();input_draft_.reset();input_drawing_={};input_path_.clear();
    inspected_line_=1;
    input_preview_->clear();compare_input_->clear();
    set_settings(lean::Settings{});refresh_files();
    path_label_->SetLabel("Open a file to begin.");path_label_->SetToolTip("");
    SetStatusText("Job cleared. Files on disk and startup preferences are unchanged.");
    Layout();
}

void MainFrame::begin_inline_edit()
{
    if(busy_ || inline_active_ || !source_)return;
    inline_previous_draft_=input_draft_;
    const auto& contents=input_draft_?*input_draft_:source_->text;
    inline_editor_->SetText(text(contents));
    inline_editor_->SetEOLMode(contents.find("\r\n")!=std::string::npos?wxSTC_EOL_CRLF:contents.find('\r')!=std::string::npos?wxSTC_EOL_CR:wxSTC_EOL_LF);
    inline_editor_->EmptyUndoBuffer();
    inline_editor_->GotoLine(static_cast<int>(inspected_line_?inspected_line_-1:0));
    inline_active_=true;
    input_preview_->Hide();inline_editor_->Show();input_panel_->Layout();
    invalidate();notebook_->SetSelection(1);inline_editor_->SetFocus();
    SetStatusText("Editing full input here. Save back keeps a backup; Cancel edit leaves the source unchanged. Finish editing before switching files.");
}

void MainFrame::save_inline_edit()
{
    if(busy_ || !inline_active_ || !source_)return;
    input_draft_=inline_editor_->GetText().ToStdString(wxConvUTF8);
    try {
        lean::job::Request request;request.kind=lean::job::Kind::save_input;
        request.input_path=input_path_;request.source=source_;request.edited=*input_draft_;request.settings=read_settings();
        start_operation(std::move(request));
    }catch(const std::exception& error){wxMessageBox(text(error.what()),"Input not saved; draft retained",wxOK|wxICON_ERROR,this);}
}

void MainFrame::end_inline_edit(bool discard)
{
    if(busy_ || !inline_active_)return;
    if(discard)input_draft_=inline_previous_draft_;
    inline_previous_draft_.reset();inline_active_=false;
    inline_editor_->ClearAll();inline_editor_->EmptyUndoBuffer();inline_editor_->Hide();input_preview_->Show();
    input_panel_->Layout();update_buttons();
    if(discard){
        if(active_file_>=0){files_[active_file_].draft=input_draft_;files_[active_file_].result.reset();files_[active_file_].revision=revision_;}
        SetStatusText("Inline edit cancelled. Source unchanged; recalculate before exporting.");
    }
}
