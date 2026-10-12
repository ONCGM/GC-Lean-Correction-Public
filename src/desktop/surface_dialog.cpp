#include "surface_dialog.h"
#include "io/profiles.h"
#include <charconv>
#include <cmath>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/msgdlg.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
SurfaceDialog::SurfaceDialog(wxWindow *parent, const lean::Settings &s)
    : wxDialog(parent, wxID_ANY, "Surface and travel options", wxDefaultPosition, wxDefaultSize,
               wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
      settings_(s)
{
    auto *box = new wxBoxSizer(wxVERTICAL);
    auto *form = new wxFlexGridSizer(2, 10, 12);
    form->AddGrowableCol(1);
    const auto label = [&](const char *t) {
        form->Add(new wxStaticText(this, wxID_ANY, t), 0, wxALIGN_CENTER_VERTICAL);
    };
    label("Outside calibrated area");
    outside_ = new wxChoice(this, wxID_ANY);
    for (auto t : {"Ask when needed", "Correct inside only", "Extend boundary values",
                   "Extend boundary slopes"})
        outside_->Append(t);
    outside_->SetSelection(static_cast<int>(s.outside));
    form->Add(outside_, 1, wxEXPAND);
    label("Travel protection");
    protect_ = new wxCheckBox(this, wxID_ANY, "Raise pen before travel when needed");
    protect_->SetValue(s.protect_travel);
    form->Add(protect_);
    const auto field = [&](const char *t, double v) {
        label(t);
        auto *c = new wxTextCtrl(this, wxID_ANY, wxString::FromUTF8(lean::profiles::decimal(v)));
        form->Add(c, 1, wxEXPAND);
        return c;
    };
    contact_ = field("Contact reference Z (mm)", s.contact_z);
    clearance_ = field("Minimum clearance (mm)", s.clearance);
    label("Smooth-grid influence");
    influence_ = new wxChoice(this, wxID_ANY);
    influence_->Append("Local neighbors (compact fit)");
    influence_->Append("All points (global fit)");
    influence_->SetSelection(s.local_influence ? 0 : 1);
    form->Add(influence_, 1, wxEXPAND);
    smoothing_ = field("Smoothing amount (0 = exact, up to 1)", s.smoothing);
    box->Add(form, 0, wxEXPAND | wxALL, 15);
    auto *note = new wxStaticText(
        this, wxID_ANY,
        "Select Smooth grid calibration in the main window to use curved fitting.\nStored "
        "measurements remain unchanged; fitting residuals appear in Messages.\nSmooth drawing is "
        "subdivided to the grid dialog's Z-error tolerance.\n\nClearance uses contact reference + "
        "surface offset + minimum clearance.\nThe existing maximum Z can prevent clearance; "
        "affected lines are reported.\nInitial travel with unknown starting XY cannot be checked "
        "along its path.\nInside-only correction can add a Z-only step at the area boundary.");
    box->Add(note, 0, wxALL, 15);
    box->Add(CreateButtonSizer(wxOK | wxCANCEL), 0, wxALIGN_RIGHT | wxALL, 12);
    SetSizerAndFit(box);
    SetMinSize(GetSize());
    CentreOnParent();
    Bind(
        wxEVT_BUTTON,
        [this](wxCommandEvent &) {
            try
            {
                const auto read = [](wxTextCtrl *c) {
                    auto t = c->GetValue();
                    t.Trim(true).Trim(false);
                    auto str = t.ToStdString(wxConvUTF8);
                    double v{};
                    auto b = str.data();
                    if (!str.empty() && str[0] == '+')
                        ++b;
                    auto r = std::from_chars(b, str.data() + str.size(), v);
                    if (r.ec != std::errc{} || r.ptr != str.data() + str.size() ||
                        !std::isfinite(v))
                        throw std::runtime_error("Enter finite decimal values using a dot.");
                    return v;
                };
                auto s = settings_;
                s.outside = static_cast<lean::Outside>(outside_->GetSelection());
                s.protect_travel = protect_->GetValue();
                s.contact_z = read(contact_);
                s.clearance = read(clearance_);
                s.local_influence = influence_->GetSelection() == 0;
                s.smoothing = read(smoothing_);
                lean::validate_settings(s);
                settings_ = s;
                EndModal(wxID_OK);
            }
            catch (const std::exception &e)
            {
                wxMessageBox(wxString::FromUTF8(e.what()), "Invalid surface options",
                             wxOK | wxICON_ERROR, this);
            }
        },
        wxID_OK);
}
