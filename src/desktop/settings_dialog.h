#pragma once
#include "io/profiles.h"
#include <wx/dialog.h>
class wxSpinCtrl;
class wxCheckBox;
class wxTextCtrl;
class SettingsDialog final : public wxDialog {
public:
    SettingsDialog(wxWindow* parent, const lean::profiles::Preferences& preferences);
    lean::profiles::Preferences preferences() const;
private:
    wxSpinCtrl *width_{}, *height_{};
    wxCheckBox* sync_{};
    wxTextCtrl* profile_{};
};
