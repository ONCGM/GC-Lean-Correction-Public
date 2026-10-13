#pragma once
#include "core/correction.h"
#include <wx/dialog.h>
class FeedDialog final : public wxDialog {
    lean::Settings settings_;
public:
    FeedDialog(wxWindow*,const lean::Settings&);
    lean::Settings settings() const {return settings_;}
};
