#pragma once
#include "core/correction.h"
#include <wx/dialog.h>
class wxChoice;
class wxCheckBox;
class wxTextCtrl;
class SurfaceDialog final : public wxDialog
{
    lean::Settings settings_;
    wxChoice *outside_{}, *influence_{};
    wxCheckBox *protect_{};
    wxTextCtrl *clearance_{}, *contact_{}, *smoothing_{};

  public:
    SurfaceDialog(wxWindow *parent, const lean::Settings &s);
    lean::Settings settings() const
    {
        return settings_;
    }
};
