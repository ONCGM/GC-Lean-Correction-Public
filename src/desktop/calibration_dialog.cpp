#include "calibration_dialog.h"
#include "io/files.h"
#include "io/profiles.h"
#include <wx/button.h>
#include <wx/dcbuffer.h>
#include <wx/dirdlg.h>
#include <wx/display.h>
#include <wx/panel.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
wxString text(const std::string& s){return wxString::FromUTF8(s);}
std::filesystem::path path(const wxString& s){
#ifdef _WIN32
    return std::filesystem::path(s.ToStdWstring());
#else
    return std::filesystem::u8path(s.ToStdString(wxConvUTF8));
#endif
}
}
CalibrationDialog::CalibrationDialog(wxWindow* parent,const lean::Settings& settings,const std::filesystem::path& folder)
    : wxDialog(parent,wxID_ANY,"Export calibration routine",wxDefaultPosition,wxDefaultSize,wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER),settings_(settings)
{
    options_=lean::calibration_sample_defaults(settings);
    auto* root=new wxBoxSizer(wxVERTICAL);
    auto* scroll=new wxScrolledWindow(this);
    scroll->SetScrollRate(FromDIP(12),FromDIP(12));
    auto* columns=new wxBoxSizer(wxHORIZONTAL);
    auto* pane=new wxPanel(scroll);
    auto* options=new wxStaticBoxSizer(wxVERTICAL,pane,"Routine options (mm)");
    auto* box=options->GetStaticBox();
    auto* grid=new wxFlexGridSizer(2,FromDIP(8),FromDIP(8));grid->AddGrowableCol(1);
    const char* labels[]={"Plot X minimum","Plot X maximum","Plot Y minimum","Plot Y maximum","Center inset (at least 5)"};
    const double values[]={options_.xmin,options_.xmax,options_.ymin,options_.ymax,options_.inset};
    for(std::size_t i=0;i<bounds_.size();++i){
        grid->Add(new wxStaticText(box,wxID_ANY,labels[i]),0,wxALIGN_CENTER_VERTICAL);
        bounds_[i]=new wxTextCtrl(box,wxID_ANY,text(lean::profiles::decimal(values[i])));
        bounds_[i]->SetName(labels[i]);grid->Add(bounds_[i],1,wxEXPAND);
    }
    options->Add(grid,0,wxEXPAND|wxALL,FromDIP(10));
    options->Add(new wxStaticText(box,wxID_ANY,"Output folder"),0,wxLEFT|wxRIGHT|wxTOP,FromDIP(10));
    folder_=new wxTextCtrl(box,wxID_ANY,text(lean::files::utf8_path(folder)));folder_->SetName("Output folder");
    options->Add(folder_,0,wxEXPAND|wxALL,FromDIP(10));
    auto* browse=new wxButton(box,wxID_ANY,"Browse folder...");options->Add(browse,0,wxLEFT|wxRIGHT|wxBOTTOM,FromDIP(10));
    options->Add(new wxStaticText(box,wxID_ANY,"Source filename"),0,wxLEFT|wxRIGHT,FromDIP(10));
    filename_=new wxTextCtrl(box,wxID_ANY,"calibration-3x3.gcode");filename_->SetName("Source filename");
    options->Add(filename_,0,wxEXPAND|wxALL,FromDIP(10));
    auto* help=new wxStaticText(box,wxID_ANY,
        "Saves an UNCORRECTED source template. Next: review Drawing preview, Calculate, then Export corrected G-code and its report.\n\n"
        "At 5 mm inset, corner circles touch the borders and extend inward. Larger insets add a margin. All sewing stays inside.\n\n"
        "The nine centers are drawing positions, not new measurements. Existing calibration stays at its original coordinates; Calculate evaluates that surface at each path position. A larger plot may require an outside-area policy.");
    help->Wrap(FromDIP(300));options->Add(help,0,wxEXPAND|wxALL,FromDIP(10));
    pane->SetSizer(options);pane->SetMinSize(FromDIP(wxSize(340,-1)));columns->Add(pane,0,wxEXPAND|wxALL,FromDIP(8));
    auto* preview=new wxPanel(scroll);auto* preview_layout=new wxBoxSizer(wxVERTICAL);
    preview_layout->Add(new wxStaticText(preview,wxID_ANY,"Source layout: circles + row/column sewing + X in each cell"),0,wxALL,FromDIP(6));
    canvas_=new wxPanel(preview);canvas_->SetMinSize(FromDIP(wxSize(380,250)));canvas_->SetBackgroundStyle(wxBG_STYLE_PAINT);
    canvas_->SetName("Calibration routine XY preview");
    canvas_->Bind(wxEVT_PAINT,[this](wxPaintEvent&){paint();});
    canvas_->Bind(wxEVT_SIZE,[this](wxSizeEvent& e){canvas_->Refresh();e.Skip();});
    preview_layout->Add(canvas_,1,wxEXPAND|wxALL,FromDIP(6));
    details_=new wxTextCtrl(preview,wxID_ANY,"",wxDefaultPosition,FromDIP(wxSize(380,230)),wxTE_MULTILINE|wxTE_READONLY);
    details_->SetName("Routine centers, extents and destination");preview_layout->Add(details_,0,wxEXPAND|wxALL,FromDIP(6));
    preview->SetSizer(preview_layout);columns->Add(preview,1,wxEXPAND|wxALL,FromDIP(8));
    scroll->SetSizer(columns);root->Add(scroll,1,wxEXPAND);
    auto* buttons=new wxBoxSizer(wxHORIZONTAL);buttons->AddStretchSpacer();
    save_=new wxButton(this,wxID_OK,"Save source and preview");buttons->Add(save_,0,wxALL,FromDIP(8));
    buttons->Add(new wxButton(this,wxID_CANCEL,"Cancel"),0,wxALL,FromDIP(8));root->Add(buttons,0,wxEXPAND);
    SetSizer(root);
    for(auto* field:bounds_)field->Bind(wxEVT_TEXT,[this](wxCommandEvent&){update();});
    for(auto* field:{folder_,filename_})field->Bind(wxEVT_TEXT,[this](wxCommandEvent&){update();});
    browse->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxDirDialog dialog(this,"Choose source output folder",folder_->GetValue(),wxDD_DEFAULT_STYLE|wxDD_DIR_MUST_EXIST);if(dialog.ShowModal()==wxID_OK)folder_->SetValue(dialog.GetPath());});
    save_->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){if(update())EndModal(wxID_OK);});
    const int display_index=wxDisplay::GetFromWindow(parent);
    const auto area=wxDisplay(display_index==wxNOT_FOUND?0:display_index).GetClientArea();
    const auto desired=FromDIP(wxSize(940,720));
    SetSize(std::min(desired.x,area.width*9/10),std::min(desired.y,area.height*9/10));
    Layout();scroll->FitInside();CentreOnParent();update();
}
bool CalibrationDialog::update()
{
    valid_=false;save_->Disable();
    try {
        double v[5];
        for(std::size_t i=0;i<bounds_.size();++i)
            if(!bounds_[i]->GetValue().ToCDouble(&v[i]) || !std::isfinite(v[i]))throw std::runtime_error("Enter finite bounds and inset using a decimal dot.");
        options_={v[0],v[1],v[2],v[3],v[4]};
        centers_=lean::calibration_sample_centers(options_);
        const auto source=lean::calibration_sample(settings_,options_);
        plot_=lean::drawing::prepare(source,settings_);
        // A filename is deliberately separate from the directory: no hidden paths.
        const auto name=filename_->GetValue();
        if(name.empty() || name=="." || name==".." || name.Last()=='.' || name.Last()==' ' || name.find_first_of("<>:\"/\\|?*\r\n\t")!=wxString::npos)
            throw std::runtime_error("Enter a filename without path separators, reserved characters, or a trailing dot/space.");
        const auto stem=name.BeforeFirst('.').Upper();
        if(stem=="CON" || stem=="PRN" || stem=="AUX" || stem=="NUL" || (stem.length()==4 && (stem.StartsWith("COM") || stem.StartsWith("LPT")) && stem[3]>='1' && stem[3]<='9'))
            throw std::runtime_error("Choose a filename that is not a Windows device name.");
        const auto directory=path(folder_->GetValue());
        if(!directory.is_absolute() || !std::filesystem::is_directory(directory))throw std::runtime_error("Choose an existing absolute output folder.");
        destination_=lean::files::available_name(directory/path(name),false);
        std::string info="Plot: "+lean::number(v[1]-v[0],6)+" x "+lean::number(v[3]-v[2],6)+" mm\n";
        info+="Drawing extents: X "+lean::number(centers_.xmin-5,6)+" .. "+lean::number(centers_.xmax+5,6)+", Y "+lean::number(centers_.ymin-5,6)+" .. "+lean::number(centers_.ymax+5,6)+"\nAll drawing is inside the plot borders.\n";
        for(std::size_t i=0;i<9;++i)info+="Center "+std::to_string(i+1)+": X "+lean::number(centers_.points[i].x,6)+", Y "+lean::number(centers_.points[i].y,6)+"\n";
        info+="Radius: 5 mm. Horizontal + vertical center crossings; 8 diagonal strokes (4 Xs).\n";
        info+="Source Z: up "+lean::number(settings_.source_up)+", draw "+lean::number(settings_.drawing_z_max)+" mm\n";
        info+="Feeds: draw "+lean::number(settings_.drawing_feed.value_or(2000))+", travel "+lean::number(settings_.travel_feed.value_or(2000))+", lower "+lean::number(settings_.lowering_feed.value_or(400))+", lift "+lean::number(settings_.lifting_feed.value_or(900))+" mm/min\n";
        info+="SOURCE destination (existing names are numbered):\n"+lean::files::utf8_path(destination_);
        details_->ChangeValue(text(info));valid_=true;save_->Enable();
    }catch(const std::exception& e){details_->ChangeValue(text(e.what()));}
    canvas_->Refresh();return valid_;
}
void CalibrationDialog::paint()
{
    wxAutoBufferedPaintDC dc(canvas_);dc.SetBackground(*wxWHITE_BRUSH);dc.Clear();
    if(!valid_){dc.DrawText("Enter valid options to preview the routine.",10,10);return;}
    const auto size=canvas_->GetClientSize();
    const double scale=std::max(1e-12,std::min((size.x-40)/(options_.xmax-options_.xmin),(size.y-40)/(options_.ymax-options_.ymin)));
    const double ox=(size.x-(options_.xmax-options_.xmin)*scale)/2,oy=(size.y+(options_.ymax-options_.ymin)*scale)/2;
    auto at=[&](double x,double y){return wxPoint(static_cast<int>(std::lround(ox+(x-options_.xmin)*scale)),static_cast<int>(std::lround(oy-(y-options_.ymin)*scale)));};
    dc.SetPen(wxPen(wxColour(110,110,110)));dc.SetBrush(*wxTRANSPARENT_BRUSH);
    dc.DrawRectangle(wxRect(at(options_.xmin,options_.ymax),at(options_.xmax,options_.ymin)));
    dc.SetPen(wxPen(wxColour(30,100,175)));
    for(const auto& segment:plot_.segments)if(segment.drawing && segment.xy_known)dc.DrawLine(at(segment.a.x,segment.a.y),at(segment.b.x,segment.b.y));
    dc.SetTextForeground(wxColour(160,50,20));
    for(std::size_t i=0;i<9;++i){const auto p=at(centers_.points[i].x,centers_.points[i].y);dc.DrawText(std::to_string(i+1),p.x+3,p.y+3);}
}
