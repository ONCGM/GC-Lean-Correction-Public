#include "settings_dialog.h"
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/filedlg.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

SettingsDialog::SettingsDialog(wxWindow* parent, const lean::profiles::Preferences& p)
    : wxDialog(parent, wxID_ANY, "Settings", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER)
{
    auto* layout = new wxBoxSizer(wxVERTICAL);
    auto* sizes = new wxFlexGridSizer(2, FromDIP(8), FromDIP(8)); sizes->AddGrowableCol(1);
    sizes->Add(new wxStaticText(this, wxID_ANY, "Window width (pixels)"), 0, wxALIGN_CENTER_VERTICAL);
    width_ = new wxSpinCtrl(this, wxID_ANY); width_->SetRange(320, 10000); width_->SetValue(p.window_width);
    sizes->Add(width_, 1, wxEXPAND);
    sizes->Add(new wxStaticText(this, wxID_ANY, "Window height (pixels)"), 0, wxALIGN_CENTER_VERTICAL);
    height_ = new wxSpinCtrl(this, wxID_ANY); height_->SetRange(240, 10000); height_->SetValue(p.window_height);
    sizes->Add(height_, 1, wxEXPAND); layout->Add(sizes, 0, wxEXPAND | wxALL, FromDIP(12));
    auto* size_help = new wxStaticText(this, wxID_ANY, "Applies now and at startup. Smaller displays use 85% of the usable area.");
    size_help->Wrap(FromDIP(460)); layout->Add(size_help, 0, wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(12));
    sync_ = new wxCheckBox(this, wxID_ANY, "Sync Diff scrolling by default"); sync_->SetValue(p.sync_scrolling);
    layout->Add(sync_, 0, wxALL, FromDIP(12));
    layout->Add(new wxStaticText(this, wxID_ANY, "Default calibration profile (loaded at startup)"), 0, wxLEFT | wxRIGHT, FromDIP(12));
    profile_ = new wxTextCtrl(this, wxID_ANY, wxString::FromUTF8(p.default_profile));
    profile_->SetName("Default calibration profile path");
    auto* profile_row = new wxBoxSizer(wxHORIZONTAL); profile_row->Add(profile_, 1, wxEXPAND | wxRIGHT, FromDIP(6));
    auto* browse = new wxButton(this, wxID_ANY, "Browse..."); profile_row->Add(browse);
    auto* clear = new wxButton(this, wxID_ANY, "Clear"); profile_row->Add(clear, 0, wxLEFT, FromDIP(6));
    layout->Add(profile_row, 0, wxEXPAND | wxALL, FromDIP(12));
    auto* help = new wxStaticText(this, wxID_ANY, "Save a profile first, then select it here. Blank uses neutral calibration. This choice does not replace the current job settings.");
    help->Wrap(FromDIP(460)); layout->Add(help, 0, wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(12));
    layout->Add(CreateSeparatedButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxALL, FromDIP(12));
    SetSizerAndFit(layout); SetMinSize(FromDIP(wxSize(530, -1))); CentreOnParent();
    browse->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        wxFileDialog dialog(this, "Choose default calibration", "", "", "Calibration profiles (*.json)|*.json", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
        if (dialog.ShowModal() == wxID_OK) profile_->ChangeValue(dialog.GetPath());
    });
    clear->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { profile_->Clear(); });
}

lean::profiles::Preferences SettingsDialog::preferences() const
{
    return {width_->GetValue(), height_->GetValue(), sync_->GetValue(), profile_->GetValue().ToStdString(wxConvUTF8)};
}
