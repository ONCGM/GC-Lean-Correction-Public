#pragma once
#include "core/correction.h"
#include <wx/dialog.h>
class CompatibilityDialog final : public wxDialog {
    lean::Settings settings_;
public:
    CompatibilityDialog(wxWindow*, const lean::Settings&);
    lean::Settings settings() const { return settings_; }
};
