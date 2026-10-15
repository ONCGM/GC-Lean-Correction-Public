#pragma once
#include "core/calibration_sample.h"
#include "drawing.h"
#include <wx/dialog.h>
#include <array>
#include <filesystem>

class wxTextCtrl;
class wxPanel;
class wxButton;
class CalibrationDialog final : public wxDialog {
public:
    CalibrationDialog(wxWindow* parent,const lean::Settings& settings,const std::filesystem::path& folder);
    lean::CalibrationSampleOptions options() const { return options_; }
    const std::filesystem::path& destination() const { return destination_; }
private:
    lean::Settings settings_;
    lean::CalibrationSampleOptions options_;
    lean::Grid centers_;
    lean::drawing::Plot plot_;
    std::filesystem::path destination_;
    std::array<wxTextCtrl*,5> bounds_{};
    wxTextCtrl *folder_{}, *filename_{}, *details_{};
    wxPanel* canvas_{};
    wxButton* save_{};
    bool valid_{};
    bool update();
    void paint();
};
