#include "feed_dialog.h"
#include "io/profiles.h"
#include <array>
#include <charconv>
#include <cmath>
#include <wx/checkbox.h>
#include <wx/msgdlg.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
FeedDialog::FeedDialog(wxWindow* parent,const lean::Settings& s)
    :wxDialog(parent,wxID_ANY,"Feed controls",wxDefaultPosition,wxDefaultSize,
              wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER),settings_(s) {
    auto* box=new wxBoxSizer(wxVERTICAL);
    auto* form=new wxFlexGridSizer(2,10,12);form->AddGrowableCol(1);
    const std::array<const char*,5> names={"Drawing feed (mm/min)","Travel feed (mm/min)",
        "Lowering feed (mm/min)","Lifting feed (mm/min)","Maximum Z speed (mm/min)"};
    const std::array<std::optional<double>,5> values={s.drawing_feed,s.travel_feed,s.lowering_feed,s.lifting_feed,s.z_speed_limit};
    const std::array<double,5> defaults={2000,6000,300,900,300};
    std::array<wxCheckBox*,5> enabled{};std::array<wxTextCtrl*,5> fields{};
    for(std::size_t i=0;i<names.size();++i) {
        auto* check=new wxCheckBox(this,wxID_ANY,names[i]);check->SetValue(values[i].has_value());
        auto* field=new wxTextCtrl(this,wxID_ANY,wxString::FromUTF8(lean::profiles::decimal(values[i].value_or(defaults[i]))));
        field->Enable(check->GetValue());check->Bind(wxEVT_CHECKBOX,[=](wxCommandEvent&){field->Enable(check->GetValue());});
        form->Add(check,0,wxALIGN_CENTER_VERTICAL);form->Add(field,1,wxEXPAND);
        enabled[i]=check;fields[i]=field;
    }
    box->Add(form,0,wxEXPAND|wxALL,15);
    box->Add(new wxStaticText(this,wxID_ANY,
        "Unchecked controls preserve the source feed. All controls default off.\n"
        "A controlled rapid move becomes G1 so its feed can take effect.\n"
        "Source feeds and motion modes are restored after overrides.\n\n"
        "Drawing/travel apply to XY motion; lowering/lifting follow actual Z-only\n"
        "direction. The Z-speed limit can slow any move containing Z motion,\n"
        "including compensated drawing and generated clearance moves.\n"
        "Servo-only files use drawing/travel controls; S values and pauses stay intact."),0,wxALL,15);
    box->Add(CreateButtonSizer(wxOK|wxCANCEL),0,wxALIGN_RIGHT|wxALL,12);
    SetSizerAndFit(box);SetMinSize(GetSize());CentreOnParent();
    Bind(wxEVT_BUTTON,[=,this](wxCommandEvent&) {
        try {
            auto next=settings_;
            const std::array<std::optional<double>*,5> destinations={&next.drawing_feed,&next.travel_feed,&next.lowering_feed,&next.lifting_feed,&next.z_speed_limit};
            for(std::size_t i=0;i<fields.size();++i) {
                destinations[i]->reset();if(!enabled[i]->GetValue())continue;
                auto t=fields[i]->GetValue();t.Trim(true).Trim(false);const auto text=t.ToStdString(wxConvUTF8);
                auto b=text.data();if(!text.empty() && text.front()=='+')++b;
                double v{};auto result=std::from_chars(b,text.data()+text.size(),v);
                if(result.ec!=std::errc{} || result.ptr!=text.data()+text.size() || !std::isfinite(v))
                    throw std::runtime_error("Enter finite positive feed values using a decimal dot.");
                *destinations[i]=v;
            }
            lean::validate_settings(next);settings_=next;EndModal(wxID_OK);
        }catch(const std::exception& e){wxMessageBox(wxString::FromUTF8(e.what()),"Invalid feed controls",wxOK|wxICON_ERROR,this);}
    },wxID_OK);
}
