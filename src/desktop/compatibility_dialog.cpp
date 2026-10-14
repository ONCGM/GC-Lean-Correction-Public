#include "compatibility_dialog.h"
#include "io/profiles.h"
#include <charconv>
#include <cmath>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/msgdlg.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

CompatibilityDialog::CompatibilityDialog(wxWindow* parent, const lean::Settings& s)
    : wxDialog(parent,wxID_ANY,"G-code compatibility",wxDefaultPosition,wxDefaultSize,
               wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER),settings_(s) {
    auto* box=new wxBoxSizer(wxVERTICAL);
    auto* form=new wxFlexGridSizer(2,10,12); form->AddGrowableCol(1);
    const auto label=[&](const char* t) {form->Add(new wxStaticText(this,wxID_ANY,t),0,wxALIGN_CENTER_VERTICAL);};
    label("Pen control");
    auto* mode=new wxChoice(this,wxID_ANY);
    mode->Append("Z axis (M03 / S controls something else)");
    mode->Append("M03 / S controls the pen");
    mode->SetSelection(s.servo_pen?1:0); form->Add(mode,1,wxEXPAND);
    const auto field=[&](const char* t,double v) {
        label(t); auto* c=new wxTextCtrl(this,wxID_ANY,wxString::FromUTF8(lean::profiles::decimal(v)));
        form->Add(c,1,wxEXPAND); return c;
    };
    auto* up=field("Servo pen-up S (0..360)",s.servo_up);
    auto* down=field("Servo pen-down S (0..360)",s.servo_down);
    label("Native arcs");
    auto* native=new wxCheckBox(this,wxID_ANY,"Keep G2/G3 circles; change Z only");
    native->SetValue(s.preserve_arcs);form->Add(native);
    auto* z_tolerance=field("Maximum arc Z mismatch (mm)",s.arc_z_tolerance);
    label("When Z cannot follow calibration");
    auto* mismatch=new wxCheckBox(this,wxID_ANY,"Continue when arc Z cannot match calibration");
    mismatch->SetValue(s.allow_arc_mismatch);form->Add(mismatch);
    mismatch->SetToolTip("Keep the original arc with endpoint-only Z and a line warning. Invalid XY and travel-clearance failures remain blocked.");
    label("Path conversion");
    auto* paths=new wxCheckBox(this,wxID_ANY,"Convert relative moves and XY arcs to absolute G0/G1");
    paths->SetValue(s.convert_paths); form->Add(paths);
    auto* tolerance=field("Maximum arc XY error (mm)",s.arc_tolerance);
    const auto enabled=[=] {up->Enable(mode->GetSelection()==1);down->Enable(mode->GetSelection()==1);tolerance->Enable(paths->GetValue());z_tolerance->Enable(native->GetValue());mismatch->Enable(native->GetValue());};
    enabled(); mode->Bind(wxEVT_CHOICE,[=](wxCommandEvent&){enabled();});
    paths->Bind(wxEVT_CHECKBOX,[=](wxCommandEvent&){if(paths->GetValue())native->SetValue(false);enabled();});
    native->Bind(wxEVT_CHECKBOX,[=](wxCommandEvent&){if(native->GetValue())paths->SetValue(false);enabled();});
    box->Add(form,0,wxEXPAND|wxALL,15);
    auto* note=new wxStaticText(this,wxID_ANY,
        "Servo commands stay unchanged. Servo-only input gets no invented Z moves.\n"
        "When both control the pen, servo and Z states must agree during XY motion.\n"
        "Choose Z axis if M03/S controls a separate device.\n\n"
        "Native arcs retain the source G2/G3, XY and I/J/R exactly (G17/G90).\n"
        "Z follows one helix per arc. A full-path check blocks calibration mismatches\n"
        "unless Continue is selected. Native arcs are never replaced by chords.\n\n"
        "Conversion preserves resolved endpoints. Arcs use straight segments within\n"
        "the XY tolerance (default 0.01 mm). Supported: G17, incremental I/J, or R.\n"
        "Relative axes need known starting coordinates; no starting position is guessed.");
    box->Add(note,0,wxALL,15);box->Add(CreateButtonSizer(wxOK|wxCANCEL),0,wxALIGN_RIGHT|wxALL,12);
    SetSizerAndFit(box);SetMinSize(GetSize());CentreOnParent();
    Bind(wxEVT_BUTTON,[=,this](wxCommandEvent&) {
        try {
            const auto read=[](wxTextCtrl* c) {
                auto t=c->GetValue();t.Trim(true).Trim(false);auto text=t.ToStdString(wxConvUTF8);
                auto begin=text.data();if(!text.empty() && text.front()=='+')++begin;
                double v{};auto r=std::from_chars(begin,text.data()+text.size(),v);
                if(r.ec!=std::errc{} || r.ptr!=text.data()+text.size() || !std::isfinite(v))
                    throw std::runtime_error("Enter finite decimal values using a dot.");
                return v;
            };
            auto next=settings_;next.servo_pen=mode->GetSelection()==1;next.convert_paths=paths->GetValue();
            next.preserve_arcs=native->GetValue();next.allow_arc_mismatch=mismatch->GetValue();next.arc_z_tolerance=read(z_tolerance);
            next.servo_up=read(up);next.servo_down=read(down);next.arc_tolerance=read(tolerance);
            lean::validate_settings(next);settings_=next;EndModal(wxID_OK);
        } catch(const std::exception& e) {wxMessageBox(wxString::FromUTF8(e.what()),"Invalid G-code options",wxOK|wxICON_ERROR,this);}
    },wxID_OK);
}
